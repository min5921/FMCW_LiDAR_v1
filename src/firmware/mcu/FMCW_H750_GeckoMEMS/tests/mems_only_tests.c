#include "scan_controller.h"
#include "board_profile.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "Failed: %s (%s:%d)\n", #x, __FILE__, __LINE__); exit(1); } } while (0)

typedef struct {
    bool motor_on, power_on, mems_on, sos_on;
    bool init_ok, bias_ok, move_ok, write_ok;
    uint32_t motor_starts, power_starts, sos_starts, pulse_prepares, pulses;
    uint32_t init_calls, bias_calls, writes, flybacks, move_calls;
    uint16_t rows[128];
    bool returns[128];
    y_dac_row_t current, move_start, move_end;
} fake_t;

static bool motor(void *p, bool on)
{
    fake_t *f = p;
    f->motor_on = on;
    if (on) ++f->motor_starts;
    return true;
}

static void mems(void *p, bool on) { ((fake_t *)p)->mems_on = on; }

static bool write_y(void *p, uint16_t row, bool flyback)
{
    fake_t *f = p;
    CHECK(f->mems_on && !f->motor_on && !f->power_on && !f->sos_on);
    CHECK(row < BOARD_Y_POINT_COUNT && f->writes < 128U);
    f->rows[f->writes] = row;
    f->returns[f->writes] = flyback;
    ++f->writes;
    if (flyback) { CHECK(row == 0U); ++f->flybacks; }
    if (f->write_ok) f->current = board_y_rows[row];
    return f->write_ok;
}

static bool prepare(void *p, uint32_t delay, uint32_t width, bool emit)
{
    fake_t *f = p;
    CHECK(delay > 0U && width > 0U);
    ++f->pulse_prepares;
    if (emit) ++f->pulses;
    return true;
}

static void cancel(void *p) { (void)p; }

static void power(void *p, bool on)
{
    fake_t *f = p;
    f->power_on = on;
    if (on) ++f->power_starts;
}

static void sos(void *p, bool on)
{
    fake_t *f = p;
    f->sos_on = on;
    if (on) ++f->sos_starts;
}

static bool bias(void *p)
{
    fake_t *f = p;
    ++f->bias_calls;
    if (f->bias_ok) f->current = board_bias;
    return f->bias_ok;
}

static bool move(void *p, uint16_t step, uint16_t steps, bool to_start)
{
    fake_t *f = p;
    CHECK(f->mems_on && !f->sos_on && step <= steps);
    ++f->move_calls;
    if (!f->move_ok) return false;
    if (step == 0U) {
        f->move_start = f->current;
        f->move_end = to_start ? board_y_rows[0] : board_bias;
    }
    return board_mems_interpolate(&f->current, &f->move_start, &f->move_end, step, steps);
}

static bool init_mems(void *p)
{
    fake_t *f = p;
    CHECK(!f->mems_on && !f->motor_on && !f->power_on && !f->sos_on);
    ++f->init_calls;
    return f->init_ok;
}

static void init(scan_controller_t *s, fake_t *f)
{
    scan_port_t port = { f, motor, mems, write_y, prepare, cancel, power,
        sos, bias, move, init_mems };
    memset(f, 0, sizeof(*f));
    f->init_ok = f->bias_ok = f->move_ok = f->write_ok = true;
    scan_init(s, &board_scan_config, &port);
}

static void assert_polygon_off(const scan_controller_t *s, const fake_t *f)
{
    CHECK(!s->power_on && !f->power_on && !f->motor_on && !f->sos_on);
    CHECK(f->power_starts == 0U && f->motor_starts == 0U && f->sos_starts == 0U);
    CHECK(f->pulse_prepares == 0U && f->pulses == 0U);
    CHECK(s->sos_count == 0U && s->line_count == 0U && s->frame_count == 0U);
    CHECK(!s->pending_pulse && !s->pulse_prepared);
}

static uint32_t start_ready(scan_controller_t *s, fake_t *f, uint32_t base)
{
    uint32_t i, now;
    init(s, f);
    CHECK(scan_start_mems(s, base) == SCAN_OK);
    CHECK(s->mems_only && s->state == SCAN_WAIT_MEMS && s->mems_enabled && f->mems_on);
    CHECK(s->mems_phase == MEMS_PHASE_BIAS_HOLD && f->init_calls == 1U && f->bias_calls > 0U);
    assert_polygon_off(s, f);
    scan_poll(s, base + BOARD_MEMS_BIAS_HOLD_US - 1U, false);
    CHECK(s->mems_phase == MEMS_PHASE_BIAS_HOLD);
    now = base + BOARD_MEMS_BIAS_HOLD_US;
    scan_poll(s, now, false);
    CHECK(s->mems_phase == MEMS_PHASE_MOVE_START);
    for (i = 1U; i <= BOARD_MEMS_MOVE_STEPS; ++i) {
        scan_poll(s, now + i * BOARD_MEMS_MOVE_STEP_US, (i & 1U) != 0U);
        assert_polygon_off(s, f);
    }
    now += BOARD_MEMS_MOVE_STEPS * BOARD_MEMS_MOVE_STEP_US;
    CHECK(s->mems_phase == MEMS_PHASE_START_HOLD && s->state == SCAN_WAIT_MEMS);
    CHECK(memcmp(&f->current, &board_y_rows[0], sizeof(f->current)) == 0);
    scan_poll(s, now + BOARD_MEMS_SETTLE_US - 1U, false);
    CHECK(s->state == SCAN_WAIT_MEMS);
    now += BOARD_MEMS_SETTLE_US;
    scan_poll(s, now, false);
    CHECK(s->state == SCAN_RUNNING && s->mems_phase == MEMS_PHASE_SCANNING);
    CHECK(s->mems_slot_tick_us == now && s->mems_slot_count == 0U && s->mems_frame_count == 0U);
    assert_polygon_off(s, f);
    return now;
}

static void park(scan_controller_t *s, fake_t *f, uint32_t now)
{
    uint32_t i;
    y_dac_row_t stopped = f->current;
    scan_stop(s, now);
    CHECK(s->state == SCAN_STOPPING && s->shutdown_pending && s->mems_enabled);
    CHECK(s->mems_phase == MEMS_PHASE_MOVE_CENTER && s->mems_only);
    CHECK(memcmp(&f->move_start, &stopped, sizeof(stopped)) == 0);
    for (i = 1U; i <= BOARD_MEMS_MOVE_STEPS; ++i) {
        scan_poll(s, now + i * BOARD_MEMS_MOVE_STEP_US, false);
        assert_polygon_off(s, f);
    }
    now += BOARD_MEMS_MOVE_STEPS * BOARD_MEMS_MOVE_STEP_US;
    CHECK(s->mems_phase == MEMS_PHASE_CENTER_HOLD && s->mems_enabled);
    scan_poll(s, now + BOARD_MEMS_SETTLE_US, false);
    CHECK(s->state == SCAN_IDLE && !s->shutdown_pending && !s->mems_enabled && !f->mems_on);
    CHECK(memcmp(&f->current, &board_bias, sizeof(f->current)) == 0 && s->mems_only);
    assert_polygon_off(s, f);
}

static void test_frames_and_inputs(uint32_t base)
{
    scan_controller_t s;
    fake_t f;
    uint32_t i, now = start_ready(&s, &f, base);
    uint32_t period = scan_internal_period_us(&s);
    CHECK(period == 4000U * BOARD_SOS_PER_SLOT);
    CHECK(scan_start_mems(&s, now) == SCAN_BAD_STATE);
    CHECK(scan_start(&s, now, true) == SCAN_BAD_STATE && s.mems_only);
    CHECK(f.init_calls == 1U);
    for (i = 0U; i < 50U; ++i) {
        uint16_t slot = (uint16_t)(i % 25U);
        scan_on_mems_tick(&s, now + period - 1U);
        CHECK(f.writes == i);
        now += period;
        scan_on_at_speed(&s, now - 1U, (i & 1U) != 0U);
        scan_on_sos(&s, now - 1U);
        scan_on_pulse_complete(&s);
        scan_poll(&s, now, false);
        CHECK(s.state == SCAN_RUNNING && s.error == SCAN_OK);
        CHECK(!scan_prepare_next_sos(&s, now));
        scan_on_mems_tick(&s, now);
        CHECK(f.writes == i + 1U && s.mems_slot_count == i + 1U);
        CHECK(f.rows[i] == (slot < 24U ? slot : 0U));
        CHECK(f.returns[i] == (slot == 24U));
        CHECK(s.mems_frame_count == (i + 1U) / 25U);
        assert_polygon_off(&s, &f);
    }
    CHECK(f.flybacks == 2U && s.slot == 0U && s.mems_frame_count == 2U);
    park(&s, &f, now + 1U);
    scan_on_mems_tick(&s, now + 1000000U);
    CHECK(f.writes == 50U);
    /* The diagnostic is per run: the existing START must restore the full
       Gecko power/At Speed startup, even when no physical input is present. */
    now += 2000000U;
    CHECK(scan_start(&s, now, false) == SCAN_OK);
    CHECK(!s.mems_only && s.state == SCAN_WAIT_POWER && s.power_on && f.power_on);
    CHECK(f.power_starts == 1U && f.motor_starts == 0U);
    scan_poll(&s, now + BOARD_GECKO_POWER_ON_WAIT_US, false);
    CHECK(s.state == SCAN_WAIT_SPEED && f.motor_on && f.motor_starts == 1U);
    scan_on_mems_tick(&s, now + BOARD_GECKO_POWER_ON_WAIT_US + 400000U);
    CHECK(f.writes == 50U);
}

static void test_late_tick_and_rollover(void)
{
    scan_controller_t s;
    fake_t f;
    uint32_t now = start_ready(&s, &f, UINT32_MAX - 250000U);
    uint32_t period = scan_internal_period_us(&s);
    now += 7U * period;
    scan_on_mems_tick(&s, now);
    CHECK(f.writes == 1U && s.mems_slot_count == 1U && s.mems_slot_tick_us == now);
    scan_on_mems_tick(&s, now);
    scan_on_mems_tick(&s, now + period - 1U);
    CHECK(f.writes == 1U);
    scan_on_mems_tick(&s, now + period);
    CHECK(f.writes == 2U && f.rows[1] == 1U);
}

static void test_failures(void)
{
    scan_controller_t s;
    fake_t f;
    uint32_t now;
    init(&s, &f);
    s.port.init_mems = NULL;
    CHECK(scan_start_mems(&s, 0U) == SCAN_BAD_CONFIG && s.state == SCAN_IDLE);
    CHECK(f.init_calls == 0U);
    init(&s, &f);
    f.init_ok = false;
    CHECK(scan_start_mems(&s, 0U) == SCAN_DAC_FAILURE);
    CHECK(s.state == SCAN_FAULT && s.error == SCAN_DAC_FAILURE && !s.mems_enabled);
    assert_polygon_off(&s, &f);
    CHECK(scan_clear_fault(&s) == SCAN_OK && s.state == SCAN_IDLE);
    init(&s, &f);
    f.bias_ok = false;
    CHECK(scan_start_mems(&s, 0U) == SCAN_DAC_FAILURE);
    CHECK(s.state == SCAN_FAULT && !s.mems_enabled && !f.mems_on);
    assert_polygon_off(&s, &f);
    init(&s, &f);
    CHECK(scan_start_mems(&s, 0U) == SCAN_OK);
    f.move_ok = false;
    scan_poll(&s, BOARD_MEMS_BIAS_HOLD_US, false);
    CHECK(s.state == SCAN_FAULT && s.error == SCAN_DAC_FAILURE && !s.mems_enabled);
    assert_polygon_off(&s, &f);
    now = start_ready(&s, &f, 0U);
    f.write_ok = false;
    scan_on_mems_tick(&s, now + scan_internal_period_us(&s));
    CHECK(s.state == SCAN_FAULT && s.error == SCAN_DAC_FAILURE && !s.mems_enabled);
    CHECK(s.mems_slot_count == 0U && s.mems_frame_count == 0U);
    assert_polygon_off(&s, &f);
    now = start_ready(&s, &f, 0U);
    f.move_ok = false;
    scan_stop(&s, now);
    CHECK(s.state == SCAN_FAULT && s.error == SCAN_DAC_FAILURE && !s.mems_enabled);
    assert_polygon_off(&s, &f);
}

int main(void)
{
    board_profile_init();
    test_frames_and_inputs(0U);
    test_frames_and_inputs(UINT32_MAX - 100000U);
    test_late_tick_and_rollover();
    test_failures();
    puts("PASS: MEMS-only startup/park, isolated Gecko/trigger inputs, internal 24+1 cadence, rollover and failures");
    return 0;
}
