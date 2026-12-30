#include "firmware_app.h"
#include "board_h750.h"
#include "board_profile.h"
#include "scan_commands.h"
#include "frame_player.h"
#include "uart_cmd.h"
#include <stdio.h>
#include <string.h>

static scan_controller_t scan;
static volatile bool gecko_mode;
static volatile bool requested_stop, requested_stop_reply, receive_fault;
static bool stop_reply_pending, initialized;

bool Firmware_GeckoActive(void) { return gecko_mode; }
bool Firmware_StopPending(void) { return requested_stop || stop_reply_pending || receive_fault; }
scan_controller_t *Firmware_Controller(void) { return &scan; }

bool Firmware_Init(void)
{
    scan_port_t port = board_scan_port();
    initialized = false;
    gecko_mode = false; /* Original START/DATA protocol is the power-on default. */
    requested_stop = requested_stop_reply = receive_fault = stop_reply_pending = false;
    board_profile_init();
    scan_init(&scan, &board_scan_config, &port);
    initialized = board_init(&scan);
    return initialized;
}

void Firmware_RequestStopISR(void)
{
    requested_stop = true;
    requested_stop_reply = true;
    board_fast_stop_isr(gecko_mode);
    FramePlayer_RequestStop();
}

void Firmware_RxFaultISR(void)
{
    receive_fault = true;
    board_fast_stop_isr(gecko_mode);
    FramePlayer_RequestStop();
}

static void status(void)
{
    scan_controller_t snapshot;
    uint32_t lock = board_lock();
    uint16_t amplitude = board_profile_amplitude();
    uint16_t requested_amplitude = board_profile_requested_amplitude();
    uint32_t points = FramePlayer_GetLoadedCount();
    bool waveform_running = FramePlayer_GetState() == PLAYER_PLAYING;
    bool gecko = gecko_mode;
    bool ready = initialized && (gecko ? board_profile_valid(&scan.config) : points > 0U);
    char reply[896];
    snapshot = scan;
    board_unlock(lock);
    (void)snprintf(reply, sizeof(reply),
        "STATUS STATE=%s ERROR=%s READY=%u AT_SPEED=%u REF_HZ=%lu "
        "Y_LINES=%u FRAME_SLOTS=%u DELAY_US=%lu REQUESTED_DELAY_US=%lu SOS_PERIOD_US=%lu "
        "SOS=%lu LINES=%lu FRAMES=%lu POWER_CMD=%u SHUTDOWN_PENDING=%u "
        "MEMS_EN=%u MEMS_PHASE=%s LINE_RAMP_US=%u FLYBACK_RAMP_US=%u SOS_PER_SLOT=%u "
        "MODE=%s MEMS_SLOTS=%lu MEMS_FRAMES=%lu INTERNAL_PERIOD_US=%lu "
        "Y_AMP_PM=%u REQUESTED_Y_AMP_PM=%u Y_AMP_MAX_PM=%u APP_MODE=%s WAVE_POINTS=%lu\r\n",
        gecko ? scan_state_name(snapshot.state) : waveform_running ? "RUNNING" : "IDLE",
        scan_error_name(snapshot.error), ready ? 1U : 0U, board_at_speed() ? 1U : 0U,
        (unsigned long)snapshot.config.pwm_hz, snapshot.config.y_lines, snapshot.config.frame_slots,
        (unsigned long)snapshot.config.delay_us, (unsigned long)scan_requested_delay(&snapshot),
        (unsigned long)snapshot.last_period_us, (unsigned long)snapshot.sos_count,
        (unsigned long)snapshot.line_count, (unsigned long)snapshot.frame_count,
        snapshot.power_on ? 1U : 0U, snapshot.shutdown_pending ? 1U : 0U,
        gecko ? (snapshot.mems_enabled ? 1U : 0U) : (waveform_running ? 1U : 0U),
        scan_mems_phase_name(snapshot.mems_phase), (unsigned int)BOARD_MEMS_LINE_RAMP_US,
        (unsigned int)BOARD_MEMS_FLYBACK_RAMP_US, snapshot.config.sos_per_slot,
        gecko ? (snapshot.mems_only ? "MEMS_ONLY" : "GECKO") : "WAVEFORM",
        (unsigned long)snapshot.mems_slot_count, (unsigned long)snapshot.mems_frame_count,
        (unsigned long)scan_internal_period_us(&snapshot), amplitude, requested_amplitude,
        (unsigned int)BOARD_Y_AMPLITUDE_MAX_PERMILLE, gecko ? "GECKO" : "WAVEFORM", (unsigned long)points);
    UARTCMD_SendString(reply); /* Interrupts are enabled during bounded UART TX. */
}

static bool idle(void)
{
    return !stop_reply_pending && !requested_stop && !receive_fault &&
        scan.state == SCAN_IDLE && !scan.shutdown_pending &&
        FramePlayer_GetState() != PLAYER_PLAYING;
}

bool Firmware_Command(const char *text)
{
    char reply[96];
    uint32_t lock, delay = 0U;
    uint16_t amplitude = 0U, applied, requested;
    scan_error_t error = SCAN_OK;
    delay_parse_result_t parsed;
    amplitude_parse_result_t amplitude_parsed;
    if (strcmp(text, "STOP") == 0) {
        lock = board_lock();
        Firmware_RequestStopISR();
        board_unlock(lock);
        return true;
    }
    if (strcmp(text, "STATUS") == 0) { status(); return true; }
    if (!initialized) { UARTCMD_SendString("ERR:BOOT_NOT_READY\r\n"); return true; }
    if (strncmp(text, "MODE", 4U) == 0) {
        bool requested_gecko = strcmp(text, "MODE GECKO") == 0;
        bool valid_mode = requested_gecko || strcmp(text, "MODE WAVEFORM") == 0;
        lock = board_lock();
        if (!valid_mode) error = SCAN_BAD_CONFIG;
        else if (requested_gecko == gecko_mode) { /* Idempotent, including fault inspection. */ }
        else if (!idle()) error = SCAN_BAD_STATE;
        else {
            /* Drain trigger DMA before returning PA9 to waveform GPIO writes. */
            board_fast_stop_isr(false);
            (void)board_reference_only(false);
            gecko_mode = requested_gecko;
        }
        board_unlock(lock);
        if (error == SCAN_OK) {
            (void)snprintf(reply, sizeof(reply), "ACK:%s\r\n", text);
            UARTCMD_SendString(reply);
        } else {
            (void)snprintf(reply, sizeof(reply), "ERR:%s\r\n", scan_error_name(error));
            UARTCMD_SendString(reply);
        }
        return true;
    }
    /* These original commands never write the DAC in the Gecko mode. */
    if (strcmp(text, "CLR") == 0 || strncmp(text, "DATA,", 5U) == 0) {
        if (!gecko_mode) return false;
        UARTCMD_SendString("ERR:MODE_SELECT_WAVEFORM\r\n");
        return true;
    }
    if (strcmp(text, "LOAD_DONE") == 0) return false; /* Read-only count in either mode. */
    if (!gecko_mode) {
        if (strcmp(text, "START") == 0) {
            if (requested_stop || stop_reply_pending || receive_fault) {
                UARTCMD_SendString("ERR:BAD_STATE\r\n");
                return true;
            }
            return false;
        }
        UARTCMD_SendString("ERR:MODE_SELECT_GECKO\r\n");
        return true;
    }
    lock = board_lock();
    if (requested_stop || stop_reply_pending || receive_fault) error = SCAN_BAD_STATE;
    amplitude_parsed = scan_parse_y_amplitude(text, &amplitude);
    if (amplitude_parsed != YAMP_NOT_COMMAND) {
        if (error == SCAN_OK) {
            if (amplitude_parsed != YAMP_VALID) error = SCAN_BAD_CONFIG;
            else if (scan.state == SCAN_FAULT || scan.state == SCAN_STOPPING || scan.shutdown_pending)
                error = SCAN_BAD_STATE;
            else if (!board_profile_request_amplitude(amplitude)) error = SCAN_BAD_CONFIG;
            else if (scan.state == SCAN_IDLE && !board_profile_apply_pending()) error = SCAN_BAD_CONFIG;
        }
        applied = board_profile_amplitude();
        requested = board_profile_requested_amplitude();
        board_unlock(lock);
        if (error == SCAN_OK)
            (void)snprintf(reply, sizeof(reply), "ACK:YAMP REQUESTED_PM=%u APPLIED_PM=%u\r\n", requested, applied);
        else (void)snprintf(reply, sizeof(reply), "ERR:%s\r\n", scan_error_name(error));
        UARTCMD_SendString(reply);
        return true;
    }
    parsed = scan_parse_delay(text, scan_requested_delay(&scan), &delay);
    if (parsed != DELAY_NOT_COMMAND) {
        if (error == SCAN_OK) error = parsed == DELAY_VALID ? scan_set_delay(&scan, delay) : SCAN_BAD_CONFIG;
        delay = scan_requested_delay(&scan);
        board_unlock(lock);
        if (error == SCAN_OK)
            (void)snprintf(reply, sizeof(reply), "ACK:DELAY REQUESTED_US=%lu\r\n", (unsigned long)delay);
        else (void)snprintf(reply, sizeof(reply), "ERR:%s\r\n", scan_error_name(error));
        UARTCMD_SendString(reply);
        return true;
    }
    if (error == SCAN_OK) {
        if (strcmp(text, "START") == 0 || strcmp(text, "MEMS_START") == 0) {
            if (!board_profile_valid(&scan.config)) error = SCAN_BAD_CONFIG;
            else error = strcmp(text, "MEMS_START") == 0 ? scan_start_mems(&scan, board_now_us()) :
                scan_start(&scan, board_now_us(), board_at_speed());
        } else if (strcmp(text, "CLEAR") == 0) error = scan_clear_fault(&scan);
        else if (strcmp(text, "REF_ON") == 0 || strcmp(text, "REF_OFF") == 0) {
            if (scan.state != SCAN_IDLE) error = SCAN_BAD_STATE;
            else if (!board_reference_only(strcmp(text, "REF_ON") == 0)) error = SCAN_BAD_CONFIG;
        } else error = SCAN_BAD_CONFIG;
    }
    board_unlock(lock);
    if (error == SCAN_OK) (void)snprintf(reply, sizeof(reply), "ACK:%s\r\n", text);
    else (void)snprintf(reply, sizeof(reply), "ERR:%s\r\n", scan_error_name(error));
    UARTCMD_SendString(reply);
    return true;
}

void Firmware_ServiceRequests(void)
{
    if (receive_fault) {
        receive_fault = false;
        if (initialized && gecko_mode) scan_fail(&scan, SCAN_UART_RX, board_now_us());
        else FramePlayer_StopImmediate();
    }
    if (requested_stop) {
        requested_stop = false;
        if (initialized && gecko_mode) scan_stop(&scan, board_now_us());
        else FramePlayer_StopImmediate();
        stop_reply_pending = stop_reply_pending || requested_stop_reply;
        requested_stop_reply = false;
    }
}

void Firmware_Poll(void)
{
    bool reply = false;
    const char *playback_error = FramePlayer_TakeError();
    uint32_t lock = board_lock();
    Firmware_ServiceRequests();
    if (initialized && gecko_mode && scan.state == SCAN_IDLE && !scan.shutdown_pending &&
        !board_profile_apply_pending()) scan_fail(&scan, SCAN_BAD_CONFIG, board_now_us());
    if (stop_reply_pending && (!gecko_mode || !scan.shutdown_pending)) {
        stop_reply_pending = false;
        reply = true;
    }
    board_unlock(lock);
    if (reply) UARTCMD_SendAckCount("ACK:STOP", FramePlayer_GetLoadedCount());
    if (playback_error != NULL) UARTCMD_SendString(playback_error);
    if (initialized) board_watchdog_refresh();
}
