#ifndef SCAN_CONTROLLER_H
#define SCAN_CONTROLLER_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    SCAN_IDLE, SCAN_WAIT_POWER, SCAN_WAIT_SPEED, SCAN_WAIT_MEMS, SCAN_WAIT_SYNC,
    SCAN_RUNNING, SCAN_STOPPING, SCAN_FAULT
} scan_state_t;

typedef enum {
    SCAN_OK, SCAN_NOT_READY, SCAN_BAD_CONFIG, SCAN_BAD_STATE,
    SCAN_SPEED_TIMEOUT, SCAN_SPEED_LOST, SCAN_SOS_TIMEOUT,
    SCAN_SOS_PERIOD, SCAN_CAPTURE_OVERRUN, SCAN_DAC_FAILURE,
    SCAN_TRIGGER_DEADLINE, SCAN_LINE_OVERLAP, SCAN_START_FAILURE, SCAN_MEMS_MOVE_DEADLINE,
    SCAN_UART_RX
} scan_error_t;

typedef enum {
    MEMS_PHASE_OFF, MEMS_PHASE_BIAS_HOLD, MEMS_PHASE_MOVE_START, MEMS_PHASE_START_HOLD,
    MEMS_PHASE_SCANNING, MEMS_PHASE_MOVE_CENTER, MEMS_PHASE_CENTER_HOLD
} mems_phase_t;

typedef struct {
    bool profile_ready;
    uint32_t pwm_hz;
    uint16_t pwm_duty_permille;
    uint32_t power_on_wait_us;
    uint32_t disable_hold_us;
    uint32_t power_off_wait_us;
    uint32_t mems_bias_hold_us;
    uint32_t mems_step_us;
    uint16_t mems_move_steps;
    uint32_t mems_settle_us;
    uint32_t at_speed_hold_us;
    uint32_t at_speed_loss_hold_us;
    uint32_t speed_timeout_us;
    uint32_t sos_timeout_us;
    uint32_t sos_period_min_us;
    uint32_t sos_period_max_us;
    uint16_t qualify_sos_periods;
    uint16_t y_lines;
    uint16_t frame_slots;
    uint16_t sos_per_slot;
    uint32_t delay_us;
    uint32_t trigger_width_us;
    uint32_t dac_write_budget_us;
    uint32_t irq_guard_us;
} scan_config_t;

/* Calls must be serialized by the board port. No callback may log/block forever. */
typedef struct {
    void *context;
    bool (*motor)(void *context, bool enable);
    void (*mems_enable)(void *context, bool enable);
    /* A measured line and the blank full-range return can use different motion. */
    bool (*write_y)(void *context, uint16_t row, bool flyback);
    /* Called with SOS input gated and timer stopped, before the next SOS.
       Stage timing and output enable; hardware emits independently of DAC/IRQ. */
    bool (*prepare_pulse)(void *context, uint32_t delay_us, uint32_t width_us, bool emit);
    void (*cancel_pulse)(void *context);
    /* Commands the supply relay; this is not a measured power-good signal. */
    void (*power)(void *context, bool enable);
    /* EN and acquisition gating are independent: hold SOS closed during moves. */
    void (*sos_enable)(void *context, bool enable);
    bool (*write_bias)(void *context);
    /* step 0 captures the last commanded tuple; later steps move smoothly to
       first Y (to_start=true) or all-channel bias (false). */
    bool (*move_mems)(void *context, uint16_t step, uint16_t steps, bool to_start);
    /* Initialize the DAC without starting the polygon or its supply/reference. */
    bool (*init_mems)(void *context);
} scan_port_t;

typedef struct {
    scan_config_t config;
    scan_port_t port;
    scan_state_t state;
    scan_error_t error;
    bool at_speed;
    bool speed_loss_pending;
    bool have_sos;
    bool pending_pulse;
    bool pulse_prepared;
    bool have_pending_delay;
    bool power_on;
    bool shutdown_pending;
    bool power_shutdown_pending;
    bool mems_enabled;
    bool mems_only;
    mems_phase_t mems_phase;
    uint16_t mems_step;
    uint32_t mems_tick_us;
    uint16_t slot;
    uint16_t sos_subslot;
    uint16_t good_periods;
    uint32_t started_us;
    uint32_t shutdown_started_us;
    uint32_t speed_high_us;
    uint32_t speed_loss_started_us;
    uint32_t sync_started_us;
    uint32_t last_sos_us;
    uint32_t last_period_us;
    uint32_t pending_delay_us;
    uint32_t sos_count;
    uint32_t line_count;
    uint32_t frame_count;
    uint32_t mems_slot_tick_us;
    uint32_t mems_slot_count;
    uint32_t mems_frame_count;
} scan_controller_t;

scan_error_t scan_validate_config(const scan_config_t *config);
void scan_init(scan_controller_t *scan, const scan_config_t *config, const scan_port_t *port);
scan_error_t scan_start(scan_controller_t *scan, uint32_t now_us, bool at_speed);
scan_error_t scan_start_mems(scan_controller_t *scan, uint32_t now_us);
/* Internal diagnostic ticks are serialized by the board's 1 ms supervisor.
   No external SOS or digitizer pulse is involved. Late ticks never catch up. */
void scan_on_mems_tick(scan_controller_t *scan, uint32_t now_us);
uint32_t scan_internal_period_us(const scan_controller_t *scan);
scan_error_t scan_set_delay(scan_controller_t *scan, uint32_t delay_us);
uint32_t scan_requested_delay(const scan_controller_t *scan);
void scan_stop(scan_controller_t *scan, uint32_t now_us);
scan_error_t scan_clear_fault(scan_controller_t *scan);
void scan_poll(scan_controller_t *scan, uint32_t now_us, bool at_speed);
void scan_on_at_speed(scan_controller_t *scan, uint32_t now_us, bool at_speed);
void scan_on_sos(scan_controller_t *scan, uint32_t now_us);
bool scan_prepare_next_sos(scan_controller_t *scan, uint32_t now_us);
void scan_on_pulse_complete(scan_controller_t *scan);
void scan_fail(scan_controller_t *scan, scan_error_t error, uint32_t now_us);
const char *scan_state_name(scan_state_t state);
const char *scan_error_name(scan_error_t error);
const char *scan_mems_phase_name(mems_phase_t phase);

#endif
