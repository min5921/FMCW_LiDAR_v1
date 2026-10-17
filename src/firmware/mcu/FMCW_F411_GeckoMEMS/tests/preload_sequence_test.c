/* Actual F411 SPI/DMA input-register staging and SOS output commits. */
#include "mems_sequence_test.c"

volatile uint32_t preload_wire_phase;

static void sos_at(uint32_t now)
{
    TIM5->CNT = now;
    raise_sos_flags();
    board_sos_irq();
}

static void rearm_at(uint32_t now)
{
    TIM5->CNT = now;
    rearm_sos_if_ready(now);
}

static void park_after_stop(uint32_t now)
{
    uint32_t i;
    scan_stop(&test_scan, now);
    CHECK(!sos_receiving && !line_moving && !staged_ready && test_scan.mems_enabled);
    for (i = 1U; i <= 200U; ++i) poll(now + i * 1000U, false);
    poll(now + 220000U, false);
    CHECK(!test_scan.mems_enabled && filter_clocks_continuous());
}

void preload_sequence_test(void)
{
    uint32_t i, slot, t;
    y_dac_row_t committed;
    CHECK(!BOARD_MEMS_SLOW_TEST && !BOARD_MEMS_LINE_RAMP_ENABLED &&
        BOARD_MEMS_FLYBACK_RAMP_ENABLED);
    setup();
    CHECK(scan_start(&test_scan, 0U, true) == SCAN_OK);
    poll(500000U, true); poll(600000U, true); poll(620000U, true);
    for (i = 1U; i <= 200U; ++i) poll(620000U + i * 1000U, true);
    preload_wire_phase = 1U;
    poll(840000U, true);
    CHECK(test_scan.state == SCAN_WAIT_SYNC && sos_receiving);
    for (i = 1U; i <= 4U; ++i) {
        t = 840000U + i * 4000U;
        sos_at(t);
        rearm_at(t + 1100U);
    }
    preload_wire_phase = 0U;
    CHECK(test_scan.state == SCAN_RUNNING &&
        memcmp(&last_tuple, &board_y_rows[0], sizeof(last_tuple)) == 0);

    mems_sequence_stage = 1U;
    for (slot = 0U; slot < 25U; ++slot) {
        t = 860000U + slot * 4000U;
        mems_frame_slot = slot;
        preload_wire_phase = slot == 0U ? 2U : (slot == 1U ? 4U : 0U);
        sos_at(t);
        CHECK(test_scan.state == SCAN_RUNNING && !test_scan.pending_pulse);
        preload_wire_phase = 0U;
        if (slot == 24U) {
            CHECK(line_moving);
            for (i = 1U; i <= 10U; ++i) line_tick(t + i * 50U);
        }
        CHECK(!line_moving && memcmp(&last_tuple,
            &board_y_rows[slot < 24U ? slot : 0U], sizeof(last_tuple)) == 0);
        preload_wire_phase = slot == 0U ? 3U : (slot == 24U ? 5U : 0U);
        rearm_at(t + 1100U);
        preload_wire_phase = 0U;
        CHECK(test_scan.state == SCAN_RUNNING && sos_receiving);
    }
    mems_sequence_stage = 0U;
    CHECK(test_scan.slot == 0U && test_scan.frame_count == 1U && test_scan.line_count == 24U);
    preload_wire_phase = 6U;
    sos_at(960000U);
    preload_wire_phase = 7U;
    rearm_at(961100U);
    preload_wire_phase = 8U;
    sos_at(964000U);
    preload_wire_phase = 0U;
    rearm_at(965100U); /* Row 2 is staged while row 1 remains on the outputs. */
    committed = last_tuple;
    CHECK(staged_ready && staged_row == 2U &&
        memcmp(&committed, &board_y_rows[1], sizeof(committed)) == 0);
    park_after_stop(965500U);
    CHECK(memcmp(&motion_start, &committed, sizeof(committed)) == 0 &&
        memcmp(&last_tuple, &board_bias, sizeof(last_tuple)) == 0);

    /* Invalid row staging cannot accidentally latch stale input registers.
       Neither a missing nor a mismatched row may transmit UPDATE ALL. */
    setup(); CHECK(write_bias(NULL)); mems_enable(NULL, true);
    test_scan.mems_enabled = true; test_scan.state = SCAN_RUNNING;
    test_scan.mems_phase = MEMS_PHASE_SCANNING; test_scan.at_speed = true;
    committed = last_tuple;
    preload_wire_phase = 11U;
    CHECK(!write_y(NULL, 0U, false));
    preload_wire_phase = 0U;
    CHECK(last_tuple_valid && !staged_ready &&
        memcmp(&last_tuple, &committed, sizeof(last_tuple)) == 0);
    CHECK(preload_y(1U));
    preload_wire_phase = 12U;
    CHECK(!write_y(NULL, 0U, false));
    preload_wire_phase = 0U;
    CHECK(last_tuple_valid && staged_ready && staged_row == 1U &&
        memcmp(&last_tuple, &committed, sizeof(last_tuple)) == 0);
    CHECK(write_tuple(&board_bias) && !staged_ready);
    CHECK(preload_y(1U));
    park_after_stop(20000U);

    /* A stop half way through the 0.5 ms return starts at the last actual
       ramp commit, even though a following measured row had been staged. */
    setup(); CHECK(write_bias(NULL)); mems_enable(NULL, true);
    test_scan.mems_enabled = true; test_scan.state = SCAN_RUNNING;
    test_scan.mems_phase = MEMS_PHASE_SCANNING; test_scan.at_speed = true;
    test_scan.slot = 24U;
    CHECK(write_tuple(&board_y_rows[23]));
    CHECK(scan_prepare_next_sos(&test_scan, 20000U));
    sos_enable(NULL, true);
    sos_at(24000U);
    CHECK(line_moving);
    for (i = 1U; i <= 4U; ++i) line_tick(24000U + i * 50U);
    committed = last_tuple;
    park_after_stop(24250U);
    CHECK(memcmp(&motion_start, &committed, sizeof(committed)) == 0 &&
        memcmp(&last_tuple, &board_bias, sizeof(last_tuple)) == 0);

    /* Inject an error on the third word of the next-row preload. No output
       update is allowed from the partially filled input registers. */
    setup(); CHECK(write_bias(NULL)); mems_enable(NULL, true);
    test_scan.mems_enabled = true; test_scan.state = SCAN_RUNNING;
    test_scan.mems_phase = MEMS_PHASE_SCANNING; test_scan.at_speed = true;
    test_scan.slot = 1U;
    CHECK(scan_prepare_next_sos(&test_scan, 30000U));
    sos_enable(NULL, true);
    CHECK(preload_y(1U));
    sos_at(34000U);
    CHECK(test_scan.state == SCAN_RUNNING && !test_scan.pending_pulse);
    mems_dma_fault = 4U;
    mems_emergency_expected = 1U;
    preload_wire_phase = 9U;
    rearm_at(35100U);
    preload_wire_phase = 0U;
    CHECK(test_scan.error == SCAN_DAC_FAILURE && !test_scan.mems_enabled &&
        !sos_receiving && !line_moving && (TIM2->CCER & TIM_CCER_CC1E) == 0U &&
        (TIM2->SMCR & TIM_SMCR_SMS) == 0U && (GPIOB->ODR & MEMS_ENABLE_PIN) == 0U);
    CHECK((SPI1->CR2 & SPI_CR2_TXDMAEN) == 0U &&
        (DMA2_Stream3->CR & DMA_SxCR_EN) == 0U && (GPIOB->ODR & DAC_CS_PIN) != 0U);
    CHECK(filter_clocks_continuous());
    mems_sequence_result = 0U;
    __BKPT(0);
}
