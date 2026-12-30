/* Reuse the generated SPI/HAL fixture and actual board IRQs. The fast entry
   is discarded by linker GC; this entry exercises the slow comparison. */
#include "mems_sequence_test.c"

static __attribute__((noinline, noclone)) void raise_supervisor_flag(void)
{ TIM4->SR = TIM_SR_UIF; }

static void supervisor(uint32_t now)
{
    TIM5->CNT = now;
    raise_supervisor_flag();
    board_supervisor_irq();
}

void slow_mems_sequence_test(void)
{
    uint32_t i, raw, slot, t, start = 860000U;
    y_dac_row_t stopped_at;
    CHECK(BOARD_SOS_PER_SLOT == 25U && BOARD_MEMS_LINE_RAMP_US == 80000U &&
        BOARD_MEMS_FLYBACK_RAMP_US == 80000U);
    setup();
    CHECK(scan_start(&test_scan, 0U, true) == SCAN_OK);
    poll(500000U, true); poll(600000U, true); poll(620000U, true);
    CHECK(test_scan.mems_enabled && filter_clocks_continuous());
    for (i = 1U; i <= 200U; ++i) poll(620000U + i * 1000U, true);
    poll(840000U, true);
    CHECK(test_scan.state == SCAN_WAIT_SYNC && sos_receiving);
    /* Model a completed hardware one-shot at IRQ entry (DELAY 1 is tested by
       the fast suite). Supervision rearms every physical 4 ms SOS. */
    for (i = 1U; i <= 4U; ++i) {
        t = 840000U + i * 4000U;
        TIM5->CNT = t; raise_sos_flags(); board_sos_irq();
        supervisor(t + 1100U);
    }
    CHECK(test_scan.state == SCAN_RUNNING && test_scan.sos_subslot == 0U);
    CHECK(test_scan.pulse_prepared);
    mems_sequence_stage = 1U;
    for (raw = 0U; raw < 625U; ++raw) {
        slot = raw / 25U;
        mems_frame_slot = slot;
        t = start + raw * 4000U;
        TIM5->CNT = t;
        /* Service an 8 ms TIM9 ramp tick before a coincident blank SOS. */
        if (line_moving && raw % 25U != 0U && (raw % 25U) % 2U == 0U)
            line_tick(t);
        TIM5->CNT = t; raise_sos_flags(); board_sos_irq();
        CHECK(test_scan.state == SCAN_RUNNING && test_scan.error == SCAN_OK);
        CHECK(test_scan.line_count == (slot < 24U ? slot + 1U : 24U));
        CHECK(test_scan.sos_subslot == (raw + 1U) % 25U);
        if (raw % 25U == 0U) {
            CHECK(line_moving && line_step == 0U && TIM9->ARR == 7999U);
        }
        if (raw % 25U >= 20U) {
            CHECK(!line_moving && memcmp(&last_tuple, &board_y_rows[slot < 24U ? slot : 0U],
                sizeof(last_tuple)) == 0);
        }
        supervisor(t + 1100U);
        CHECK(sos_receiving && !sos_blanked && filter_clocks_continuous());
        CHECK(test_scan.pulse_prepared == (test_scan.sos_subslot == 0U && test_scan.slot < 24U));
    }
    mems_sequence_stage = 0U;
    CHECK(test_scan.slot == 0U && test_scan.frame_count == 1U && test_scan.line_count == 24U &&
        test_scan.sos_count == 629U && !line_moving);
    /* STOP in mid-ramp cancels TIM9 and parks from the latest actual tuple. */
    t = start + 2500000U;
    TIM5->CNT = t; raise_sos_flags(); board_sos_irq();
    for (i = 1U; i <= 4U; ++i) line_tick(t + i * 8000U);
    stopped_at = last_tuple;
    TIM5->CNT = t + 33000U; scan_stop(&test_scan, t + 33000U);
    CHECK(!line_moving && !sos_receiving && test_scan.mems_enabled &&
        memcmp(&motion_start, &stopped_at, sizeof(stopped_at)) == 0);
    for (i = 1U; i <= 200U; ++i) poll(t + 33000U + i * 1000U, false);
    poll(t + 253000U, false);
    CHECK(!test_scan.mems_enabled && filter_clocks_continuous());
    /* A missing TIM9 tick still faults after the slow motion deadline. */
    setup(); CHECK(write_bias(NULL)); mems_enable(NULL, true);
    test_scan.mems_enabled = true; test_scan.state = SCAN_RUNNING;
    test_scan.mems_phase = MEMS_PHASE_SCANNING; test_scan.at_speed = true;
    TIM5->CNT = 10000U; CHECK(write_y(NULL, 1U, false));
    line_tick(100001U);
    CHECK(test_scan.state == SCAN_FAULT && test_scan.error == SCAN_MEMS_MOVE_DEADLINE &&
        !line_moving && test_scan.mems_enabled);
    /* DMA errors during the slow ramp retain immediate EN shutdown. */
    setup(); CHECK(write_bias(NULL)); mems_enable(NULL, true);
    test_scan.mems_enabled = true; test_scan.state = SCAN_RUNNING;
    test_scan.mems_phase = MEMS_PHASE_SCANNING; test_scan.at_speed = true;
    TIM5->CNT = 20000U; CHECK(write_y(NULL, 1U, false));
    mems_emergency_expected = 1U; mems_dma_fault = 1U;
    line_tick(28000U);
    CHECK(test_scan.error == SCAN_DAC_FAILURE && !test_scan.mems_enabled && !line_moving &&
        !sos_receiving && filter_clocks_continuous());
    controller = NULL; board_emergency_off();
    CHECK(filter_clocks_continuous());
    mems_sequence_result = 0U;
    __BKPT(0);
}
