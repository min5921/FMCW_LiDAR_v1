/* Exercises the real command parser and UART adapter without opening hardware.
   Only UART transfer completion, NVIC and the physical board are mocked. */
#include "app.h"
#include "board_profile.h"
#include "board_f411.h"
#include "console_queue.h"
#include "uart_console.h"
#include "usart.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "FAIL %d: %s\n", __LINE__, #x); exit(1); } } while (0)
UART_HandleTypeDef huart1 = {USART1, {115200, UART_WORDLENGTH_8B, UART_STOPBITS_1,
    UART_PARITY_NONE, UART_MODE_TX_RX, UART_HWCONTROL_NONE}, HAL_UART_ERROR_NONE};
static uint8_t *rx_target;
static bool force_rx_busy;
static unsigned int rx_arms, rx_aborts;
static uint32_t irq_enabled = 1U, lock_count, reset_on_lock, clock_us, watchdog_count;
static unsigned int starts, motor_starts;
static unsigned int dac_inits;
static scan_controller_t *app_scan;
static bool motor_on, mems_on, power_on, force_busy;
static const uint8_t *inflight;
static uint16_t inflight_length;
static uint8_t inflight_copy[64];
static char output[8192];
static size_t output_length;

uint32_t NVIC_GetEnableIRQ(int irq) { (void)irq; return irq_enabled; }
void NVIC_DisableIRQ(int irq) { (void)irq; irq_enabled = 0U; }
void NVIC_EnableIRQ(int irq) { (void)irq; irq_enabled = 1U; }

HAL_StatusTypeDef HAL_UART_Receive_IT(UART_HandleTypeDef *uart, uint8_t *data, uint16_t length)
{
    CHECK(uart == &huart1 && length == 1U);
    if (force_rx_busy) return HAL_BUSY;
    CHECK(rx_target == NULL);
    rx_target = data;
    uart->ErrorCode = HAL_UART_ERROR_NONE; /* Matches ST HAL. */
    ++rx_arms;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_UART_AbortReceive(UART_HandleTypeDef *uart)
{ CHECK(uart == &huart1); rx_target = NULL; ++rx_aborts; return HAL_OK; }
HAL_StatusTypeDef HAL_UART_Transmit_IT(UART_HandleTypeDef *uart, const uint8_t *data, uint16_t length)
{
    CHECK(uart == &huart1 && irq_enabled == 0U);
    CHECK(length <= sizeof(inflight_copy));
    if (force_busy || inflight != NULL) return HAL_BUSY;
    inflight = data;
    inflight_length = length;
    memcpy(inflight_copy, data, length);
    return HAL_OK;
}
static void receive(const uint8_t *data, uint32_t length)
{
    uint32_t i;
    for (i = 0U; i < length; ++i) {
        CHECK(rx_target != NULL);
        *rx_target = data[i];
        rx_target = NULL;
        HAL_UART_RxCpltCallback(&huart1);
    }
}
static void receive_error(uint32_t error, bool byte_received)
{
    unsigned int arms_before = rx_arms;
    huart1.ErrorCode = error;
    if (byte_received) {
        CHECK(rx_target != NULL);
        *rx_target = 'T'; rx_target = NULL;
        HAL_UART_RxCpltCallback(&huart1);
        CHECK(rx_arms == arms_before && huart1.ErrorCode == error);
    }
    HAL_UART_ErrorCallback(&huart1);
    CHECK(rx_target != NULL && rx_arms == arms_before + 1U);
}

static void complete_packet(void)
{
    CHECK(inflight != NULL);
    CHECK(memcmp(inflight, inflight_copy, inflight_length) == 0);
    CHECK(output_length + inflight_length < sizeof(output));
    memcpy(output + output_length, inflight, inflight_length);
    output_length += inflight_length;
    output[output_length] = '\0';
    inflight = NULL;
    HAL_UART_TxCpltCallback(&huart1); /* Last stop bit has left the pin. */
}

static void drain_tx(void)
{
    size_t i;
    for (i = 0U; i < 100U; ++i) {
        uart_console_poll();
        if (inflight == NULL) return;
        complete_packet();
    }
    CHECK(false);
}

static void clear_output(void) { output_length = 0U; output[0] = '\0'; }
static void poll_app(size_t count)
{
    size_t i;
    for (i = 0U; i < count; ++i) { App_Poll(); if (inflight != NULL) complete_packet(); }
    drain_tx();
}
static void feed(const char *text)
{
    receive((const uint8_t *)text, (uint32_t)strlen(text));
    poll_app(strlen(text) + 2U);
}

static bool motor(void *ctx, bool on)
{ (void)ctx; motor_on = on; if (on) ++motor_starts; return true; }
static void mems(void *ctx, bool on) { (void)ctx; mems_on = on; }
static bool write_y(void *ctx, uint16_t row, bool flyback) { (void)ctx; (void)flyback; return row < 24U; }
static bool pulse(void *ctx, uint32_t delay, uint32_t width, bool emit)
{ (void)ctx; (void)delay; (void)width; (void)emit; return true; }
static void cancel(void *ctx) { (void)ctx; }
static void power(void *ctx, bool on) { (void)ctx; power_on = on; if (on) ++starts; }
static void sos(void *ctx, bool on) { (void)ctx; (void)on; }
static bool bias(void *ctx) { (void)ctx; return true; }
static bool move(void *ctx, uint16_t step, uint16_t steps, bool to_start)
{ (void)ctx; (void)step; (void)steps; (void)to_start; return true; }
static bool init_mems(void *ctx) { (void)ctx; ++dac_inits; return true; }
scan_port_t board_scan_port(void)
{ scan_port_t p = {NULL, motor, mems, write_y, pulse, cancel, power, sos, bias, move, init_mems}; return p; }
bool board_init(scan_controller_t *scan) { app_scan = scan; return true; }
uint32_t board_now_us(void) { return clock_us; }
bool board_at_speed(void) { return false; }
uint32_t board_lock(void)
{
    ++lock_count;
    if (reset_on_lock != 0U && lock_count == reset_on_lock) {
        receive_error(HAL_UART_ERROR_ORE, false); reset_on_lock = 0U;
    }
    return 0U;
}
void board_unlock(uint32_t lock) { (void)lock; }
void board_watchdog_refresh(void) { ++watchdog_count; }
bool board_reference_only(bool on) { (void)on; return true; }
void board_emergency_off(void) { CHECK(false); }

static void queue_boundaries(void)
{
    console_queue_t q = {0};
    uint8_t bytes[CONSOLE_TX_CAPACITY], readback[CONSOLE_TX_CAPACITY];
    char ch;
    size_t i;
    for (i = 0U; i < sizeof(bytes); ++i) bytes[i] = (uint8_t)i;
    CHECK(!console_queue_send(&q, bytes, 1U));
    console_queue_session(&q, true);
    CHECK(console_queue_send(&q, bytes, sizeof(bytes)));
    CHECK(!console_queue_send(&q, bytes, 1U));
    CHECK(console_queue_peek_tx(&q, readback, 700U) == 700U);
    CHECK(memcmp(bytes, readback, 700U) == 0);
    console_queue_commit_tx(&q, 700U);
    CHECK(console_queue_send(&q, bytes, 600U)); /* wrap across the end of TX ring */
    CHECK(console_queue_peek_tx(&q, readback, sizeof(readback)) == 924U);
    CHECK(memcmp(readback, bytes + 700U, 324U) == 0);
    CHECK(memcmp(readback + 324U, bytes, 600U) == 0);
    console_queue_session(&q, false);
    CHECK(q.tx_count == 0U && !console_queue_get(&q, &ch));
}

int main(void)
{
    unsigned int saved_starts;
    uint8_t flood[CONSOLE_RX_CAPACITY + 1U];
    char long_reply[194];
    queue_boundaries();
    App_Init();
    poll_app(1U);
    CHECK(starts == 0U); /* UART initialization alone never starts either scanner. */
    CHECK(strstr(output, BOARD_BOOT_TAG) != NULL && rx_target != NULL);
    clear_output(); feed("STATUS\n");
    CHECK(strstr(output, "STATUS STATE=IDLE ERROR=OK READY=1") != NULL);
    CHECK(strstr(output, "FRAME_SLOTS=25 DELAY_US=500") != NULL);
#if BOARD_MEMS_SLOW_TEST
    CHECK(strstr(output, "FRAMES=0 POWER_CMD=0 SHUTDOWN_PENDING=0 MEMS_EN=0 MEMS_PHASE=OFF LINE_RAMP_US=80000 FLYBACK_RAMP_US=80000 SOS_PER_SLOT=25 ") != NULL);
#else
    CHECK(strstr(output, "FRAMES=0 POWER_CMD=0 SHUTDOWN_PENDING=0 MEMS_EN=0 MEMS_PHASE=OFF LINE_RAMP_US=0 FLYBACK_RAMP_US=500 SOS_PER_SLOT=1 ") != NULL);
#endif
    CHECK(strstr(output, "MODE=GECKO MEMS_SLOTS=0 MEMS_FRAMES=0 INTERNAL_PERIOD_US=0 ") != NULL);
    CHECK(strstr(output, "Y_AMP_PM=500 REQUESTED_Y_AMP_PM=500 Y_AMP_MAX_PM=1000\r\n") != NULL);
    /* Large lifetime counters must not truncate the newly appended range group. */
    app_scan->sos_count = app_scan->line_count = app_scan->frame_count = UINT32_MAX;
    app_scan->mems_slot_count = app_scan->mems_frame_count = UINT32_MAX;
    clear_output(); feed("STATUS\n");
    CHECK(strstr(output, "FRAMES=4294967295 ") != NULL);
    CHECK(strstr(output, "Y_AMP_PM=500 REQUESTED_Y_AMP_PM=500 Y_AMP_MAX_PM=1000\r\n") != NULL);
    app_scan->sos_count = app_scan->line_count = app_scan->frame_count = 0U;
    app_scan->mems_slot_count = app_scan->mems_frame_count = 0U;
    clear_output(); feed("YAMP 0.300\nSTATUS\n");
    CHECK(strstr(output, "ACK:YAMP REQUESTED_PM=300 APPLIED_PM=300\r\n") != NULL);
    CHECK(strstr(output, "Y_AMP_PM=300 REQUESTED_Y_AMP_PM=300 Y_AMP_MAX_PM=1000\r\n") != NULL);
    CHECK(board_profile_amplitude() == 300U && starts == 0U && !mems_on);
    clear_output(); feed("YAMP 1.001\nYAMP -0.1\nSTATUS\n");
    CHECK(strstr(output, "ERR:BAD_CONFIG") != NULL && board_profile_amplitude() == 300U &&
        board_profile_requested_amplitude() == 300U);
    clear_output(); feed("YAMP 1.000\nYAMP 0\nYAMP 0.500\n");
    CHECK(strstr(output, "ACK:YAMP REQUESTED_PM=1000 APPLIED_PM=1000") != NULL);
    CHECK(strstr(output, "ACK:YAMP REQUESTED_PM=0 APPLIED_PM=0") != NULL);
    CHECK(board_profile_amplitude() == 500U);
    clear_output(); feed("DELAY 1\nSTATUS\n");
    CHECK(strstr(output, "ACK:DELAY REQUESTED_US=1") != NULL);
    CHECK(strstr(output, "DELAY_US=1 REQUESTED_DELAY_US=1") != NULL);
    clear_output(); feed("DELAY 0\nSTATUS\n");
    CHECK(strstr(output, "ERR:BAD_CONFIG") != NULL);
    CHECK(strstr(output, "DELAY_US=1 REQUESTED_DELAY_US=1") != NULL);
    clear_output(); feed("DELAY 500\n");
    clear_output(); feed("STA"); CHECK(starts == 0U);
    feed("RT\r\n"); CHECK(starts == 1U && motor_starts == 0U && power_on && !motor_on && !mems_on);
    CHECK(strcmp(output, "ACK:START\r\n") == 0);
    clock_us = 499999U; poll_app(1U); CHECK(!motor_on);
    clock_us = 500000U; poll_app(1U); CHECK(motor_starts == 1U && motor_on);
    clear_output(); feed("YAMP 0.200\nSTATUS\n");
    CHECK(strstr(output, "ACK:YAMP REQUESTED_PM=200 APPLIED_PM=500") != NULL);
    CHECK(board_profile_amplitude() == 500U && board_profile_requested_amplitude() == 200U);
    clear_output(); feed("DELAY +10\nSTATUS\nSTOP\n");
    CHECK(strstr(output, "ACK:DELAY REQUESTED_US=510") != NULL);
    CHECK(strstr(output, "STATE=WAIT_SPEED") != NULL);
    CHECK(strstr(output, "ACK:STOP") == NULL && !motor_on && power_on);
    feed("STATUS\n"); CHECK(strstr(output, "STATE=STOPPING") != NULL);
    clock_us = 599999U; poll_app(1U); CHECK(power_on);
    feed("STOP\n"); /* Does not extend the original deadline or produce an early ACK. */
    clock_us = 600000U; poll_app(1U); CHECK(!power_on);
    CHECK(strstr(output, "ACK:STOP") == NULL);
    clock_us = 699999U; poll_app(1U); CHECK(strstr(output, "ACK:STOP") == NULL);
    CHECK(board_profile_amplitude() == 500U);
    clock_us = 700000U; poll_app(1U); CHECK(strstr(output, "ACK:STOP") != NULL);
    CHECK(board_profile_amplitude() == 200U);
    clear_output(); feed("YAMP 0.500\n");

    /* A receive error invalidates queued and partially parsed commands. */
    saved_starts = starts;
    feed("STA"); receive_error(HAL_UART_ERROR_FE, true);
    clear_output(); feed("RT\nSTATUS\n");
    CHECK(starts == saved_starts && strstr(output, "ERR:UART_RX") != NULL);
    CHECK(strstr(output, "STATUS STATE=IDLE") != NULL);
    receive((const uint8_t *)"START\n", 6U);
    receive_error(HAL_UART_ERROR_ORE, false); feed("\n");
    poll_app(8U); CHECK(starts == saved_starts);

    /* Error after the parser reads LF but before entering the command section. */
    feed("START");
    receive((const uint8_t *)"\n", 1U);
    reset_on_lock = lock_count + 3U; /* scan poll, deferred ACK, then command lock */
    poll_app(1U); CHECK(starts == saved_starts);
    feed("\n");

    /* RX overflow drops the malformed command through its newline. */
    memset(flood, 'X', sizeof(flood));
    feed("STA"); receive(flood, (uint32_t)sizeof(flood));
    clear_output(); feed("RT\nSTATUS\n");
    CHECK(starts == saved_starts);
    CHECK(strstr(output, "ERR:RX_OVERFLOW") != NULL);
    CHECK(strstr(output, "STATUS STATE=IDLE") != NULL);
    clear_output();
    receive((const uint8_t *)"START\0ignored\n", 14U);
    poll_app(16U); CHECK(starts == saved_starts);
    CHECK(strstr(output, "ERR:COMMAND_TOO_LONG") != NULL);

    /* Busy/slow host: packet storage remains valid and main/watchdog still run. */
    memset(long_reply, 'Q', sizeof(long_reply) - 1U); long_reply[193] = '\0';
    clear_output(); CHECK(uart_console_send(long_reply));
    force_busy = true; uart_console_poll(); CHECK(inflight == NULL);
    force_busy = false; uart_console_poll(); CHECK(inflight_length == 64U);
    CHECK(uart_console_send("TAIL\r\n"));
    { uint32_t before = watchdog_count; App_Poll(); CHECK(watchdog_count > before); }
    CHECK(memcmp(inflight, inflight_copy, inflight_length) == 0);
    complete_packet(); drain_tx();
    CHECK(output_length == 199U && memcmp(output, long_reply, 193U) == 0);
    CHECK(strcmp(output + 193U, "TAIL\r\n") == 0);
    CHECK(irq_enabled == 1U);
    irq_enabled = 0U; uart_console_poll(); CHECK(irq_enabled == 0U); irq_enabled = 1U;
    /* RX failures do not abort or corrupt a simultaneously transmitting packet. */
    clear_output(); CHECK(uart_console_send("INFLIGHT\r\n"));
    uart_console_poll(); CHECK(inflight != NULL);
    receive_error(HAL_UART_ERROR_ORE, true);
    CHECK(memcmp(inflight, inflight_copy, inflight_length) == 0);
    CHECK(!uart_console_current() && !uart_console_send("STALE\r\n"));
    complete_packet(); feed("\nSTATUS\n");
    CHECK(strstr(output, "INFLIGHT\r\n") != NULL);
    CHECK(strstr(output, "STALE") == NULL && strstr(output, "STATE=IDLE") != NULL);

    /* A failed RX rearm is retried by poll; the damaged line is discarded. */
    feed("STA"); force_rx_busy = true; receive((const uint8_t *)"R", 1U);
    CHECK(rx_target == NULL); force_rx_busy = false; uart_console_poll();
    CHECK(rx_target != NULL); feed("T\nSTATUS\n"); CHECK(starts == saved_starts);

    /* Supply-off completes even when receive fails during deferred STOP. */
    feed("START\nSTOP\n"); CHECK(power_on && !motor_on);
    receive_error(HAL_UART_ERROR_ORE, false); clear_output();
    clock_us += 100000U; poll_app(1U); CHECK(!power_on);
    clock_us += 100000U; poll_app(1U);
    CHECK(strstr(output, "ACK:STOP") == NULL); /* Invalidated reply must not survive. */
    feed("\nSTATUS\n"); CHECK(strstr(output, "STATE=IDLE") != NULL);
    CHECK(rx_aborts >= 6U);
    /* New diagnostic start uses the real parser/controller, without Gecko or
       digitizer activity. STOP acknowledgement still follows the MEMS park. */
    {
        uint32_t i, period;
        unsigned int prior_starts = starts, prior_motors = motor_starts;
        clear_output(); feed("MEMS_START\nSTATUS\n");
        CHECK(strstr(output, "ACK:MEMS_START\r\n") != NULL && dac_inits == 1U);
        CHECK(strstr(output, "STATE=WAIT_MEMS") != NULL && strstr(output, "MODE=MEMS_ONLY") != NULL);
        CHECK(mems_on && !motor_on && !power_on && starts == prior_starts && motor_starts == prior_motors);
        clear_output(); feed("START\nMEMS_START\nREF_ON\n");
        CHECK(strstr(output, "ERR:BAD_STATE") != NULL && dac_inits == 1U);
        clock_us += 20000U; poll_app(1U);
        for (i = 0U; i < 200U; ++i) { clock_us += 1000U; poll_app(1U); }
        clock_us += 20000U; poll_app(1U);
        CHECK(app_scan->state == SCAN_RUNNING);
        period = scan_internal_period_us(app_scan);
        for (i = 0U; i < 25U; ++i) {
            clock_us += period; scan_on_mems_tick(app_scan, clock_us); poll_app(1U);
        }
        clear_output(); feed("STATUS\n");
        CHECK(strstr(output, "SOS_PERIOD_US=0 SOS=0 LINES=0 FRAMES=0 POWER_CMD=0") != NULL);
        CHECK(strstr(output, "MODE=MEMS_ONLY MEMS_SLOTS=25 MEMS_FRAMES=1 INTERNAL_PERIOD_US=") != NULL);
        CHECK(starts == prior_starts && motor_starts == prior_motors);
        clear_output(); feed("STOP\n");
        CHECK(strstr(output, "ACK:STOP") == NULL && mems_on && !power_on);
        for (i = 0U; i < 200U; ++i) { clock_us += 1000U; poll_app(1U); }
        clock_us += 20000U; poll_app(1U);
        CHECK(strstr(output, "ACK:STOP") != NULL && !mems_on && !power_on && app_scan->state == SCAN_IDLE);
    }
    puts("UART queue, async packet lifetime, STATUS/START/STOP, overflow and RX error tests passed.");
    return 0;
}
