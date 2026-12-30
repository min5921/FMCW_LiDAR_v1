/* Cortex-M4 register-model entry for isolated QUIET/REPEAT Vref builds.
   check.py compiles a copy outside the immutable prepared source trees. */
#include "mems_sequence_test.c"

#ifndef VREF_TEST_REPEAT
#error Select the isolated QUIET (0) or REPEAT (1) test oracle
#endif

volatile uint32_t vref_wire_phase;

static __attribute__((noinline, noclone)) void raise_supervisor_flag(void)
{ TIM4->SR = TIM_SR_UIF; }

static void supervisor(uint32_t now)
{
    TIM5->CNT = now;
    raise_supervisor_flag();
    board_supervisor_irq();
}

static void sos_at(uint32_t now)
{
    TIM5->CNT = now;
    raise_sos_flags();
    board_sos_irq();
}

static bool enabled_at_bias(void)
{
    return test_scan.mems_enabled && (GPIOB->ODR & MEMS_ENABLE_PIN) != 0U &&
        filter_clocks_continuous() && last_tuple_valid &&
        last_tuple.a == 29491U && last_tuple.b == 29491U &&
        last_tuple.c == 29491U && last_tuple.d == 29491U;
}

static bool polygon_on(void)
{
    return test_scan.power_on && (GPIOA->ODR & GECKO_POWER_PIN) == 0U &&
        (GPIOB->ODR & GECKO_RUN_PIN) == 0U &&
        (TIM1->CR1 & TIM_CR1_CEN) != 0U &&
        (TIM1->BDTR & TIM_BDTR_MOE) != 0U &&
        (GPIOA->MODER & GPIO_MODER_MODE8) == GPIO_MODER_MODE8_1;
}

static bool polygon_and_acquisition_off(void)
{
    return !test_scan.power_on && !sos_receiving &&
        (GPIOA->ODR & GECKO_POWER_PIN) != 0U &&
        (GPIOB->ODR & GECKO_RUN_PIN) != 0U &&
        (TIM1->CR1 & TIM_CR1_CEN) == 0U &&
        (GPIOA->ODR & (REF_PIN | BTRIG_PIN)) == 0U &&
        (TIM2->CCER & TIM_CCER_CC1E) == 0U &&
        (TIM2->SMCR & TIM_SMCR_SMS) == 0U &&
        (GPIOA->MODER & GPIO_MODER_MODE1) == GPIO_MODER_MODE1_0;
}

static void verify_zero_profile(void)
{
    uint32_t i;
    CHECK(board_profile_amplitude() == 0U && board_profile_requested_amplitude() == 0U);
    /* The app rejects nonzero YAMP in these overlays. The common profile API
       retains its normal maximum; this model exercises only the fixed zero. */
    CHECK(board_profile_request_amplitude(0U));
    CHECK(board_profile_apply_pending());
    for (i = 0U; i < board_y_row_count; ++i) {
        CHECK(board_y_rows[i].a == 29491U && board_y_rows[i].b == 29491U &&
            board_y_rows[i].c == 29491U && board_y_rows[i].d == 29491U);
    }
}

static void start_gecko(uint32_t startup_phase, uint32_t scan_phase)
{
    uint32_t i, now;
    setup();
    test_scan.port = board_scan_port(); /* Real DAC init, relay and motor path. */
    GPIOB->IDR = 0U;
    mems_emergency_expected = 0U;
    verify_zero_profile();
    vref_wire_phase = startup_phase;
    CHECK(scan_start(&test_scan, 0U, true) == SCAN_OK);
    CHECK(test_scan.state == SCAN_WAIT_POWER && test_scan.power_on &&
        (GPIOA->ODR & GECKO_POWER_PIN) == 0U &&
        (GPIOB->ODR & GECKO_RUN_PIN) != 0U && !test_scan.mems_enabled);
    poll(500000U, true);
    CHECK(test_scan.state == SCAN_WAIT_SPEED && polygon_on() && !test_scan.mems_enabled);
    poll(600000U, true);
    CHECK(test_scan.state == SCAN_WAIT_MEMS && enabled_at_bias() &&
        test_scan.mems_phase == MEMS_PHASE_BIAS_HOLD && !sos_receiving);
    poll(620000U, true);
    for (i = 1U; i <= 200U; ++i) poll(620000U + i * 1000U, true);
    CHECK(test_scan.mems_phase == MEMS_PHASE_START_HOLD && enabled_at_bias());
    vref_wire_phase = scan_phase;
    poll(840000U, true);
    CHECK(test_scan.mems_phase == MEMS_PHASE_SCANNING &&
        test_scan.state == SCAN_WAIT_SYNC && sos_receiving && enabled_at_bias());
    for (i = 1U; i <= 4U; ++i) {
        now = 840000U + i * 4000U;
        sos_at(now);
        CHECK(test_scan.line_count == 0U && !test_scan.pending_pulse);
        supervisor(now + 1100U);
    }
    CHECK(test_scan.state == SCAN_RUNNING && test_scan.sos_count == 4U &&
        test_scan.slot == 0U && enabled_at_bias() && polygon_on());
}

static void finish_stop(uint32_t now, uint32_t phase, bool gecko)
{
    uint32_t i;
    vref_wire_phase = phase;
    scan_stop(&test_scan, now);
    CHECK(test_scan.state == SCAN_STOPPING && !sos_receiving && !line_moving &&
        !staged_ready && test_scan.mems_phase == MEMS_PHASE_MOVE_CENTER &&
        (GPIOB->ODR & GECKO_RUN_PIN) != 0U &&
        (TIM1->CR1 & TIM_CR1_CEN) == 0U && enabled_at_bias());
    for (i = 1U; i <= 200U; ++i) {
        poll(now + i * 1000U, false);
        CHECK(enabled_at_bias());
    }
    CHECK(test_scan.mems_phase == MEMS_PHASE_CENTER_HOLD);
    poll(now + 220000U, false);
    CHECK(!test_scan.mems_enabled && (GPIOB->ODR & MEMS_ENABLE_PIN) == 0U &&
        filter_clocks_continuous());
    if (gecko) {
        poll(now + 220001U, false);
        poll(now + 320001U, false);
    } else {
        poll(now + 220001U, false);
    }
    CHECK(test_scan.state == SCAN_IDLE && !test_scan.shutdown_pending &&
        polygon_and_acquisition_off() && filter_clocks_continuous());
}

void vref_sequence_test(void)
{
    uint32_t i, slot, now;
    mems_sequence_stage = mems_frame_slot = 0U; /* Retain MMIO-model markers under LTO. */
    CHECK(!BOARD_MEMS_SLOW_TEST && !BOARD_MEMS_LINE_RAMP_ENABLED &&
        BOARD_MEMS_FLYBACK_RAMP_ENABLED);
    start_gecko(1U, 2U);
    for (slot = 0U; slot < 50U; ++slot) {
        bool flyback = slot % 25U == 24U;
        now = 860000U + slot * 4000U;
        CHECK(test_scan.pulse_prepared == !flyback);
        CHECK((GPIOA->MODER & GPIO_MODER_MODE1) ==
            (flyback ? GPIO_MODER_MODE1_0 : GPIO_MODER_MODE1_1));
        sos_at(now);
        CHECK(test_scan.state == SCAN_RUNNING && !test_scan.pending_pulse &&
            enabled_at_bias() && polygon_on());
        CHECK(line_moving == (VREF_TEST_REPEAT && flyback));
        if (line_moving)
            for (i = 1U; i <= 10U; ++i) line_tick(now + i * 50U);
        supervisor(now + 1100U);
        CHECK(!line_moving && enabled_at_bias() && polygon_on() &&
            test_scan.state == SCAN_RUNNING && sos_receiving);
    }
    CHECK(test_scan.sos_count == 54U && test_scan.line_count == 48U &&
        test_scan.frame_count == 2U && test_scan.slot == 0U);
    finish_stop(1057500U, 3U, true);

    /* Repeat exactly the same experiment with the internal MEMS-only cadence. */
    setup(); test_scan.port = board_scan_port();
    GPIOB->IDR = AT_SPEED_PIN;
    mems_emergency_expected = 0U;
    verify_zero_profile();
    vref_wire_phase = 4U;
    CHECK(scan_start_mems(&test_scan, 0U) == SCAN_OK);
    CHECK(enabled_at_bias() && polygon_and_acquisition_off());
    poll(20000U, false);
    for (i = 1U; i <= 200U; ++i) poll(20000U + i * 1000U, false);
    vref_wire_phase = 5U;
    poll(240000U, false);
    CHECK(test_scan.state == SCAN_RUNNING && test_scan.mems_only &&
        test_scan.mems_phase == MEMS_PHASE_SCANNING && enabled_at_bias());
    for (slot = 0U; slot < 50U; ++slot) {
        now = test_scan.mems_slot_tick_us + 4000U;
        supervisor(now);
        CHECK(line_moving == (VREF_TEST_REPEAT && slot % 25U == 24U));
        if (line_moving)
            for (i = 1U; i <= 10U; ++i) line_tick(now + i * 50U);
        CHECK(test_scan.state == SCAN_RUNNING && enabled_at_bias() &&
            polygon_and_acquisition_off() && !line_moving);
    }
    CHECK(test_scan.mems_slot_count == 50U && test_scan.mems_frame_count == 2U &&
        test_scan.sos_count == 0U && test_scan.line_count == 0U &&
        test_scan.frame_count == 0U && test_scan.slot == 0U);
    finish_stop(441000U, 6U, false);

    if (VREF_TEST_REPEAT) {
        /* A fault while repeating bias words follows the real DAC-fault path. */
        start_gecko(7U, 7U);
        vref_wire_phase = 8U;
        mems_dma_fault = 1U;
        mems_emergency_expected = 1U;
        sos_at(860000U);
        CHECK(test_scan.state == SCAN_FAULT && test_scan.error == SCAN_DAC_FAILURE &&
            !test_scan.mems_enabled && !sos_receiving && !line_moving &&
            (GPIOB->ODR & MEMS_ENABLE_PIN) == 0U &&
            (TIM2->CCER & TIM_CCER_CC1E) == 0U &&
            (TIM2->SMCR & TIM_SMCR_SMS) == 0U &&
            (SPI1->CR2 & SPI_CR2_TXDMAEN) == 0U &&
            (DMA2_Stream3->CR & DMA_SxCR_EN) == 0U &&
            (GPIOB->ODR & DAC_CS_PIN) != 0U && filter_clocks_continuous());
    }
    mems_sequence_result = 0U;
    __BKPT(0);
}
