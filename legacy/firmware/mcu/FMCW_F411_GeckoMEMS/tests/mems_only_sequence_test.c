/* Actual DAC initialization, GPIO gates and timer IRQs for MEMS-only operation. */
#include "mems_sequence_test.c"
volatile uint32_t mems_only_outputs_guard;

static __attribute__((noinline, noclone)) void raise_supervisor_flag(void)
{ TIM4->SR = TIM_SR_UIF; }

static void supervisor(uint32_t now)
{
    TIM5->CNT = now;
    raise_supervisor_flag();
    board_supervisor_irq();
}

static bool polygon_and_acquisition_off(void)
{
    return !test_scan.power_on && !sos_receiving && !sos_blanked &&
        (GPIOA->ODR & GECKO_POWER_PIN) != 0U &&
        (GPIOB->ODR & GECKO_RUN_PIN) != 0U &&
        (GPIOA->ODR & (REF_PIN | BTRIG_PIN)) == 0U &&
        (TIM1->CR1 & TIM_CR1_CEN) == 0U &&
        (TIM2->CR1 & TIM_CR1_CEN) == 0U &&
        (TIM2->CCER & TIM_CCER_CC1E) == 0U &&
        (TIM2->SMCR & TIM_SMCR_SMS) == 0U &&
        (GPIOA->MODER & GPIO_MODER_MODE1) == GPIO_MODER_MODE1_0;
}

void mems_only_sequence_test(void)
{
    uint32_t i, slot, t, period;
    y_dac_row_t stopped_at;
    setup();
    mems_only_outputs_guard = 1U;
    /* Keep the production motor/power/DAC callbacks; unlike the legacy fixture
       this catches any accidental polygon enable inside MEMS initialization. */
    test_scan.port = board_scan_port();
    GPIOB->IDR = AT_SPEED_PIN; /* Not at speed throughout the test. */
    CHECK(scan_start_mems(&test_scan, 0U) == SCAN_OK);
    CHECK(test_scan.mems_only && test_scan.state == SCAN_WAIT_MEMS &&
        test_scan.mems_enabled && polygon_and_acquisition_off());
    CHECK(last_tuple_valid && memcmp(&last_tuple, &board_bias, sizeof(last_tuple)) == 0);
    CHECK(filter_clocks_continuous());
    poll(20000U, false);
    for (i = 1U; i <= 200U; ++i) poll(20000U + i * 1000U, false);
    poll(240000U, false);
    CHECK(test_scan.state == SCAN_RUNNING && polygon_and_acquisition_off());
    period = scan_internal_period_us(&test_scan);
    CHECK(period == 4000U * BOARD_SOS_PER_SLOT);
    mems_sequence_stage = 1U;
    for (slot = 0U; slot < 25U; ++slot) {
        mems_frame_slot = slot;
        supervisor(test_scan.mems_slot_tick_us + period);
        CHECK(test_scan.mems_slot_count == slot + 1U && polygon_and_acquisition_off());
        if (line_moving) {
            t = line_started_us;
            for (i = 1U; i <= 10U; ++i) line_tick(t + i * BOARD_MEMS_RAMP_TICK_US);
        }
        CHECK(!line_moving && memcmp(&last_tuple, &board_y_rows[slot < 24U ? slot : 0U], sizeof(last_tuple)) == 0);
        CHECK(filter_clocks_continuous());
    }
    mems_sequence_stage = 0U;
    CHECK(test_scan.mems_frame_count == 1U && test_scan.slot == 0U);
    CHECK(test_scan.sos_count == 0U && test_scan.line_count == 0U && test_scan.frame_count == 0U);
    /* A physical capture/update or AtSpeed activity cannot become a trigger. */
    t = test_scan.mems_slot_tick_us;
    scan_on_sos(&test_scan, t + 1U);
    scan_on_at_speed(&test_scan, t + 1U, true);
    scan_on_at_speed(&test_scan, t + 25000U, false);
    raise_sos_flags(); board_sos_irq();
    CHECK(test_scan.state == SCAN_RUNNING && test_scan.sos_count == 0U && polygon_and_acquisition_off());
    /* Enter the next flyback, then cancel halfway and park from the last DAC
       value actually written, while all polygon outputs remain off. */
    for (slot = 0U; slot < 25U; ++slot) {
        supervisor(test_scan.mems_slot_tick_us + period);
        if (line_moving) {
            t = line_started_us;
            for (i = 1U; i <= (slot == 24U ? 4U : 10U); ++i)
                line_tick(t + i * BOARD_MEMS_RAMP_TICK_US);
        }
    }
    CHECK(line_moving && line_step == 4U);
    stopped_at = last_tuple;
    t = board_now_us();
    scan_stop(&test_scan, t);
    CHECK(!line_moving && test_scan.state == SCAN_STOPPING && test_scan.mems_enabled);
    CHECK(memcmp(&motion_start, &stopped_at, sizeof(stopped_at)) == 0);
    for (i = 1U; i <= 200U; ++i) poll(t + i * 1000U, false);
    poll(t + 220000U, false);
    CHECK(test_scan.state == SCAN_IDLE && !test_scan.mems_enabled &&
        !test_scan.shutdown_pending && polygon_and_acquisition_off() && filter_clocks_continuous());

    /* A runtime DMA fault disables EN immediately without an attempted park. */
    t += 221000U;
    TIM5->CNT = t;
    CHECK(scan_start_mems(&test_scan, t) == SCAN_OK);
    poll(t + 20000U, false);
    for (i = 1U; i <= 200U; ++i) poll(t + 20000U + i * 1000U, false);
    poll(t + 240000U, false);
    CHECK(test_scan.state == SCAN_RUNNING);
    mems_emergency_expected = 1U;
    mems_dma_fault = 1U;
    supervisor(test_scan.mems_slot_tick_us + period);
    if (line_moving) line_tick(line_started_us + BOARD_MEMS_RAMP_TICK_US);
    CHECK(test_scan.error == SCAN_DAC_FAILURE && !test_scan.mems_enabled &&
        !line_moving && polygon_and_acquisition_off() && filter_clocks_continuous());
    mems_sequence_result = 0U;
    __BKPT(0);
}
