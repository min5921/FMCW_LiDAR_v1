#include "scan_controller.h"

#include <limits.h>
#include <stddef.h>
#include <string.h>

static bool active(const scan_controller_t *s)
{
    return s->state == SCAN_WAIT_POWER || s->state == SCAN_WAIT_SPEED || s->state == SCAN_WAIT_MEMS || s->state == SCAN_WAIT_SYNC ||
           s->state == SCAN_RUNNING;
}

scan_error_t scan_validate_config(const scan_config_t *c)
{
    uint64_t occupied;
    if (c == NULL) return SCAN_BAD_CONFIG;
    if (!c->profile_ready) return SCAN_NOT_READY;
    if (c->pwm_hz == 0U || c->pwm_duty_permille == 0U ||
        c->pwm_duty_permille >= 1000U || c->y_lines == 0U ||
        c->frame_slots <= c->y_lines || c->qualify_sos_periods == 0U || c->sos_per_slot == 0U ||
        c->power_on_wait_us == 0U || c->disable_hold_us == 0U || c->power_off_wait_us == 0U ||
        c->mems_bias_hold_us == 0U || c->mems_step_us == 0U || c->mems_move_steps < 2U ||
        c->mems_settle_us == 0U ||
        c->at_speed_hold_us == 0U || c->speed_timeout_us <= c->at_speed_hold_us ||
        c->sos_period_min_us == 0U || c->sos_period_max_us < c->sos_period_min_us ||
        c->sos_timeout_us <= c->sos_period_max_us || c->delay_us == 0U ||
        c->trigger_width_us == 0U || c->dac_write_budget_us == 0U || c->irq_guard_us == 0U)
        return SCAN_BAD_CONFIG;
    if (c->power_on_wait_us >= INT32_MAX || c->disable_hold_us >= INT32_MAX ||
        c->power_off_wait_us >= INT32_MAX ||
        c->mems_bias_hold_us >= INT32_MAX || c->mems_settle_us >= INT32_MAX ||
        (uint64_t)c->mems_step_us * c->mems_move_steps >= INT32_MAX ||
        c->speed_timeout_us >= INT32_MAX || c->sos_timeout_us >= INT32_MAX ||
        c->at_speed_loss_hold_us >= INT32_MAX ||
        (uint64_t)c->sos_period_max_us * c->sos_per_slot >= INT32_MAX)
        return SCAN_BAD_CONFIG;
    /* Only MCU electrical timing is checked. Mechanical settling and digitizer
       record length are determined by the user's experiment/Alazar settings. */
    occupied = (uint64_t)c->delay_us + c->trigger_width_us + c->irq_guard_us;
    if (occupied >= c->sos_period_min_us ||
        (uint64_t)c->dac_write_budget_us + c->irq_guard_us >= c->sos_period_min_us)
        return SCAN_BAD_CONFIG;
    return SCAN_OK;
}

void scan_init(scan_controller_t *s, const scan_config_t *c, const scan_port_t *p)
{
    memset(s, 0, sizeof(*s));
    s->config = *c;
    s->port = *p;
    s->state = SCAN_IDLE;
}

static void acquisition_off(scan_controller_t *s)
{
    s->port.cancel_pulse(s->port.context);
    s->port.sos_enable(s->port.context, false);
    s->pending_pulse = false;
    s->pulse_prepared = false;
    s->speed_loss_pending = false;
}

static void mems_off(scan_controller_t *s)
{
    s->port.mems_enable(s->port.context, false);
    s->mems_enabled = false;
    s->mems_phase = MEMS_PHASE_OFF;
}

static void outputs_off(scan_controller_t *s)
{
    acquisition_off(s);
    mems_off(s);
    (void)s->port.motor(s->port.context, false);
}

static bool begin_shutdown(scan_controller_t *s, uint32_t now, bool immediate)
{
    bool ok = true;
    acquisition_off(s);
    (void)s->port.motor(s->port.context, false);
    /* Repeated STOP/faults must not postpone the supply shutdown. */
    if (s->power_on && !s->power_shutdown_pending) {
        s->shutdown_started_us = now;
        s->power_shutdown_pending = true;
    }
    if (immediate || !s->mems_enabled) mems_off(s);
    else if (s->mems_phase != MEMS_PHASE_MOVE_CENTER && s->mems_phase != MEMS_PHASE_CENTER_HOLD) {
        if (!s->port.move_mems(s->port.context, 0U, s->config.mems_move_steps, false)) {
            mems_off(s); ok = false;
        } else {
            s->mems_phase = MEMS_PHASE_MOVE_CENTER;
            s->mems_step = 0U;
            s->mems_tick_us = now;
        }
    }
    s->shutdown_pending = s->power_shutdown_pending || s->mems_enabled;
    return ok;
}

void scan_fail(scan_controller_t *s, scan_error_t error, uint32_t now)
{
    /* SOS may continue while the polygon coasts after shutdown. A later capture
       fault must not replace the original cause of stopping in STATUS. */
    if (s->state != SCAN_FAULT) s->error = error;
    s->state = SCAN_FAULT;
    /* Motion-related SPI/DAC failure cannot be repaired by sending more DAC
       commands. Other scan faults can park while acquisition is already off. */
    (void)begin_shutdown(s, now, error == SCAN_DAC_FAILURE);
}

uint32_t scan_requested_delay(const scan_controller_t *s)
{
    return s->have_pending_delay ? s->pending_delay_us : s->config.delay_us;
}

scan_error_t scan_set_delay(scan_controller_t *s, uint32_t delay)
{
    scan_config_t candidate = s->config;
    scan_error_t error;
    if (s->state == SCAN_FAULT || s->state == SCAN_STOPPING) return SCAN_BAD_STATE;
    candidate.delay_us = delay;
    candidate.profile_ready = true; /* Allows configuring the knob before hardware is ready. */
    error = scan_validate_config(&candidate);
    if (error != SCAN_OK) return error;
    if (active(s)) {
        s->pending_delay_us = delay;
        s->have_pending_delay = true;
    } else {
        s->config.delay_us = delay;
        s->have_pending_delay = false;
    }
    return SCAN_OK;
}

static void apply_pending_delay(scan_controller_t *s)
{
    if (s->have_pending_delay) {
        s->config.delay_us = s->pending_delay_us;
        s->have_pending_delay = false;
    }
}

static bool prepare_pulse(scan_controller_t *s, bool emit)
{
    uint32_t delay = scan_requested_delay(s);
    if (!s->port.prepare_pulse(s->port.context, delay, s->config.trigger_width_us, emit))
        return false;
    apply_pending_delay(s);
    s->pulse_prepared = emit;
    return true;
}

bool scan_prepare_next_sos(scan_controller_t *s, uint32_t now)
{
    if (s->mems_only || (s->state != SCAN_WAIT_SYNC && s->state != SCAN_RUNNING) || s->pending_pulse)
        return false;
    if (s->have_sos && (uint32_t)(now - s->last_sos_us) >= s->config.sos_period_min_us) {
        scan_fail(s, SCAN_TRIGGER_DEADLINE, now);
        return false;
    }
    if (!prepare_pulse(s, s->state == SCAN_RUNNING && s->sos_subslot == 0U &&
        s->slot < s->config.y_lines)) {
        scan_fail(s, SCAN_TRIGGER_DEADLINE, now);
        return false;
    }
    return true;
}

static bool begin_mems_start(scan_controller_t *s, uint32_t now)
{
    /* Both modes bias all four channels before enabling the HV outputs. */
    if (!s->port.write_bias(s->port.context)) {
        scan_fail(s, SCAN_DAC_FAILURE, now);
        return false;
    }
    s->port.mems_enable(s->port.context, true);
    s->mems_enabled = true;
    s->mems_phase = MEMS_PHASE_BIAS_HOLD;
    s->mems_tick_us = now;
    s->state = SCAN_WAIT_MEMS;
    return true;
}

static scan_error_t start(scan_controller_t *s, uint32_t now, bool speed, bool mems_only)
{
    scan_error_t error;
    if (s->state != SCAN_IDLE || s->shutdown_pending || s->power_on) return SCAN_BAD_STATE;
    error = scan_validate_config(&s->config);
    if (error != SCAN_OK) return error;
    if (s->port.motor == NULL || s->port.mems_enable == NULL ||
        s->port.write_y == NULL || s->port.prepare_pulse == NULL ||
        s->port.cancel_pulse == NULL || s->port.power == NULL ||
        s->port.sos_enable == NULL || s->port.write_bias == NULL || s->port.move_mems == NULL ||
        (mems_only && s->port.init_mems == NULL))
        return SCAN_BAD_CONFIG;
    outputs_off(s);
    s->error = SCAN_OK;
    s->started_us = now;
    s->speed_high_us = now;
    s->at_speed = speed;
    s->speed_loss_pending = false;
    s->slot = 0U;
    s->sos_subslot = 0U;
    s->good_periods = 0U;
    s->have_sos = false;
    s->last_period_us = 0U;
    s->sos_count = s->line_count = s->frame_count = 0U;
    s->mems_slot_count = s->mems_frame_count = 0U;
    s->mems_slot_tick_us = now;
    s->mems_only = mems_only;
    if (mems_only) {
        /* This path never calls motor(true), power(true), or prepare_pulse. */
        s->port.power(s->port.context, false);
        if (!s->port.init_mems(s->port.context)) {
            scan_fail(s, SCAN_DAC_FAILURE, now);
            return SCAN_DAC_FAILURE;
        }
        return begin_mems_start(s, now) ? SCAN_OK : SCAN_DAC_FAILURE;
    }
    s->state = SCAN_WAIT_POWER;
    s->port.power(s->port.context, true);
    s->power_on = true;
    return SCAN_OK;
}

scan_error_t scan_start(scan_controller_t *s, uint32_t now, bool speed)
{
    return start(s, now, speed, false);
}

scan_error_t scan_start_mems(scan_controller_t *s, uint32_t now)
{
    return start(s, now, false, true);
}

void scan_stop(scan_controller_t *s, uint32_t now)
{
    if (!begin_shutdown(s, now, false)) { scan_fail(s, SCAN_DAC_FAILURE, now); return; }
    /* STOP always shuts down, but an existing fault requires explicit CLEAR. */
    if (s->state != SCAN_FAULT) {
        apply_pending_delay(s);
        s->state = s->shutdown_pending ? SCAN_STOPPING : SCAN_IDLE;
        s->error = SCAN_OK;
    }
}

scan_error_t scan_clear_fault(scan_controller_t *s)
{
    if (s->shutdown_pending || s->state == SCAN_STOPPING) return SCAN_BAD_STATE;
    if (s->state == SCAN_FAULT) {
        outputs_off(s);
        s->state = SCAN_IDLE;
        s->error = SCAN_OK;
    }
    return SCAN_OK;
}

static bool speed_loss_expired(const scan_controller_t *s, uint32_t now)
{
    return (s->state == SCAN_WAIT_MEMS || s->state == SCAN_WAIT_SYNC || s->state == SCAN_RUNNING) &&
        s->speed_loss_pending &&
        (uint32_t)(now - s->speed_loss_started_us) >= s->config.at_speed_loss_hold_us;
}

static void check_speed_loss(scan_controller_t *s, uint32_t now)
{
    if (s->at_speed || (s->state != SCAN_WAIT_MEMS && s->state != SCAN_WAIT_SYNC && s->state != SCAN_RUNNING)) {
        s->speed_loss_pending = false;
        return;
    }
    if (!s->speed_loss_pending) {
        s->speed_loss_started_us = now;
        s->speed_loss_pending = true;
    }
    if (speed_loss_expired(s, now)) scan_fail(s, SCAN_SPEED_LOST, now);
}

void scan_on_at_speed(scan_controller_t *s, uint32_t now, bool speed)
{
    if (s->mems_only) {
        s->at_speed = speed; /* Observation only in this diagnostic mode. */
        s->speed_loss_pending = false;
        return;
    }
    /* Recovery at/after the deadline must not erase an expired loss interval.
       A recovery before it cancels the interval; separate glitches do not add. */
    if (speed_loss_expired(s, now)) {
        s->at_speed = speed;
        scan_fail(s, SCAN_SPEED_LOST, now);
        return;
    }
    if (speed && !s->at_speed) s->speed_high_us = now;
    s->at_speed = speed;
    check_speed_loss(s, now);
}

static bool move_step(scan_controller_t *s, uint32_t now, bool to_start)
{
    if ((uint32_t)(now - s->mems_tick_us) < s->config.mems_step_us) return true;
    /* Never catch up missed ticks with a larger jump or a burst of SPI writes. */
    ++s->mems_step;
    if (!s->port.move_mems(s->port.context, s->mems_step, s->config.mems_move_steps, to_start)) {
        scan_fail(s, SCAN_DAC_FAILURE, now);
        return false;
    }
    s->mems_tick_us = now;
    if (s->mems_step == s->config.mems_move_steps)
        s->mems_phase = to_start ? MEMS_PHASE_START_HOLD : MEMS_PHASE_CENTER_HOLD;
    return true;
}

static void poll_mems_start(scan_controller_t *s, uint32_t now)
{
    if (s->mems_phase == MEMS_PHASE_BIAS_HOLD) {
        if ((uint32_t)(now - s->mems_tick_us) >= s->config.mems_bias_hold_us) {
            if (!s->port.move_mems(s->port.context, 0U, s->config.mems_move_steps, true)) {
                scan_fail(s, SCAN_DAC_FAILURE, now); return;
            }
            s->mems_phase = MEMS_PHASE_MOVE_START;
            s->mems_step = 0U;
            s->mems_tick_us = now;
        }
    } else if (s->mems_phase == MEMS_PHASE_MOVE_START) {
        (void)move_step(s, now, true);
    } else if (s->mems_phase == MEMS_PHASE_START_HOLD &&
        (uint32_t)(now - s->mems_tick_us) >= s->config.mems_settle_us) {
        if (s->mems_only) {
            s->state = SCAN_RUNNING;
            s->mems_phase = MEMS_PHASE_SCANNING;
            s->mems_slot_tick_us = now;
            return; /* SOS stays gated; B-trigger stays physically Low. */
        }
        if (!prepare_pulse(s, false)) { scan_fail(s, SCAN_TRIGGER_DEADLINE, now); return; }
        s->state = SCAN_WAIT_SYNC;
        s->mems_phase = MEMS_PHASE_SCANNING;
        s->sync_started_us = now;
        s->have_sos = false;
        s->good_periods = 0U;
        s->port.sos_enable(s->port.context, true);
    }
}

void scan_poll(scan_controller_t *s, uint32_t now, bool speed)
{
    const scan_config_t *c = &s->config;
    scan_on_at_speed(s, now, speed);
    if (s->shutdown_pending) {
        uint32_t elapsed = now - s->shutdown_started_us;
        if (s->power_shutdown_pending && s->power_on) {
            /* Keep the supply until the MEMS park/EN sequence is complete.
               Gecko ENABLE was already released at the start of shutdown. */
            if (elapsed >= c->disable_hold_us && !s->mems_enabled) {
                s->port.power(s->port.context, false);
                s->power_on = false;
                s->shutdown_started_us = now;
            }
        } else if (s->power_shutdown_pending && elapsed >= c->power_off_wait_us) {
            s->power_shutdown_pending = false;
        }
        if (s->mems_phase == MEMS_PHASE_MOVE_CENTER) (void)move_step(s, now, false);
        else if (s->mems_phase == MEMS_PHASE_CENTER_HOLD &&
            (uint32_t)(now - s->mems_tick_us) >= c->mems_settle_us) mems_off(s);
        s->shutdown_pending = s->power_shutdown_pending || s->mems_enabled;
        if (!s->shutdown_pending && s->state == SCAN_STOPPING) s->state = SCAN_IDLE;
        return;
    }
    if (s->state == SCAN_WAIT_POWER) {
        if ((uint32_t)(now - s->started_us) >= c->power_on_wait_us) {
            s->state = SCAN_WAIT_SPEED;
            s->started_us = s->speed_high_us = now;
            /* A stale At Speed Low before supply-on never qualifies MEMS. */
            s->at_speed = speed;
            if (!s->port.motor(s->port.context, true))
                scan_fail(s, SCAN_START_FAILURE, now);
        }
    } else if (s->state == SCAN_WAIT_SPEED) {
        if ((uint32_t)(now - s->started_us) >= c->speed_timeout_us) {
            scan_fail(s, SCAN_SPEED_TIMEOUT, now);
        } else if (s->at_speed && (uint32_t)(now - s->speed_high_us) >= c->at_speed_hold_us) {
            (void)begin_mems_start(s, now);
        }
    } else if (s->state == SCAN_WAIT_MEMS) {
        poll_mems_start(s, now);
    } else if (!s->mems_only && (s->state == SCAN_WAIT_SYNC || s->state == SCAN_RUNNING)) {
        uint32_t reference = s->have_sos ? s->last_sos_us : s->sync_started_us;
        if ((uint32_t)(now - reference) >= c->sos_timeout_us)
            scan_fail(s, SCAN_SOS_TIMEOUT, now);
    }
}

uint32_t scan_internal_period_us(const scan_controller_t *s)
{
    if (!s->mems_only) return 0U;
    return (uint32_t)(((uint64_t)s->config.sos_period_min_us +
        s->config.sos_period_max_us) / 2U * s->config.sos_per_slot);
}

void scan_on_mems_tick(scan_controller_t *s, uint32_t now)
{
    uint32_t period;
    bool flyback;
    if (!s->mems_only || s->state != SCAN_RUNNING) return;
    period = scan_internal_period_us(s);
    if ((uint32_t)(now - s->mems_slot_tick_us) < period) return;
    /* No burst or larger jump after a delayed supervisor tick. This diagnostic
       timebase may stretch under load; it is not an acquisition reference. */
    s->mems_slot_tick_us = now;
    apply_pending_delay(s);
    flyback = s->slot >= s->config.y_lines;
    if ((!flyback || s->slot == s->config.y_lines) &&
        !s->port.write_y(s->port.context, flyback ? 0U : s->slot, flyback)) {
        scan_fail(s, SCAN_DAC_FAILURE, now);
        return;
    }
    ++s->mems_slot_count;
    if (++s->slot == s->config.frame_slots) {
        s->slot = 0U;
        ++s->mems_frame_count;
    }
}

void scan_on_sos(scan_controller_t *s, uint32_t now)
{
    const scan_config_t *c = &s->config;
    bool had_sos = s->have_sos;
    if (s->mems_only) return;
    s->sos_count++;
    if (!active(s) || s->state == SCAN_WAIT_POWER || s->state == SCAN_WAIT_SPEED || s->state == SCAN_WAIT_MEMS) {
        s->port.cancel_pulse(s->port.context);
        return;
    }
    /* The same grace applies here; the SOS path must not bypass debounce. */
    check_speed_loss(s, now);
    if (s->state == SCAN_FAULT) return;
    if (had_sos) {
        s->last_period_us = now - s->last_sos_us;
        if (s->last_period_us < c->sos_period_min_us || s->last_period_us > c->sos_period_max_us) {
            scan_fail(s, SCAN_SOS_PERIOD, now);
            return;
        }
    }
    s->last_sos_us = now;
    s->have_sos = true;
    if (s->state == SCAN_WAIT_SYNC) {
        s->port.cancel_pulse(s->port.context);
        if (had_sos && s->good_periods < c->qualify_sos_periods) s->good_periods++;
        if (s->good_periods >= c->qualify_sos_periods) {
            s->slot = 0U;
            s->sos_subslot = 0U;
            s->state = SCAN_RUNNING;
        }
        return; /* The qualifying SOS itself is always blank. */
    }
    if (s->pending_pulse) {
        scan_fail(s, SCAN_LINE_OVERLAP, now);
        return;
    }
    /* Validate/count every physical SOS. Only one in N advances Y and emits
       a line trigger; intermediate pulses remain blank while motion proceeds. */
    if (s->sos_subslot != 0U) {
        ++s->sos_subslot;
        if (s->sos_subslot == c->sos_per_slot) s->sos_subslot = 0U;
        s->pulse_prepared = false;
        return;
    }
    s->sos_subslot = c->sos_per_slot > 1U ? 1U : 0U;
    if (s->slot < c->y_lines) {
        if (!s->pulse_prepared) {
            scan_fail(s, SCAN_TRIGGER_DEADLINE, now);
            return;
        }
        s->pulse_prepared = false;
        /* The hardware pulse may finish during DAC work. Mark it first so the
           queued timer update is accounted for after this SOS is processed. */
        s->pending_pulse = true;
        if (!s->port.write_y(s->port.context, s->slot, false)) {
            scan_fail(s, SCAN_DAC_FAILURE, now);
            return;
        }
    } else {
        s->port.cancel_pulse(s->port.context);
        s->pulse_prepared = false;
        if (s->slot == c->y_lines) {
            if (!s->port.write_y(s->port.context, 0U, true)) {
                scan_fail(s, SCAN_DAC_FAILURE, now);
                return;
            }
        }
        s->slot++;
        if (s->slot == c->frame_slots) s->slot = 0U;
    }
}

void scan_on_pulse_complete(scan_controller_t *s)
{
    s->port.cancel_pulse(s->port.context);
    if (s->mems_only) return;
    if (s->state != SCAN_RUNNING || !s->pending_pulse) return;
    s->pending_pulse = false;
    s->line_count++;
    s->slot++;
    if (s->slot == s->config.y_lines) s->frame_count++;
}

const char *scan_state_name(scan_state_t state)
{
    switch (state) {
    case SCAN_IDLE: return "IDLE";
    case SCAN_WAIT_POWER: return "WAIT_POWER";
    case SCAN_WAIT_SPEED: return "WAIT_SPEED";
    case SCAN_WAIT_MEMS: return "WAIT_MEMS";
    case SCAN_WAIT_SYNC: return "WAIT_SYNC";
    case SCAN_RUNNING: return "RUNNING";
    case SCAN_STOPPING: return "STOPPING";
    case SCAN_FAULT: return "FAULT";
    default: return "UNKNOWN";
    }
}

const char *scan_mems_phase_name(mems_phase_t phase)
{
    switch (phase) {
    case MEMS_PHASE_OFF: return "OFF";
    case MEMS_PHASE_BIAS_HOLD: return "BIAS_HOLD";
    case MEMS_PHASE_MOVE_START: return "MOVE_START";
    case MEMS_PHASE_START_HOLD: return "START_HOLD";
    case MEMS_PHASE_SCANNING: return "SCANNING";
    case MEMS_PHASE_MOVE_CENTER: return "MOVE_CENTER";
    case MEMS_PHASE_CENTER_HOLD: return "CENTER_HOLD";
    default: return "UNKNOWN";
    }
}

const char *scan_error_name(scan_error_t error)
{
    switch (error) {
    case SCAN_OK: return "OK";
    case SCAN_NOT_READY: return "PROFILE_NOT_READY";
    case SCAN_BAD_CONFIG: return "BAD_CONFIG";
    case SCAN_BAD_STATE: return "BAD_STATE";
    case SCAN_SPEED_TIMEOUT: return "SPEED_TIMEOUT";
    case SCAN_SPEED_LOST: return "SPEED_LOST";
    case SCAN_SOS_TIMEOUT: return "SOS_TIMEOUT";
    case SCAN_SOS_PERIOD: return "SOS_PERIOD";
    case SCAN_CAPTURE_OVERRUN: return "CAPTURE_OVERRUN";
    case SCAN_DAC_FAILURE: return "DAC_FAILURE";
    case SCAN_TRIGGER_DEADLINE: return "TRIGGER_DEADLINE";
    case SCAN_LINE_OVERLAP: return "LINE_OVERLAP";
    case SCAN_START_FAILURE: return "START_FAILURE";
    case SCAN_MEMS_MOVE_DEADLINE: return "MEMS_MOVE_DEADLINE";
    case SCAN_UART_RX: return "UART_RX";
    default: return "UNKNOWN";
    }
}
