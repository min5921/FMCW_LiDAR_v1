#ifndef BOARD_PROFILE_H
#define BOARD_PROFILE_H

#include "scan_controller.h"
#include <stddef.h>

/* GECKO-4-OTS manual: 24 reference clocks/revolution, four facets. */
#define BOARD_HSE_HZ 0U /* H750 uses the original HSI/PLL clock tree. */
#define BOARD_TIMER_HZ 240000000U
#define BOARD_GECKO_REF_HZ 1500U
#define BOARD_GECKO_FACETS 4U
#define BOARD_GECKO_CLOCKS_PER_REV 24U
#define BOARD_GECKO_AT_SPEED_ACTIVE_HIGH 0
#define BOARD_GECKO_POWER_ACTIVE_HIGH 0 /* Relay module IN Low = contacts closed. */
/* Initial bench values, not timings specified by the Gecko manual. */
#define BOARD_GECKO_POWER_ON_WAIT_US 500000U
#define BOARD_GECKO_DISABLE_HOLD_US 100000U
#define BOARD_GECKO_POWER_OFF_WAIT_US 100000U
#define BOARD_GECKO_SPEED_LOSS_HOLD_US 20000U /* Bench grace for At Speed High; 0 = immediate. */
#define BOARD_SOS_FALLING_EDGE 1 /* Confirm the actual SOS detector. */
#define BOARD_SOS_INPUT_FILTER 3U /* Eight 240 MHz samples, about 33 ns. */
#define BOARD_SOS_BLANK_US 1000U /* Re-arm on the next 1 ms supervisor tick. */
#define BOARD_SUPERVISOR_PERIOD_US 1000U
#define BOARD_MEMS_ENABLE_ACTIVE_HIGH 1
#define BOARD_MEMS_DRIVE_PWM_REQUIRED 1
/* Initial experiment settings, not manufacturer-specified settling times. */
#define BOARD_MEMS_BIAS_HOLD_US 20000U
#define BOARD_MEMS_MOVE_STEP_US 1000U
#define BOARD_MEMS_MOVE_STEPS 200U
#define BOARD_MEMS_SETTLE_US 20000U
/* Default: one SOS per 4 ms Y slot, 24 measured + one flyback = 10 fps.
   Set 1 and rebuild for the optional 100 ms/slot bench comparison. */
#ifndef BOARD_MEMS_SLOW_TEST
#define BOARD_MEMS_SLOW_TEST 0
#endif
#define BOARD_SOS_PER_SLOT (BOARD_MEMS_SLOW_TEST ? 25U : 1U)
/* Keep the CubeMX base period at 50 us; select the active period at ramp start. */
#define BOARD_MEMS_LINE_STEP_US 50U
#define BOARD_MEMS_RAMP_TICK_US (BOARD_MEMS_SLOW_TEST ? 8000U : BOARD_MEMS_LINE_STEP_US)
#define BOARD_MEMS_LINE_STEPS 10U
#ifndef BOARD_MEMS_LINE_RAMP_ENABLED
#define BOARD_MEMS_LINE_RAMP_ENABLED BOARD_MEMS_SLOW_TEST
#endif
#ifndef BOARD_MEMS_FLYBACK_RAMP_ENABLED
#define BOARD_MEMS_FLYBACK_RAMP_ENABLED 1 /* The full-range return retains its 0.5 ms ramp. */
#endif
#define BOARD_MEMS_RAMP_DURATION_US (BOARD_MEMS_RAMP_TICK_US * BOARD_MEMS_LINE_STEPS)
#define BOARD_MEMS_LINE_RAMP_US (BOARD_MEMS_LINE_RAMP_ENABLED ? BOARD_MEMS_RAMP_DURATION_US : 0U)
#define BOARD_MEMS_FLYBACK_RAMP_US (BOARD_MEMS_FLYBACK_RAMP_ENABLED ? BOARD_MEMS_RAMP_DURATION_US : 0U)
#define BOARD_MEMS_LINE_DEADLINE_US (BOARD_MEMS_SLOW_TEST ? 90000U : 750U)
#if BOARD_MEMS_SLOW_TEST
#define BOARD_BOOT_TAG "BOOT:FMCW_H750_GECKO_V5_SLOW100_PA9_FASTIRQ\r\n"
#else
#define BOARD_BOOT_TAG "BOOT:FMCW_H750_GECKO_V5_FAST_PA9_FASTIRQ\r\n"
#endif
/* Driver X (A/B) is system Y with the user's rotated MEMS mounting.
   Set 0 for driver Y (C/D) with the original mounting. */
#ifndef BOARD_MEMS_Y_USE_AB
#define BOARD_MEMS_Y_USE_AB 1
#endif
#define BOARD_Y_POINT_COUNT 24U
#define BOARD_Y_AMPLITUDE_DEFAULT_PERMILLE 500U
#define BOARD_Y_AMPLITUDE_MAX_PERMILLE 1000U
/* Compatibility names describe only the power-on default. Runtime rows use YAMP. */
#define BOARD_Y_START_PERMILLE 500
#define BOARD_Y_END_PERMILLE (-500)

typedef struct { uint16_t a, b, c, d; } y_dac_row_t;
extern const scan_config_t board_scan_config;
extern y_dac_row_t board_y_rows[BOARD_Y_POINT_COUNT];
extern const size_t board_y_row_count;
extern const y_dac_row_t board_bias;
extern const y_dac_row_t board_dac_min;
extern const y_dac_row_t board_dac_max;
void board_profile_init(void);
/* Stage a symmetric +amplitude -> -amplitude range without touching the DAC.
   Apply only at an idle/frame boundary, with row readers excluded by the caller. */
bool board_profile_request_amplitude(uint16_t amplitude_permille);
bool board_profile_apply_pending(void);
uint16_t board_profile_amplitude(void);
uint16_t board_profile_requested_amplitude(void);
bool board_profile_valid(const scan_config_t *config);
bool board_mems_interpolate(y_dac_row_t *out, const y_dac_row_t *start,
    const y_dac_row_t *end, uint16_t step, uint16_t steps);

#endif
