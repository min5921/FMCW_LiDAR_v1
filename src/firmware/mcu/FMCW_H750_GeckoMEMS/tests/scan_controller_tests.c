#include "scan_controller.h"
#include "board_profile.h"
#include "scan_commands.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* CHECK always runs in Release too; do not hide checks behind NDEBUG/assert. */
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "Failed: %s (%s:%d)\n", #x, __FILE__, __LINE__); exit(1); } } while (0)
typedef enum {
    PULSE_OFF, MEMS_OFF, MOTOR_OFF, MOTOR_ON, WRITE_Y, MEMS_ON, PULSE_ARM, POWER_ON, POWER_OFF, SOS_ON, SOS_OFF, WRITE_BIAS
} event_t;

typedef struct {
    bool motor, mems, pulse, armed, power, motor_ok, dac_ok, gate_ok, sos;
    uint32_t move_calls;
    y_dac_row_t current, move_start, move_end;
    uint32_t writes, pulses, mems_enables;
    uint32_t pulse_delay, pulse_width;
    uint16_t last_row;
    uint32_t flyback_writes;
    bool trace;
    event_t events[1024];
    size_t event_count;
} fake_t;

static void event(fake_t *f, event_t e)
{
    if (!f->trace) return;
    CHECK(f->event_count < sizeof(f->events) / sizeof(f->events[0]));
    f->events[f->event_count++] = e;
}

static void expect_events(fake_t *f, const event_t *expected, size_t count)
{
    size_t i;
    CHECK(f->event_count == count);
    for (i = 0U; i < count; ++i) CHECK(f->events[i] == expected[i]);
    f->event_count = 0U;
}

static bool motor(void *p, bool e)
{
    fake_t *f = p; event(f, e ? MOTOR_ON : MOTOR_OFF);
    f->motor = e; return !e || f->motor_ok;
}
static void mems(void *p, bool e)
{
    fake_t *f = p; event(f, e ? MEMS_ON : MEMS_OFF);
    f->mems = e; if (e) f->mems_enables++;
}
static bool write_y(void *p, uint16_t row, bool flyback)
{
    fake_t *f = p; event(f, WRITE_Y);
    if (flyback) { CHECK(row == 0U && !f->armed); ++f->flyback_writes; }
    f->writes++; f->last_row = row; f->current = board_y_rows[row]; return f->dac_ok;
}
static bool prepare(void *p, uint32_t delay, uint32_t width, bool emit)
{
    fake_t *f = p;
    if (!f->gate_ok) return false;
    CHECK(!f->pulse);
    if (emit) event(f, PULSE_ARM);
    f->armed = emit; f->pulse_delay = delay; f->pulse_width = width; return true;
}
static void cancel(void *p)
{
    fake_t *f = p; event(f, PULSE_OFF); f->pulse = f->armed = false;
}

static void power(void *p, bool on)
{
    fake_t *f = p; event(f, on ? POWER_ON : POWER_OFF); f->power = on;
    if (!on) CHECK(!f->motor && !f->mems && !f->pulse);
}

static void sos(void *p, bool on) { fake_t *f = p; f->sos = on; event(f, on ? SOS_ON : SOS_OFF); }
static bool bias(void *p)
{ fake_t *f = p; event(f, WRITE_BIAS); f->current = board_bias; return f->dac_ok; }
static bool move(void *p, uint16_t step, uint16_t steps, bool to_start)
{
    fake_t *f = p;
    CHECK(f->mems && !f->sos && !f->pulse && step <= steps);
    ++f->move_calls;
    if (step == 0U) { f->move_start = f->current; f->move_end = to_start ? board_y_rows[0] : board_bias; }
    if (!f->dac_ok || !board_mems_interpolate(&f->current, &f->move_start, &f->move_end, step, steps)) return false;
    if (to_start && step == steps) { event(f, WRITE_Y); ++f->writes; f->last_row = 0U; }
    return true;
}

static scan_config_t config(void)
{
    scan_config_t c = board_scan_config;
    c.profile_ready = true;
    c.power_on_wait_us = c.disable_hold_us = c.power_off_wait_us = 1U;
    c.at_speed_hold_us = 1000U;
    c.mems_bias_hold_us = c.mems_step_us = c.mems_settle_us = 1U;
    c.mems_move_steps = 2U;
    c.at_speed_loss_hold_us = 0U; /* Legacy immediate-fault fixtures; grace is tested separately. */
    c.speed_timeout_us = 30000U;
    c.sos_period_min_us = 3900U;
    c.sos_period_max_us = 4100U;
    c.delay_us = 500U;
    c.trigger_width_us = 10U;
    return c;
}

static void init(scan_controller_t *s, fake_t *f)
{
    scan_config_t c = config();
    scan_port_t p = { f, motor, mems, write_y, prepare, cancel, power, sos, bias, move, NULL };
    memset(f, 0, sizeof(*f)); f->motor_ok = f->dac_ok = f->gate_ok = true;
    scan_init(s, &c, &p);
}

/* Logical accepted-pulse model. Actual pre-IRQ timing and short UIF handling
   are exercised separately by the ARM register test. */
static void model_sos(scan_controller_t *s, uint32_t now)
{
    fake_t *f = s->port.context;
    bool armed = f->armed;
    f->armed = false;
    scan_on_sos(s, now);
    if (armed && s->state == SCAN_RUNNING && s->pending_pulse) {
        f->pulse = true;
        f->pulses++;
    }
}

static void model_complete(scan_controller_t *s)
{
    uint32_t finished = s->last_sos_us + s->config.delay_us + s->config.trigger_width_us;
    scan_on_pulse_complete(s);
    if (s->state == SCAN_WAIT_SYNC || s->state == SCAN_RUNNING)
        (void)scan_prepare_next_sos(s, finished);
}

#define scan_on_sos model_sos
#define scan_on_pulse_complete model_complete

/* Keep old scan-only fixtures short. Production sequence timing is exercised
   explicitly below using board_scan_config and every supervisor tick. */
static void model_poll(scan_controller_t *s, uint32_t now, bool speed)
{
    uint32_t i;
    scan_poll(s, now, speed);
    if (s->config.mems_step_us != 1U) return;
    for (i = 1U; s->state == SCAN_WAIT_MEMS && i <= 5U; ++i) scan_poll(s, now + i, speed);
}
#define scan_poll model_poll

/* Existing line tests run after completing the separate supply phase. */
static scan_error_t start_motor(scan_controller_t *s, uint32_t now, bool speed)
{
    scan_error_t e = scan_start(s, now - 1U, speed);
    if (e != SCAN_OK) return e;
    scan_poll(s, now, speed);
    return s->error;
}

static void stop_motor(scan_controller_t *s, uint32_t now)
{
    scan_stop(s, now);
    { uint32_t i; for (i = 1U; s->shutdown_pending && i <= 10U; ++i) scan_poll(s, now + i, false); }
}

static uint32_t ready_delay(scan_controller_t *s, fake_t *f, uint32_t base, uint32_t delay)
{
    uint32_t i;
    init(s, f);
    CHECK(scan_set_delay(s, delay) == SCAN_OK);
    CHECK(start_motor(s, base, false) == SCAN_OK);
    CHECK(f->motor && !f->mems && !f->pulse);
    scan_on_at_speed(s, base + 100U, true);
    scan_poll(s, base + 1099U, true);
    CHECK(s->state == SCAN_WAIT_SPEED);
    scan_poll(s, base + 1100U, true);
    CHECK(s->state == SCAN_WAIT_SYNC && f->mems && f->last_row == 0U);
    for (i = 1U; i <= 4U; ++i) {
        scan_on_sos(s, base + i * 4000U);
        scan_on_pulse_complete(s);
    }
    CHECK(s->state == SCAN_RUNNING && f->pulses == 0U);
    return base + 20000U;
}

static uint32_t ready(scan_controller_t *s, fake_t *f, uint32_t base)
{
    return ready_delay(s, f, base, 500U);
}

static void fault_off(scan_controller_t *s, const fake_t *f, scan_error_t e)
{
    uint32_t now = s->shutdown_started_us, i;
    if (s->state != SCAN_FAULT || s->error != e)
        fprintf(stderr, "expected fault %s; got %s/%s\n", scan_error_name(e), scan_state_name(s->state), scan_error_name(s->error));
    CHECK(s->state == SCAN_FAULT && s->error == e && !f->motor && !f->pulse && !f->sos);
    CHECK(f->power && s->shutdown_pending);
    CHECK(scan_clear_fault(s) == SCAN_BAD_STATE);
    for (i = 1U; s->shutdown_pending && i <= 10U; ++i) scan_poll(s, now + i, false);
    CHECK(!f->mems && !f->power && !s->shutdown_pending && s->state == SCAN_FAULT);
}

static void test_config(void)
{
    scan_config_t c = config();
    CHECK(scan_validate_config(&board_scan_config) == SCAN_OK);
    CHECK(board_profile_valid(&board_scan_config));
    c = board_scan_config;
    c.delay_us = 1U; CHECK(scan_validate_config(&c) == SCAN_OK);
    c.delay_us = 3739U; CHECK(scan_validate_config(&c) == SCAN_OK);
    c.delay_us = 3740U; CHECK(scan_validate_config(&c) == SCAN_BAD_CONFIG);
    c = config();
    c.profile_ready = false; CHECK(scan_validate_config(&c) == SCAN_NOT_READY);
    c = config();
    CHECK(scan_validate_config(&c) == SCAN_OK);
    c = config(); c.dac_write_budget_us = UINT32_MAX;
    CHECK(scan_validate_config(&c) == SCAN_BAD_CONFIG);
    c = config(); c.delay_us = 0U; CHECK(scan_validate_config(&c) == SCAN_BAD_CONFIG);
    c = config(); c.trigger_width_us = 3400U; CHECK(scan_validate_config(&c) == SCAN_BAD_CONFIG);
    c = config(); c.frame_slots = 24U; CHECK(scan_validate_config(&c) == SCAN_BAD_CONFIG);
    c = config(); c.delay_us = 3839U; CHECK(scan_validate_config(&c) == SCAN_OK);
    c.delay_us = 3840U; CHECK(scan_validate_config(&c) == SCAN_BAD_CONFIG);
    c = config(); c.delay_us = UINT32_MAX; CHECK(scan_validate_config(&c) == SCAN_BAD_CONFIG);
    c = config(); c.dac_write_budget_us = 100U; c.delay_us = 1U;
    CHECK(scan_validate_config(&c) == SCAN_OK);
    c = config(); c.at_speed_loss_hold_us = INT32_MAX; CHECK(scan_validate_config(&c) == SCAN_BAD_CONFIG);
}

static void test_y_positions(void)
{
    scan_config_t c = config();
    size_t i;
    CHECK(!board_profile_valid(&c)); /* No uninitialized DAC table accepted. */
    CHECK(!board_profile_request_amplitude(300U) && !board_profile_apply_pending());
    board_profile_init();
    CHECK(board_profile_valid(&c) && board_y_row_count == 24U);
#if BOARD_MEMS_Y_USE_AB
    CHECK(board_y_rows[0].a == 39321U && board_y_rows[0].b == 19661U);
    CHECK(board_y_rows[23].a == 19661U && board_y_rows[23].b == 39321U);
    CHECK(board_y_rows[11].a == 29918U && board_y_rows[11].b == 29063U);
    CHECK(board_y_rows[12].a == 29063U && board_y_rows[12].b == 29918U);
#else
    CHECK(board_y_rows[0].c == 39321U && board_y_rows[0].d == 19661U);
    CHECK(board_y_rows[23].c == 19661U && board_y_rows[23].d == 39321U);
    CHECK(board_y_rows[11].c == 29918U && board_y_rows[11].d == 29063U);
    CHECK(board_y_rows[12].c == 29063U && board_y_rows[12].d == 29918U);
#endif
    for (i = 0U; i < board_y_row_count; ++i) {
#if BOARD_MEMS_Y_USE_AB
        CHECK(board_y_rows[i].c == 29491U && board_y_rows[i].d == 29491U);
        CHECK(board_y_rows[i].a == board_y_rows[23U-i].b);
        if (i > 0U) {
            int difference = board_y_rows[i-1U].a - board_y_rows[i].a;
#else
        CHECK(board_y_rows[i].a == 29491U && board_y_rows[i].b == 29491U);
        CHECK(board_y_rows[i].c == board_y_rows[23U-i].d);
        if (i > 0U) {
            int difference = board_y_rows[i-1U].c - board_y_rows[i].c;
#endif
            CHECK(difference == 854 || difference == 855); /* Uniform spacing, DAC quantization. */
        }
    }
    /* The fixed pair must remain centered; bounds follow the selected pair. */
#if BOARD_MEMS_Y_USE_AB
    board_y_rows[0].c = 29492U;
#else
    board_y_rows[0].a = 29492U;
#endif
    CHECK(!board_profile_valid(&c));
    board_profile_init();
#if BOARD_MEMS_Y_USE_AB
    board_y_rows[0].a = 19660U;
#else
    board_y_rows[0].c = 19660U;
#endif
    CHECK(!board_profile_valid(&c));
    board_profile_init();
    CHECK(board_profile_valid(&c));
}

static void check_amplitude_rows(uint16_t value, uint16_t high, uint16_t low)
{
    size_t i;
    CHECK(board_profile_amplitude() == value);
    CHECK(board_profile_requested_amplitude() == value);
    CHECK(board_profile_valid(&board_scan_config));
    for (i = 0U; i < board_y_row_count; ++i) {
#if BOARD_MEMS_Y_USE_AB
        const uint16_t positive = board_y_rows[i].a, negative = board_y_rows[i].b;
        CHECK(board_y_rows[i].c == board_bias.c && board_y_rows[i].d == board_bias.d);
        CHECK(positive == board_y_rows[23U-i].b);
        if (i != 0U) CHECK(positive <= board_y_rows[i-1U].a && negative >= board_y_rows[i-1U].b);
#else
        const uint16_t positive = board_y_rows[i].c, negative = board_y_rows[i].d;
        CHECK(board_y_rows[i].a == board_bias.a && board_y_rows[i].b == board_bias.b);
        CHECK(positive == board_y_rows[23U-i].d);
        if (i != 0U) CHECK(positive <= board_y_rows[i-1U].c && negative >= board_y_rows[i-1U].d);
#endif
        CHECK(positive >= low && positive <= high && negative >= low && negative <= high);
        CHECK((uint32_t)positive + negative >= 58981U && (uint32_t)positive + negative <= 58982U);
        if (i == 0U) CHECK(positive == high && negative == low);
        if (i == 23U) CHECK(positive == low && negative == high);
    }
}

static void test_y_amplitude(void)
{
    y_dac_row_t original[BOARD_Y_POINT_COUNT];
    y_dac_row_t halfway;
    board_profile_init();
    check_amplitude_rows(500U, 39321U, 19661U);
    memcpy(original, board_y_rows, sizeof(original));
    CHECK(board_profile_apply_pending()); /* No pending change remains valid. */
    CHECK(board_profile_request_amplitude(300U));
    CHECK(board_profile_amplitude() == 500U && board_profile_requested_amplitude() == 300U);
    CHECK(memcmp(original, board_y_rows, sizeof(original)) == 0);
    CHECK(board_profile_valid(&board_scan_config)); /* Staging cannot invalidate active rows. */
    CHECK(!board_profile_request_amplitude(1001U) && !board_profile_request_amplitude(UINT16_MAX));
    CHECK(board_profile_requested_amplitude() == 300U && board_profile_amplitude() == 500U);
    CHECK(memcmp(original, board_y_rows, sizeof(original)) == 0);
    CHECK(board_profile_apply_pending());
    check_amplitude_rows(300U, 35389U, 23593U);
    CHECK(board_profile_request_amplitude(0U) && board_profile_apply_pending());
    check_amplitude_rows(0U, 29491U, 29491U);
    CHECK(board_profile_request_amplitude(800U) && board_profile_apply_pending());
    check_amplitude_rows(800U, 45219U, 13762U);
    CHECK(board_profile_request_amplitude(1000U) && board_profile_apply_pending());
    check_amplitude_rows(1000U, 49151U, 9830U);
    CHECK(board_mems_interpolate(&halfway, &board_y_rows[23], &board_y_rows[0], 5U, 10U));
    CHECK(board_mems_interpolate(&halfway, &board_y_rows[23], &board_bias, 200U, 200U));
    CHECK(memcmp(&halfway, &board_bias, sizeof(halfway)) == 0);
    /* Reject both a real envelope breach and an in-envelope table corruption. */
#if BOARD_MEMS_Y_USE_AB
    board_y_rows[0].a = 49152U;
#else
    board_y_rows[0].c = 49152U;
#endif
    CHECK(!board_profile_valid(&board_scan_config) && !board_profile_apply_pending());
    board_profile_init();
#if BOARD_MEMS_Y_USE_AB
    ++board_y_rows[0].b;
#else
    ++board_y_rows[0].d;
#endif
    CHECK(!board_profile_valid(&board_scan_config));
    board_profile_init();
    CHECK(board_profile_request_amplitude(800U));
    board_profile_init(); /* A reset restores applied and requested defaults together. */
    check_amplitude_rows(500U, 39321U, 19661U);
}

static void test_y_amplitude_commands(void)
{
    uint16_t result = 123U;
    size_t i;
    static const char *const invalid[] = {
        "YAMP", "YAMP ", "YAMP .3", "YAMP +0.3", "YAMP -0.3", "YAMP 0.",
        "YAMP 0.0000", "YAMP 0.8000", "YAMP 1.001", "YAMP 1.1", "YAMP 2",
        "YAMP 00.3", "YAMP 99999999999999999999999999999999", "YAMP nan", "YAMP inf",
        "YAMP 3e-1", "YAMP 0.3 trailing", "YAMP 0.3.0", "YAMP 0.3\t", "YAMP 0 0"
    };
    CHECK(scan_parse_y_amplitude("YAMP 0", &result) == YAMP_VALID && result == 0U);
    CHECK(scan_parse_y_amplitude("YAMP 0.000", &result) == YAMP_VALID && result == 0U);
    CHECK(scan_parse_y_amplitude("YAMP 0.3", &result) == YAMP_VALID && result == 300U);
    CHECK(scan_parse_y_amplitude("YAMP 0.30", &result) == YAMP_VALID && result == 300U);
    CHECK(scan_parse_y_amplitude("YAMP 0.300", &result) == YAMP_VALID && result == 300U);
    CHECK(scan_parse_y_amplitude("YAMP 0.001", &result) == YAMP_VALID && result == 1U);
    CHECK(scan_parse_y_amplitude("YAMP   0.8  ", &result) == YAMP_VALID && result == 800U);
    CHECK(scan_parse_y_amplitude("YAMP 0.801", &result) == YAMP_VALID && result == 801U);
    CHECK(scan_parse_y_amplitude("YAMP 1", &result) == YAMP_VALID && result == 1000U);
    CHECK(scan_parse_y_amplitude("YAMP 1.0", &result) == YAMP_VALID && result == 1000U);
    CHECK(scan_parse_y_amplitude("YAMP 1.000", &result) == YAMP_VALID && result == 1000U);
    CHECK(scan_parse_y_amplitude("STATUS", &result) == YAMP_NOT_COMMAND);
    CHECK(scan_parse_y_amplitude("YAMPX 0.3", &result) == YAMP_NOT_COMMAND);
    CHECK(scan_parse_y_amplitude(NULL, &result) == YAMP_NOT_COMMAND);
    CHECK(scan_parse_y_amplitude("YAMP 0.3", NULL) == YAMP_INVALID);
    for (i = 0U; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
        result = 123U;
        CHECK(scan_parse_y_amplitude(invalid[i], &result) == YAMP_INVALID && result == 123U);
    }
}

static void test_delay_commands(void)
{
    uint32_t result = 123U;
    CHECK(scan_parse_delay("DELAY 500", 100U, &result) == DELAY_VALID && result == 500U);
    CHECK(scan_parse_delay("DELAY +10", 500U, &result) == DELAY_VALID && result == 510U);
    CHECK(scan_parse_delay("DELAY -1", 510U, &result) == DELAY_VALID && result == 509U);
    CHECK(scan_parse_delay("DELAY   500  ", 0U, &result) == DELAY_VALID && result == 500U);
    CHECK(scan_parse_delay("STATUS", 500U, &result) == DELAY_NOT_COMMAND);
    CHECK(scan_parse_delay("DELAYX 500", 500U, &result) == DELAY_NOT_COMMAND);
    CHECK(scan_parse_delay("DELAY", 500U, &result) == DELAY_INVALID);
    CHECK(scan_parse_delay("DELAY +", 500U, &result) == DELAY_INVALID);
    CHECK(scan_parse_delay("DELAY 500 garbage", 500U, &result) == DELAY_INVALID);
    CHECK(scan_parse_delay("DELAY -501", 500U, &result) == DELAY_INVALID);
    CHECK(scan_parse_delay("DELAY 4294967296", 500U, &result) == DELAY_INVALID);
    CHECK(scan_parse_delay("DELAY +1", UINT32_MAX, &result) == DELAY_INVALID);
}

static void test_live_delay(void)
{
    scan_controller_t s; fake_t f; uint32_t result;
    uint32_t t = ready(&s, &f, 0U);
    scan_on_sos(&s, t);
    CHECK(f.pulse && f.pulse_delay == 500U && f.pulse_width == 10U);
    CHECK(scan_set_delay(&s, 750U) == SCAN_OK);
    CHECK(s.config.delay_us == 500U && scan_requested_delay(&s) == 750U && f.pulse);
    CHECK(scan_parse_delay("DELAY +10", scan_requested_delay(&s), &result) == DELAY_VALID);
    CHECK(scan_set_delay(&s, result) == SCAN_OK && scan_requested_delay(&s) == 760U);
    CHECK(scan_set_delay(&s, 0U) == SCAN_BAD_CONFIG && scan_requested_delay(&s) == 760U);
    CHECK(scan_set_delay(&s, 4000U) == SCAN_BAD_CONFIG && f.pulse_delay == 500U);
    scan_on_pulse_complete(&s);
    scan_on_sos(&s, t + 4000U);
    CHECK(s.config.delay_us == 760U && f.pulse && f.pulse_delay == 760U);
    CHECK(!s.have_pending_delay);
    CHECK(scan_set_delay(&s, 100U) == SCAN_OK);
    stop_motor(&s, t);
    CHECK(s.config.delay_us == 100U && !f.pulse);
    s.config.profile_ready = false;
    CHECK(scan_set_delay(&s, 600U) == SCAN_OK && !s.config.profile_ready);
    CHECK(start_motor(&s, t, false) == SCAN_NOT_READY); /* Knob never enables hardware. */
}

static void test_frames(uint32_t base, uint32_t delay)
{
    scan_controller_t s; fake_t f; uint32_t frame, slot;
    uint32_t t = ready_delay(&s, &f, base, delay);
    for (frame = 0U; frame < 10U; ++frame) {
        for (slot = 0U; slot < 25U; ++slot, t += 4000U) {
            uint32_t previous = f.pulses;
            scan_on_sos(&s, t);
            CHECK(s.state == SCAN_RUNNING);
            if (slot < 24U) {
                CHECK(f.last_row == slot && f.pulse && f.pulses == previous + 1U);
                scan_on_pulse_complete(&s);
                CHECK(!f.pulse);
            } else {
                CHECK(f.last_row == 0U && !f.pulse && f.pulses == previous);
                scan_on_pulse_complete(&s); /* Blank timer update must not count as a line. */
            }
        }
    }
    CHECK(s.frame_count == 10U && s.line_count == 240U && s.slot == 0U);
    CHECK(f.flyback_writes == 10U);
    CHECK((uint32_t)(t - (base + 20000U)) == 1000000U);
    stop_motor(&s, t); CHECK(s.state == SCAN_IDLE && !f.motor && !f.mems && !f.pulse);
}

static void test_min_delay_and_frozen_next_pulse(void)
{
    scan_controller_t s; fake_t f;
    uint32_t t = ready(&s, &f, 0U);
    CHECK(s.pulse_prepared && f.armed && f.pulse_delay == 500U);
    CHECK(scan_set_delay(&s, 1U) == SCAN_OK);
    CHECK(s.config.delay_us == 500U && scan_requested_delay(&s) == 1U);
    scan_on_sos(&s, t);
    CHECK(f.pulse && f.pulse_delay == 500U && s.config.delay_us == 500U);
    scan_on_pulse_complete(&s);
    CHECK(s.config.delay_us == 1U && !s.have_pending_delay && s.pulse_prepared);
    scan_on_sos(&s, t + 4000U);
    CHECK(s.state == SCAN_RUNNING && f.pulse && f.pulse_delay == 1U && f.pulse_width == 10U);
    scan_on_pulse_complete(&s);
    CHECK(s.line_count == 2U);
    CHECK(scan_set_delay(&s, 0U) == SCAN_BAD_CONFIG && scan_requested_delay(&s) == 1U);

    t = ready(&s, &f, 0U);
    s.pulse_prepared = false; f.armed = false;
    scan_on_sos(&s, t);
    fault_off(&s, &f, SCAN_TRIGGER_DEADLINE);
}

static void test_faults(void)
{
    scan_controller_t s; fake_t f; uint32_t t;
    init(&s, &f); f.motor_ok = false;
    CHECK(start_motor(&s, 0U, false) == SCAN_START_FAILURE);
    fault_off(&s, &f, SCAN_START_FAILURE);
    init(&s, &f); CHECK(start_motor(&s, 0U, true) == SCAN_OK);
    f.dac_ok = false; scan_poll(&s, 1000U, true);
    fault_off(&s, &f, SCAN_DAC_FAILURE); CHECK(f.mems_enables == 0U);
    t = ready(&s, &f, 0U); scan_on_sos(&s, t);
    scan_on_at_speed(&s, t + 100U, false); fault_off(&s, &f, SCAN_SPEED_LOST);
    scan_on_pulse_complete(&s); CHECK(s.line_count == 0U);
    CHECK(start_motor(&s, t, true) == SCAN_BAD_STATE);
    stop_motor(&s, t); CHECK(s.state == SCAN_FAULT);
    scan_clear_fault(&s); CHECK(s.state == SCAN_IDLE);
    CHECK(start_motor(&s, t, true) == SCAN_OK);

    t = ready(&s, &f, 0U); scan_poll(&s, t + 12000U, true);
    fault_off(&s, &f, SCAN_SOS_TIMEOUT);
    t = ready(&s, &f, 0U); scan_on_sos(&s, t - 1000U);
    fault_off(&s, &f, SCAN_SOS_PERIOD);
    t = ready(&s, &f, 0U); f.dac_ok = false; scan_on_sos(&s, t);
    fault_off(&s, &f, SCAN_DAC_FAILURE); CHECK(f.pulses == 0U);
    t = ready(&s, &f, 0U); f.gate_ok = false;
    CHECK(!scan_prepare_next_sos(&s, t - 1000U));
    fault_off(&s, &f, SCAN_TRIGGER_DEADLINE); CHECK(f.pulses == 0U);
    t = ready(&s, &f, 0U); scan_on_sos(&s, t); scan_on_sos(&s, t + 4000U);
    fault_off(&s, &f, SCAN_LINE_OVERLAP); /* Missing timer completion. */
    t = ready(&s, &f, 0U); scan_fail(&s, SCAN_CAPTURE_OVERRUN, t);
    fault_off(&s, &f, SCAN_CAPTURE_OVERRUN);

    init(&s, &f); CHECK(start_motor(&s, 0U, false) == SCAN_OK);
    scan_on_sos(&s, 500U); CHECK(!f.mems && f.pulses == 0U);
    scan_poll(&s, 30000U, false); fault_off(&s, &f, SCAN_SPEED_TIMEOUT);
    init(&s, &f); CHECK(start_motor(&s, 0U, true) == SCAN_OK);
    scan_poll(&s, 1000U, true); CHECK(s.state == SCAN_WAIT_SYNC);
    scan_poll(&s, 13010U, true); fault_off(&s, &f, SCAN_SOS_TIMEOUT);
}

static void test_speed_debounce(void)
{
    scan_controller_t s; fake_t f;
    init(&s, &f); CHECK(start_motor(&s, 0U, false) == SCAN_OK);
    scan_on_at_speed(&s, 100U, true);
    scan_on_at_speed(&s, 900U, false);
    scan_on_at_speed(&s, 1000U, true);
    scan_poll(&s, 1999U, true); CHECK(s.state == SCAN_WAIT_SPEED);
    scan_poll(&s, 2000U, true); CHECK(s.state == SCAN_WAIT_SYNC);
    scan_on_at_speed(&s, 2001U, false); fault_off(&s, &f, SCAN_SPEED_LOST);
}

/* Keep valid SOS/pulse completions flowing throughout a production loss grace. */
static uint32_t grace_sos_train(scan_controller_t *s, fake_t *f, uint32_t base)
{
    uint32_t t = ready(s, f, base), offset;
    s->config.at_speed_loss_hold_us = board_scan_config.at_speed_loss_hold_us;
    scan_on_sos(s, t);
    scan_on_pulse_complete(s);
    scan_on_at_speed(s, t + 1000U, false);
    CHECK(s->state == SCAN_RUNNING && s->speed_loss_pending && !s->at_speed);
    for (offset = 4000U; offset < 1000U + s->config.at_speed_loss_hold_us; offset += 4000U) {
        scan_on_sos(s, t + offset);
        CHECK(s->state == SCAN_RUNNING && f->pulse && s->speed_loss_pending);
        scan_on_pulse_complete(s);
    }
    return t + 1000U;
}

static void test_speed_glitch_tolerance(uint32_t base)
{
    scan_controller_t s; fake_t f;
    uint32_t loss, hold = board_scan_config.at_speed_loss_hold_us, t, i;
    CHECK(hold == 20000U);
    loss = grace_sos_train(&s, &f, base);
    scan_on_at_speed(&s, loss + hold - 1U, true);
    CHECK(!s.speed_loss_pending && s.at_speed && s.state == SCAN_RUNNING);
    scan_on_sos(&s, s.last_sos_us + 4000U);
    scan_on_pulse_complete(&s);
    CHECK(f.motor && f.mems && f.mems_enables == 1U && f.pulses == 7U && s.line_count == 7U);

    /* Multiple short High intervals never accumulate toward 20 ms. */
    t = ready(&s, &f, base);
    s.config.at_speed_loss_hold_us = hold;
    for (i = 0U; i < 10U; ++i) {
        uint32_t now = t + i * 4000U;
        scan_on_sos(&s, now);
        scan_on_pulse_complete(&s);
        scan_on_at_speed(&s, now + 1000U, false);
        scan_poll(&s, now + 2500U, false);
        CHECK(s.speed_loss_pending && s.speed_loss_started_us == now + 1000U);
        scan_on_at_speed(&s, now + 3000U, true);
        CHECK(!s.speed_loss_pending && s.state == SCAN_RUNNING && s.error == SCAN_OK);
    }
    CHECK(f.pulses == 10U && s.line_count == 10U && f.mems_enables == 1U);

    /* Repeated false samples do not restart the timer; exact boundary faults. */
    loss = grace_sos_train(&s, &f, base);
    scan_poll(&s, loss + hold - 1U, false);
    CHECK(s.state == SCAN_RUNNING && s.speed_loss_started_us == loss);
    scan_poll(&s, loss + hold, false);
    CHECK(s.shutdown_started_us == loss + hold);
    fault_off(&s, &f, SCAN_SPEED_LOST);

    /* A recovery arriving at the deadline cannot conceal an expired interval. */
    loss = grace_sos_train(&s, &f, base);
    scan_on_at_speed(&s, loss + hold, true);
    CHECK(s.at_speed);
    fault_off(&s, &f, SCAN_SPEED_LOST);

    /* STOP/restart cancels old loss timing rather than inheriting it. */
    loss = grace_sos_train(&s, &f, base);
    stop_motor(&s, loss + hold - 1U);
    CHECK(s.state == SCAN_IDLE && !s.speed_loss_pending);
    CHECK(start_motor(&s, loss + hold + 10U, false) == SCAN_OK);
    CHECK(s.state == SCAN_WAIT_SPEED && !s.speed_loss_pending);

    /* Startup still needs stable Low; runtime grace also applies in WAIT_SYNC. */
    init(&s, &f); s.config.at_speed_loss_hold_us = hold;
    CHECK(start_motor(&s, base, true) == SCAN_OK);
    scan_poll(&s, base + 1000U, true);
    CHECK(s.state == SCAN_WAIT_SYNC);
    scan_on_at_speed(&s, base + 1100U, false);
    for (i = 1U; i <= 4U; ++i) {
        scan_on_sos(&s, base + i * 4000U);
        scan_on_pulse_complete(&s);
    }
    CHECK(s.state == SCAN_RUNNING && s.speed_loss_pending && f.pulses == 0U);
    scan_on_at_speed(&s, base + 17000U, true);
    scan_on_sos(&s, base + 20000U);
    CHECK(f.pulse && !s.speed_loss_pending);

    /* No SOS for 12 ms still faults even while the At Speed grace is pending. */
    t = ready(&s, &f, base); s.config.at_speed_loss_hold_us = hold;
    scan_on_sos(&s, t); scan_on_pulse_complete(&s);
    scan_on_at_speed(&s, t + 1000U, false);
    scan_poll(&s, t + 12000U, false);
    fault_off(&s, &f, SCAN_SOS_TIMEOUT);
}

static void test_enable_sequence(void)
{
    scan_controller_t s; fake_t f;
    uint32_t t = ready(&s, &f, 0U);
    CHECK(f.mems && f.sos && f.last_row == 0U && f.mems_enables == 1U);
    scan_on_sos(&s, t); CHECK(f.pulse);
    scan_stop(&s, t + 10U);
    CHECK(f.mems && !f.sos && !f.motor && !f.pulse && s.mems_phase == MEMS_PHASE_MOVE_CENTER);
    stop_motor(&s, t + 11U);
    CHECK(s.state == SCAN_IDLE && !f.mems && !f.sos && memcmp(&f.current, &board_bias, sizeof(board_bias)) == 0);
    t = ready(&s, &f, 0U); f.dac_ok = false;
    scan_on_sos(&s, t); CHECK(s.error == SCAN_DAC_FAILURE && !f.mems && !f.sos && !f.motor);
}

static void test_power_sequence(uint32_t base)
{
    scan_controller_t s; fake_t f;
    uint32_t i, now, stopped;
    init(&s, &f); s.config = board_scan_config;
    CHECK(scan_start(&s, base, true) == SCAN_OK);
    CHECK(s.state == SCAN_WAIT_POWER && f.power && !f.motor && !f.mems);
    scan_poll(&s, base + 499999U, true); CHECK(s.state == SCAN_WAIT_POWER);
    scan_poll(&s, base + 500000U, true); CHECK(s.state == SCAN_WAIT_SPEED && f.motor && !f.mems);
    scan_poll(&s, base + 599999U, true); CHECK(!f.mems);
    scan_poll(&s, base + 600000U, true);
    CHECK(f.mems && !f.sos && s.state == SCAN_WAIT_MEMS && s.mems_phase == MEMS_PHASE_BIAS_HOLD);
    CHECK(memcmp(&f.current, &board_bias, sizeof(board_bias)) == 0 && f.writes == 0U);
    scan_poll(&s, base + 619999U, true); CHECK(f.move_calls == 0U);
    scan_poll(&s, base + 620000U, true); CHECK(s.mems_phase == MEMS_PHASE_MOVE_START);
    for (i = 1U; i <= 200U; ++i) {
        now = base + 620000U + i * 1000U;
        scan_poll(&s, now, true);
        CHECK(f.mems && !f.sos && !f.pulse && s.mems_step == i);
    }
    CHECK(s.mems_phase == MEMS_PHASE_START_HOLD && memcmp(&f.current, &board_y_rows[0], sizeof(f.current)) == 0);
    scan_poll(&s, base + 839999U, true); CHECK(!f.sos);
    scan_poll(&s, base + 840000U, true); CHECK(s.state == SCAN_WAIT_SYNC && f.sos);
    for (i = 1U; i <= 4U; ++i) { scan_on_sos(&s, base + 840000U + i * 4000U); scan_on_pulse_complete(&s); }
    scan_on_sos(&s, base + 860000U); scan_on_pulse_complete(&s);
    stopped = base + 860600U;
    scan_stop(&s, stopped);
    CHECK(s.state == SCAN_STOPPING && f.power && !f.motor && f.mems && !f.sos && !f.pulse);
    CHECK(scan_start(&s, stopped + 1U, true) == SCAN_BAD_STATE);
    CHECK(scan_clear_fault(&s) == SCAN_BAD_STATE && scan_set_delay(&s, 1U) == SCAN_BAD_STATE);
    for (i = 1U; i <= 200U; ++i) {
        now = stopped + i * 1000U;
        if (i == 50U) { uint32_t calls = f.move_calls; scan_stop(&s, now); CHECK(f.move_calls == calls); }
        scan_poll(&s, now, false);
        CHECK(f.mems && !f.sos && !f.motor && s.mems_step == i);
        CHECK(f.power);
    }
    CHECK(s.power_shutdown_pending && s.shutdown_pending && s.mems_phase == MEMS_PHASE_CENTER_HOLD);
    CHECK(memcmp(&f.current, &board_bias, sizeof(board_bias)) == 0);
    scan_poll(&s, stopped + 219999U, false); CHECK(f.mems && s.shutdown_pending);
    scan_poll(&s, stopped + 220000U, false);
    CHECK(!f.mems && f.power && s.state == SCAN_STOPPING);
    scan_poll(&s, stopped + 220001U, false); CHECK(!f.power && s.shutdown_pending);
    scan_poll(&s, stopped + 320001U, false);
    CHECK(s.state == SCAN_IDLE && !s.shutdown_pending && !f.mems && !f.power);
    CHECK(scan_start(&s, stopped + 321000U, false) == SCAN_OK);
}

static void test_motion_failures_and_missed_ticks(void)
{
    scan_controller_t s; fake_t f;
    init(&s, &f); s.config = board_scan_config;
    CHECK(scan_start(&s, 0U, true) == SCAN_OK);
    scan_poll(&s, 500000U, true); scan_poll(&s, 600000U, true); scan_poll(&s, 620000U, true);
    scan_poll(&s, 700000U, true); /* 80 missed ticks produce one bounded step. */
    CHECK(s.mems_step == 1U && s.state == SCAN_WAIT_MEMS && !f.sos);
    scan_stop(&s, 700001U); CHECK(s.mems_phase == MEMS_PHASE_MOVE_CENTER);
    scan_poll(&s, 701001U, false); CHECK(s.mems_step == 1U);
    f.dac_ok = false; scan_poll(&s, 702001U, false);
    CHECK(s.state == SCAN_FAULT && s.error == SCAN_DAC_FAILURE && !f.mems && !f.sos);
    scan_poll(&s, 800001U, false); scan_poll(&s, 900001U, false);
    CHECK(!s.shutdown_pending && scan_clear_fault(&s) == SCAN_OK);
}

static void test_smooth_interpolation(void)
{
    uint16_t row, i;
    y_dac_row_t next, previous;
    for (row = 0U; row < 24U; ++row) {
        previous = board_y_rows[row];
        for (i = 0U; i <= 200U; ++i) {
            CHECK(board_mems_interpolate(&next, &board_y_rows[row], &board_bias, i, 200U));
            CHECK(abs((int)next.a - previous.a) <= 119 && abs((int)next.b - previous.b) <= 119 &&
                  abs((int)next.c - previous.c) <= 119 && abs((int)next.d - previous.d) <= 119);
            previous = next;
        }
        CHECK(memcmp(&next, &board_bias, sizeof(next)) == 0);
    }
    CHECK(board_mems_interpolate(&next, &board_y_rows[23], &board_y_rows[0], 10U, 10U));
    CHECK(memcmp(&next, &board_y_rows[0], sizeof(next)) == 0);
    CHECK(!board_mems_interpolate(&next, &board_bias, &board_bias, 2U, 1U));
}

static void test_power_cancel_and_fault(void)
{
    scan_controller_t s; fake_t f;
    init(&s, &f); s.config = board_scan_config;
    CHECK(scan_start(&s, 0U, false) == SCAN_OK);
    scan_stop(&s, 10000U); /* Cancel before power-on waiting finishes. */
    scan_on_sos(&s, 15000U); scan_on_at_speed(&s, 16000U, true);
    CHECK(!f.motor && !f.mems && !f.pulse && f.power);
    scan_poll(&s, 110000U, true); CHECK(!f.power);
    scan_poll(&s, 210000U, true); CHECK(s.state == SCAN_IDLE && !f.motor);

    CHECK(scan_start(&s, 220000U, false) == SCAN_OK);
    scan_poll(&s, 720000U, false); CHECK(s.state == SCAN_WAIT_SPEED);
    /* The 15-second speed timeout starts at ENABLE, not at supply-on. */
    scan_poll(&s, 15719999U, false); CHECK(s.state == SCAN_WAIT_SPEED);
    scan_poll(&s, 15720000U, false);
    CHECK(s.state == SCAN_FAULT && s.error == SCAN_SPEED_TIMEOUT);
    CHECK(f.power && s.shutdown_pending && !f.motor && !f.mems && !f.pulse);
    CHECK(scan_clear_fault(&s) == SCAN_BAD_STATE);
    scan_poll(&s, 15820000U, false); CHECK(!f.power && s.shutdown_pending);
    CHECK(scan_clear_fault(&s) == SCAN_BAD_STATE);
    scan_poll(&s, 15920000U, false);
    CHECK(s.state == SCAN_FAULT && !s.shutdown_pending);
    CHECK(scan_clear_fault(&s) == SCAN_OK && s.state == SCAN_IDLE);

    f.motor_ok = false;
    CHECK(scan_start(&s, 16000000U, false) == SCAN_OK); /* Accepted, later hardware failure. */
    scan_poll(&s, 16500000U, false);
    CHECK(s.state == SCAN_FAULT && s.error == SCAN_START_FAILURE && s.shutdown_pending);
    scan_poll(&s, 16600000U, false); CHECK(!f.power);
    scan_poll(&s, 16700000U, false); CHECK(scan_clear_fault(&s) == SCAN_OK);

    CHECK(scan_start(&s, 17000000U, false) == SCAN_OK);
    scan_stop(&s, 17000010U);
    scan_fail(&s, SCAN_CAPTURE_OVERRUN, 17000020U);
    scan_poll(&s, 17100010U, false); CHECK(!f.power); /* Fault did not extend STOP. */
    scan_poll(&s, 17200010U, false);
    CHECK(s.state == SCAN_FAULT && !s.shutdown_pending);
}

static void test_first_fault_is_preserved(void)
{
    scan_controller_t s; fake_t f;
    uint32_t t = ready(&s, &f, 0U);
    scan_on_sos(&s, t); CHECK(f.pulse);
    scan_on_at_speed(&s, t + 10U, false);
    CHECK(s.error == SCAN_SPEED_LOST && s.state == SCAN_FAULT && f.power);
    CHECK(!f.motor && f.mems && !f.pulse && !f.sos);
    scan_fail(&s, SCAN_CAPTURE_OVERRUN, t + 11U);
    CHECK(s.error == SCAN_SPEED_LOST && s.shutdown_started_us == t + 10U);
    { uint32_t i; for (i = 11U; i <= 16U; ++i) scan_poll(&s, t + i, false); }
    CHECK(!s.shutdown_pending && !f.power);
    scan_fail(&s, SCAN_CAPTURE_OVERRUN, t + 17U);
    CHECK(s.error == SCAN_SPEED_LOST && !s.shutdown_pending && !f.power);
    CHECK(scan_clear_fault(&s) == SCAN_OK);
    CHECK(start_motor(&s, t + 20U, false) == SCAN_OK);
    scan_fail(&s, SCAN_CAPTURE_OVERRUN, t + 21U);
    CHECK(s.error == SCAN_CAPTURE_OVERRUN && s.state == SCAN_FAULT);
    scan_fail(&s, SCAN_SPEED_LOST, t + 22U);
    CHECK(s.error == SCAN_CAPTURE_OVERRUN && s.shutdown_started_us == t + 21U);
}

static void test_slow_slots(uint32_t base)
{
    scan_controller_t s; fake_t f;
    uint32_t i, t = ready(&s, &f, base), expected_lines = 0U;
    scan_config_t invalid = config();
    invalid.sos_per_slot = 0U;
    CHECK(scan_validate_config(&invalid) == SCAN_BAD_CONFIG);
    s.config.sos_per_slot = 25U;
    for (i = 0U; i < 1250U; ++i) {
        uint32_t slot = (i / 25U) % 25U;
        if (i % 25U == 0U && slot < 24U) ++expected_lines;
        scan_on_sos(&s, t);
        CHECK(s.state == SCAN_RUNNING && s.error == SCAN_OK);
        scan_on_pulse_complete(&s);
        CHECK(s.line_count == expected_lines && f.pulses == expected_lines);
        CHECK(s.sos_subslot == (i + 1U) % 25U);
        t += 4000U;
    }
    CHECK(s.slot == 0U && s.frame_count == 2U && s.line_count == 48U);
    CHECK(f.flyback_writes == 2U && f.writes == 51U && s.sos_count == 1254U);
    /* Every raw SOS remains supervised, even in a decimated blank interval. */
    scan_on_sos(&s, t); scan_on_pulse_complete(&s);
    CHECK(s.sos_subslot == 1U);
    scan_on_sos(&s, t + 2000U);
    CHECK(s.error == SCAN_SOS_PERIOD && s.state == SCAN_FAULT);
}

int main(void)
{
    test_y_positions(); test_y_amplitude(); test_y_amplitude_commands();
    test_config(); test_delay_commands(); test_live_delay();
    test_frames(0U, 500U); test_frames(UINT32_MAX - 25000U, 500U);
    test_frames(0U, 1U); test_frames(UINT32_MAX - 25000U, 1U);
    test_min_delay_and_frozen_next_pulse();
    test_faults(); test_speed_debounce(); test_enable_sequence();
    test_speed_glitch_tolerance(0U);
    test_speed_glitch_tolerance(UINT32_MAX - 25000U);
    test_power_sequence(0U); test_power_sequence(UINT32_MAX - 250000U);
    test_power_cancel_and_fault();
    test_first_fault_is_preserved(); test_motion_failures_and_missed_ticks(); test_smooth_interpolation();
    test_slow_slots(0U); test_slow_slots(UINT32_MAX - 25000U);
    puts("PASS: uniform Y positions, prearmed 1 us/live delay, 24+1 frames, rollover, fault shutdown, ordered enables");
    return 0;
}
