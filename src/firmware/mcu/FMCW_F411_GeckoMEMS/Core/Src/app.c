#include "app.h"
#include "board_f411.h"
#include "board_profile.h"
#include "scan_commands.h"
#include "uart_console.h"
#include <stdio.h>
#include <string.h>

static scan_controller_t scan;
static char line[64];
static size_t length;
static bool overflow;
static bool stop_reply_pending;

static void status(void)
{
    scan_controller_t snapshot;
    char reply[896];
    bool ready;
    uint16_t amplitude, requested_amplitude;
    uint32_t lock = board_lock();
    snapshot = scan;
    ready = board_profile_valid(&snapshot.config);
    amplitude = board_profile_amplitude();
    requested_amplitude = board_profile_requested_amplitude();
    board_unlock(lock);
    (void)snprintf(reply, sizeof(reply),
        "STATUS STATE=%s ERROR=%s READY=%u AT_SPEED=%u REF_HZ=%lu "
        "Y_LINES=%u FRAME_SLOTS=%u DELAY_US=%lu REQUESTED_DELAY_US=%lu SOS_PERIOD_US=%lu "
        "SOS=%lu LINES=%lu FRAMES=%lu POWER_CMD=%u SHUTDOWN_PENDING=%u MEMS_EN=%u MEMS_PHASE=%s LINE_RAMP_US=%u FLYBACK_RAMP_US=%u SOS_PER_SLOT=%u "
        "MODE=%s MEMS_SLOTS=%lu MEMS_FRAMES=%lu INTERNAL_PERIOD_US=%lu "
        "Y_AMP_PM=%u REQUESTED_Y_AMP_PM=%u Y_AMP_MAX_PM=%u\r\n",
        scan_state_name(snapshot.state), scan_error_name(snapshot.error),
        ready ? 1U : 0U, board_at_speed() ? 1U : 0U,
        (unsigned long)snapshot.config.pwm_hz, snapshot.config.y_lines,
        snapshot.config.frame_slots, (unsigned long)snapshot.config.delay_us,
        (unsigned long)scan_requested_delay(&snapshot),
        (unsigned long)snapshot.last_period_us, (unsigned long)snapshot.sos_count,
        (unsigned long)snapshot.line_count, (unsigned long)snapshot.frame_count,
        snapshot.power_on ? 1U : 0U, snapshot.shutdown_pending ? 1U : 0U,
        snapshot.mems_enabled ? 1U : 0U, scan_mems_phase_name(snapshot.mems_phase),
        (unsigned int)BOARD_MEMS_LINE_RAMP_US,
        (unsigned int)BOARD_MEMS_FLYBACK_RAMP_US, snapshot.config.sos_per_slot,
        snapshot.mems_only ? "MEMS_ONLY" : "GECKO", (unsigned long)snapshot.mems_slot_count,
        (unsigned long)snapshot.mems_frame_count, (unsigned long)scan_internal_period_us(&snapshot),
        (unsigned int)amplitude, (unsigned int)requested_amplitude,
        (unsigned int)BOARD_Y_AMPLITUDE_MAX_PERMILLE);
    (void)uart_console_send(reply);
}

static void command(const char *text)
{
    char reply[80];
    scan_error_t error = SCAN_OK;
    delay_parse_result_t parsed;
    amplitude_parse_result_t amplitude_parsed;
    uint16_t amplitude = 0U, applied_amplitude, requested_amplitude;
    uint32_t delay = 0U;
    uint32_t lock;
    lock = board_lock();
    /* A UART receive error after reading LF must not execute an old queued START. */
    if (!uart_console_current()) { board_unlock(lock); return; }
    if (strcmp(text, "STATUS") == 0) { board_unlock(lock); status(); return; }
    amplitude_parsed = scan_parse_y_amplitude(text, &amplitude);
    if (amplitude_parsed != YAMP_NOT_COMMAND) {
        if (amplitude_parsed != YAMP_VALID) error = SCAN_BAD_CONFIG;
        else if (scan.state == SCAN_FAULT || scan.state == SCAN_STOPPING || scan.shutdown_pending)
            error = SCAN_BAD_STATE;
        else if (!board_profile_request_amplitude(amplitude)) error = SCAN_BAD_CONFIG;
        else if (scan.state == SCAN_IDLE && !board_profile_apply_pending()) error = SCAN_BAD_CONFIG;
        applied_amplitude = board_profile_amplitude();
        requested_amplitude = board_profile_requested_amplitude();
        board_unlock(lock);
        if (error == SCAN_OK)
            (void)snprintf(reply, sizeof(reply), "ACK:YAMP REQUESTED_PM=%u APPLIED_PM=%u\r\n",
                (unsigned int)requested_amplitude, (unsigned int)applied_amplitude);
        else (void)snprintf(reply, sizeof(reply), "ERR:%s\r\n", scan_error_name(error));
        (void)uart_console_send(reply);
        return;
    }
    parsed = scan_parse_delay(text, scan_requested_delay(&scan), &delay);
    if (parsed != DELAY_NOT_COMMAND) {
        error = parsed == DELAY_VALID ? scan_set_delay(&scan, delay) : SCAN_BAD_CONFIG;
        delay = scan_requested_delay(&scan);
        board_unlock(lock);
        if (error == SCAN_OK)
            (void)snprintf(reply, sizeof(reply), "ACK:DELAY REQUESTED_US=%lu\r\n", (unsigned long)delay);
        else (void)snprintf(reply, sizeof(reply), "ERR:%s\r\n", scan_error_name(error));
        (void)uart_console_send(reply);
        return;
    }
    if (strcmp(text, "START") == 0 || strcmp(text, "MEMS_START") == 0) {
        error = scan_validate_config(&scan.config);
        if (error == SCAN_OK && !board_profile_valid(&scan.config)) error = SCAN_BAD_CONFIG;
        if (error == SCAN_OK) error = strcmp(text, "MEMS_START") == 0 ?
            scan_start_mems(&scan, board_now_us()) : scan_start(&scan, board_now_us(), board_at_speed());
    } else if (strcmp(text, "STOP") == 0) {
        scan_stop(&scan, board_now_us());
        stop_reply_pending = true;
        board_unlock(lock);
        return; /* ACK follows relay-OFF settling; never block the UART/watchdog. */
    } else if (strcmp(text, "CLEAR") == 0) {
        error = scan_clear_fault(&scan);
    } else if (strcmp(text, "REF_ON") == 0) {
        if (scan.state != SCAN_IDLE) error = SCAN_BAD_STATE;
        else if (!board_reference_only(true)) error = SCAN_BAD_CONFIG;
    } else if (strcmp(text, "REF_OFF") == 0) {
        if (scan.state != SCAN_IDLE) error = SCAN_BAD_STATE;
        else (void)board_reference_only(false);
    } else {
        board_unlock(lock);
        (void)uart_console_send("ERR:UNKNOWN_COMMAND\r\n");
        return;
    }
    board_unlock(lock);
    if (error == SCAN_OK) (void)snprintf(reply, sizeof(reply), "ACK:%s\r\n", text);
    else (void)snprintf(reply, sizeof(reply), "ERR:%s\r\n", scan_error_name(error));
    (void)uart_console_send(reply);
}

void App_Init(void)
{
    scan_port_t port = board_scan_port();
    board_profile_init();
    scan_init(&scan, &board_scan_config, &port);
    if (!board_init(&scan) || !uart_console_init()) {
        board_emergency_off();
        for (;;) {}
    }
    (void)uart_console_send(BOARD_BOOT_TAG);
    status();
}

void App_Poll(void)
{
    char ch;
    bool reset_line, rx_overflow, rx_error, received;
    uint32_t lock = board_lock();
    scan_poll(&scan, board_now_us(), board_at_speed());
    /* A STOP may finish before the requested range reaches a flyback slot.
       Apply it only after parking/EN-OFF, ready for the following START. */
    if (scan.state == SCAN_IDLE && !scan.shutdown_pending && !board_profile_apply_pending())
        scan_fail(&scan, SCAN_BAD_CONFIG, board_now_us());
    board_unlock(lock);
    board_watchdog_refresh();
    uart_console_poll();
    received = uart_console_get(&ch, &reset_line, &rx_overflow, &rx_error);
    if (reset_line) { length = 0U; overflow = false; stop_reply_pending = false; }
    lock = board_lock();
    if (stop_reply_pending && !scan.shutdown_pending &&
        uart_console_send("ACK:STOP\r\n")) stop_reply_pending = false;
    board_unlock(lock);
    if (rx_error) (void)uart_console_send("ERR:UART_RX\r\n");
    if (rx_overflow) (void)uart_console_send("ERR:RX_OVERFLOW\r\n");
    if (!received || ch == '\r') return;
    if (ch == '\n') {
        line[length] = '\0';
        if (overflow) (void)uart_console_send("ERR:COMMAND_TOO_LONG\r\n");
        else if (length > 0U) command(line);
        length = 0U;
        overflow = false;
    } else if (ch == '\0' || (unsigned char)ch > 127U) {
        /* Reject embedded NUL/non-ASCII rather than executing a truncated line. */
        overflow = true;
    } else if (!overflow) {
        if (length + 1U < sizeof(line)) line[length++] = ch;
        else overflow = true;
    }
}
