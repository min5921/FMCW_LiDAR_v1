#include "board_profile.h"

_Static_assert(BOARD_MEMS_SLOW_TEST == 0 || BOARD_MEMS_SLOW_TEST == 1,
    "Select the slow comparison (1) or 10 fps profile (0)");
_Static_assert(BOARD_MEMS_Y_USE_AB == 0 || BOARD_MEMS_Y_USE_AB == 1,
    "Select A/B (1) or C/D (0) for the mounted MEMS system Y axis");
_Static_assert((BOARD_MEMS_LINE_RAMP_ENABLED == 0 || BOARD_MEMS_LINE_RAMP_ENABLED == 1) &&
    (BOARD_MEMS_FLYBACK_RAMP_ENABLED == 0 || BOARD_MEMS_FLYBACK_RAMP_ENABLED == 1),
    "Select step (0) or ramp (1) independently for lines and flyback");

const scan_config_t board_scan_config = {
    .profile_ready = true, /* Experiment profile: approved existing Y range. Boot remains IDLE. */
    .pwm_hz = BOARD_GECKO_REF_HZ,
    .pwm_duty_permille = 500U,
    .power_on_wait_us = BOARD_GECKO_POWER_ON_WAIT_US,
    .disable_hold_us = BOARD_GECKO_DISABLE_HOLD_US,
    .power_off_wait_us = BOARD_GECKO_POWER_OFF_WAIT_US,
    .mems_bias_hold_us = BOARD_MEMS_BIAS_HOLD_US,
    .mems_step_us = BOARD_MEMS_MOVE_STEP_US,
    .mems_move_steps = BOARD_MEMS_MOVE_STEPS,
    .mems_settle_us = BOARD_MEMS_SETTLE_US,
    .at_speed_hold_us = 100000U,
    .at_speed_loss_hold_us = BOARD_GECKO_SPEED_LOSS_HOLD_US,
    .speed_timeout_us = 15000000U,
    .sos_timeout_us = 12000U,
    .sos_period_min_us = 3800U, /* Initial +/-5% qualification window around 4 ms. */
    .sos_period_max_us = 4200U,
    .qualify_sos_periods = 3U,
    .y_lines = BOARD_Y_POINT_COUNT,
    .frame_slots = 25U, /* 24 measured positions + one flyback, in either profile. */
    .sos_per_slot = BOARD_SOS_PER_SLOT,
    .delay_us = 500U,         /* Initial experiment value; tune with DELAY commands. */
    .trigger_width_us = 10U,  /* Initial pulse; confirm digitizer trigger input requirement. */
    .dac_write_budget_us = 50U, /* Provisional bound: measure on this board. */
    .irq_guard_us = 50U       /* Provisional control/gating bound: measure. */
};

/* Inherit src/drivers/mcu/mcu_protocol.cpp::mirrorCode:
   amplifier bias 90 V, +/-60 V per channel, full scale 200 V.
   Scan the selected physical pair with opposite commands; keep the other pair
   centered. The comparison range is +0.5 -> -0.5 including endpoints. */
y_dac_row_t board_y_rows[BOARD_Y_POINT_COUNT];
const size_t board_y_row_count = sizeof(board_y_rows) / sizeof(board_y_rows[0]);
const y_dac_row_t board_bias = { 29491U, 29491U, 29491U, 29491U };
#if BOARD_MEMS_Y_USE_AB
const y_dac_row_t board_dac_min = { 19661U, 19661U, 29491U, 29491U };
const y_dac_row_t board_dac_max = { 39321U, 39321U, 29491U, 29491U };
#else
const y_dac_row_t board_dac_min = { 29491U, 29491U, 19661U, 19661U };
const y_dac_row_t board_dac_max = { 29491U, 29491U, 39321U, 39321U };
#endif
static bool initialized;

static uint16_t y_code(int32_t command_numerator)
{
    const int32_t intervals = (int32_t)BOARD_Y_POINT_COUNT - 1;
    const uint64_t denominator = 200000ULL * (uint32_t)intervals;
    int32_t voltage_numerator = 90000 * intervals + 60 * command_numerator;
    return (uint16_t)(((uint64_t)voltage_numerator * 65535U + denominator / 2U) / denominator);
}

void board_profile_init(void)
{
    uint32_t i;
    const int32_t intervals = (int32_t)BOARD_Y_POINT_COUNT - 1;
    for (i = 0U; i < BOARD_Y_POINT_COUNT; ++i) {
        int32_t command = BOARD_Y_START_PERMILLE * intervals +
            (BOARD_Y_END_PERMILLE - BOARD_Y_START_PERMILLE) * (int32_t)i;
        board_y_rows[i] = board_bias;
#if BOARD_MEMS_Y_USE_AB
        board_y_rows[i].a = y_code(command);
        board_y_rows[i].b = y_code(-command);
#else
        board_y_rows[i].c = y_code(command);
        board_y_rows[i].d = y_code(-command);
#endif
    }
    initialized = true;
}

static bool in_range(const y_dac_row_t *r)
{
    return r->a >= board_dac_min.a && r->a <= board_dac_max.a &&
           r->b >= board_dac_min.b && r->b <= board_dac_max.b &&
           r->c >= board_dac_min.c && r->c <= board_dac_max.c &&
           r->d >= board_dac_min.d && r->d <= board_dac_max.d;
}

static uint16_t blend(uint16_t start, uint16_t end, uint32_t weight)
{
    return (uint16_t)((int64_t)start + ((int64_t)end - start) * weight / 65536);
}

bool board_mems_interpolate(y_dac_row_t *out, const y_dac_row_t *start,
    const y_dac_row_t *end, uint16_t step, uint16_t steps)
{
    uint64_t t;
    uint32_t weight;
    if (out == NULL || start == NULL || end == NULL || steps < 2U || step > steps ||
        !in_range(start) || !in_range(end)) return false;
    /* Smoothstep has zero endpoint slopes. All channels stay between the two
       validated tuples; the selected axis and bias limits do not change. */
    t = (uint64_t)step * 65536U / steps;
    weight = (uint32_t)((t * t * (3U * 65536U - 2U * t)) >> 32U);
    out->a = blend(start->a, end->a, weight);
    out->b = blend(start->b, end->b, weight);
    out->c = blend(start->c, end->c, weight);
    out->d = blend(start->d, end->d, weight);
    return in_range(out);
}

bool board_profile_valid(const scan_config_t *config)
{
    size_t i;
    if (!initialized || scan_validate_config(config) != SCAN_OK ||
        config->pwm_hz < 400U || config->pwm_hz > 1600U ||
        config->pwm_duty_permille != 500U ||
        config->y_lines != board_y_row_count || config->sos_per_slot != BOARD_SOS_PER_SLOT ||
        !in_range(&board_bias))
        return false;
    for (i = 0U; i < board_y_row_count; ++i)
        if (!in_range(&board_y_rows[i])) return false;
    return true;
}
