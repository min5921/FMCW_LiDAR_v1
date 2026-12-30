/* Runtime Y range changes through the actual F411 preload/SOS/flyback path. */
#include "mems_sequence_test.c"

/* The Python wire model uses these only as independent test expectations. */
volatile uint32_t range_wire_kind, range_wire_amplitude, range_wire_row;
volatile uint32_t range_wire_start_amplitude, range_wire_start_row, range_wire_step;

static void range_sos(uint32_t now, uint16_t amplitude, uint16_t row)
{
    range_wire_amplitude = amplitude;
    range_wire_row = row;
    range_wire_kind = 1U;
    TIM5->CNT = now;
    raise_sos_flags();
    board_sos_irq();
    range_wire_kind = 0U;
    CHECK(test_scan.state == SCAN_RUNNING && !test_scan.pending_pulse && !line_moving);
    CHECK(board_profile_amplitude() == amplitude && last_tuple_valid && !staged_ready);
    CHECK(memcmp(&last_tuple, &board_y_rows[row], sizeof(last_tuple)) == 0);
    CHECK(filter_clocks_continuous());
}

static void range_rearm(uint32_t now, uint16_t amplitude, uint16_t row)
{
    range_wire_amplitude = amplitude;
    range_wire_row = row;
    range_wire_kind = 3U;
    TIM5->CNT = now;
    rearm_sos_if_ready(now);
    range_wire_kind = 0U;
    CHECK(test_scan.state == SCAN_RUNNING && sos_receiving && staged_ready && staged_row == row);
    CHECK(board_profile_amplitude() == amplitude &&
        memcmp(&staged_tuple, &board_y_rows[row], sizeof(staged_tuple)) == 0);
}

static void range_start(uint32_t now)
{
    uint32_t i;
    CHECK(scan_start(&test_scan, now, true) == SCAN_OK);
    poll(now + 500000U, true); poll(now + 600000U, true); poll(now + 620000U, true);
    for (i = 1U; i <= 200U; ++i) poll(now + 620000U + i * 1000U, true);
    poll(now + 840000U, true);
    CHECK(test_scan.state == SCAN_WAIT_SYNC && sos_receiving);
    for (i = 1U; i <= 4U; ++i) {
        uint32_t t = now + 840000U + i * 4000U;
        TIM5->CNT = t; raise_sos_flags(); board_sos_irq();
        TIM5->CNT = t + 1100U; rearm_sos_if_ready(t + 1100U);
    }
    CHECK(test_scan.state == SCAN_RUNNING && staged_ready && staged_row == 0U);
}

static void range_stop(uint32_t now, const y_dac_row_t *committed)
{
    uint32_t i;
    scan_stop(&test_scan, now);
    CHECK(!sos_receiving && !line_moving && !staged_ready && test_scan.mems_enabled);
    CHECK(memcmp(&motion_start, committed, sizeof(*committed)) == 0 &&
        memcmp(&last_tuple, committed, sizeof(*committed)) == 0);
    for (i = 1U; i <= 200U; ++i) poll(now + i * 1000U, false);
    poll(now + 220000U, false); poll(now + 220001U, false); poll(now + 320001U, false);
    CHECK(test_scan.state == SCAN_IDLE && !test_scan.shutdown_pending &&
        !test_scan.mems_enabled && memcmp(&last_tuple, &board_bias, sizeof(last_tuple)) == 0);
    CHECK(filter_clocks_continuous());
}

static void range_return(uint32_t now, uint16_t old_amplitude, uint16_t new_amplitude,
    bool request_zero_midway)
{
    uint32_t i;
    y_dac_row_t old_last = last_tuple, endpoint;
    CHECK(test_scan.slot == 24U && !staged_ready);
    range_wire_kind = 2U;
    range_wire_start_amplitude = old_amplitude;
    range_wire_start_row = 23U;
    range_wire_amplitude = new_amplitude;
    range_wire_row = 0U;
    TIM5->CNT = now; raise_sos_flags(); board_sos_irq();
    CHECK(test_scan.state == SCAN_RUNNING && line_moving && line_step == 0U);
    CHECK(board_profile_amplitude() == new_amplitude && !staged_ready &&
        memcmp(&line_start, &old_last, sizeof(old_last)) == 0 &&
        memcmp(&last_tuple, &old_last, sizeof(old_last)) == 0);
    endpoint = board_y_rows[0];
    CHECK(memcmp(&line_end, &endpoint, sizeof(endpoint)) == 0);
    for (i = 1U; i <= 10U; ++i) {
        range_wire_step = i;
        line_tick(now + i * 50U);
        CHECK(test_scan.state == SCAN_RUNNING && filter_clocks_continuous());
        if (request_zero_midway && i == 4U) {
            CHECK(board_profile_request_amplitude(0U));
            CHECK(board_profile_amplitude() == new_amplitude &&
                board_profile_requested_amplitude() == 0U &&
                memcmp(&line_end, &endpoint, sizeof(endpoint)) == 0 &&
                memcmp(&board_y_rows[0], &endpoint, sizeof(endpoint)) == 0);
        }
    }
    range_wire_kind = 0U;
    CHECK(!line_moving && memcmp(&last_tuple, &endpoint, sizeof(endpoint)) == 0);
    CHECK(test_scan.slot == 0U);
    range_rearm(now + 1100U, new_amplitude, 0U);
}

void range_sequence_test(void)
{
    uint32_t row, now = 860000U;
    y_dac_row_t before[BOARD_Y_POINT_COUNT], staged_before, committed;
    CHECK(!BOARD_MEMS_SLOW_TEST && !BOARD_MEMS_LINE_RAMP_ENABLED &&
        BOARD_MEMS_FLYBACK_RAMP_ENABLED);
    mems_sequence_stage = 0U; mems_frame_slot = 0U;
    setup();
    CHECK(board_profile_amplitude() == 500U && board_profile_requested_amplitude() == 500U);
    CHECK(!board_profile_request_amplitude(1001U) &&
        board_profile_amplitude() == 500U && board_profile_requested_amplitude() == 500U);
    range_start(0U);

    /* Request while row 1 is committed and row 2 is already in the DAC input
       registers. No current-frame profile, staged tuple, or output may change. */
    for (row = 0U; row < 24U; ++row, now += 4000U) {
        range_sos(now, 500U, (uint16_t)row);
        if (row < 23U) range_rearm(now + 1100U, 500U, (uint16_t)(row + 1U));
        else { TIM5->CNT = now + 1100U; rearm_sos_if_ready(now + 1100U); }
        if (row == 1U) {
            memcpy(before, board_y_rows, sizeof(before)); staged_before = staged_tuple;
            committed = last_tuple;
            CHECK(board_profile_request_amplitude(300U));
            CHECK(board_profile_amplitude() == 500U && board_profile_requested_amplitude() == 300U &&
                memcmp(before, board_y_rows, sizeof(before)) == 0 &&
                memcmp(&staged_before, &staged_tuple, sizeof(staged_before)) == 0 &&
                memcmp(&committed, &last_tuple, sizeof(committed)) == 0 &&
                staged_ready && staged_row == 2U);
        }
        CHECK(board_profile_valid(&test_scan.config));
    }
    CHECK(test_scan.line_count == 24U && test_scan.frame_count == 1U);
    /* Old frame's final actual tuple must be the return's start even though
       the profile switches to 300 before its new first-row endpoint is read. */
    range_return(now, 500U, 300U, true); now += 4000U;
    CHECK(test_scan.frame_count == 1U && board_profile_requested_amplitude() == 0U);
    for (row = 0U; row < 24U; ++row, now += 4000U) {
        range_sos(now, 300U, (uint16_t)row);
        if (row < 23U) range_rearm(now + 1100U, 300U, (uint16_t)(row + 1U));
        else { TIM5->CNT = now + 1100U; rearm_sos_if_ready(now + 1100U); }
    }
    /* The zero request made inside the preceding return only takes effect at
       this following frame boundary. Zero amplitude holds all channels at bias. */
    range_return(now, 300U, 0U, false); now += 4000U;
    for (row = 0U; row < 24U; ++row, now += 4000U) {
        range_sos(now, 0U, (uint16_t)row);
        CHECK(memcmp(&last_tuple, &board_bias, sizeof(last_tuple)) == 0);
        if (row < 23U) range_rearm(now + 1100U, 0U, (uint16_t)(row + 1U));
        else { TIM5->CNT = now + 1100U; rearm_sos_if_ready(now + 1100U); }
        if (row == 1U) CHECK(board_profile_request_amplitude(1000U));
    }
    range_return(now, 0U, 1000U, false); now += 4000U;
    for (row = 0U; row < 24U; ++row, now += 4000U) {
        range_sos(now, 1000U, (uint16_t)row);
        if (row < 23U) range_rearm(now + 1100U, 1000U, (uint16_t)(row + 1U));
        else { TIM5->CNT = now + 1100U; rearm_sos_if_ready(now + 1100U); }
    }
    CHECK(board_profile_valid(&test_scan.config) && test_scan.line_count == 96U &&
        test_scan.frame_count == 4U);
    range_return(now, 1000U, 1000U, false); now += 4000U;
    for (row = 0U; row < 2U; ++row, now += 4000U) {
        range_sos(now, 1000U, (uint16_t)row);
        range_rearm(now + 1100U, 1000U, (uint16_t)(row + 1U));
    }
    CHECK(staged_ready && staged_row == 2U);

    /* STOP must use the last actually committed 1000 tuple, never a pending
       300 profile or a staged future row. Apply the pending range only after
       full shutdown (the app does this), then validate the next startup. */
    committed = last_tuple;
    CHECK(board_profile_request_amplitude(300U));
    range_stop(now + 500U, &committed);
    CHECK(board_profile_amplitude() == 1000U && board_profile_requested_amplitude() == 300U);
    CHECK(board_profile_apply_pending() && board_profile_amplitude() == 300U);
    now += 400000U;
    range_start(now);
    CHECK(memcmp(&last_tuple, &board_y_rows[0], sizeof(last_tuple)) == 0 &&
        memcmp(&staged_tuple, &board_y_rows[0], sizeof(staged_tuple)) == 0);
    now += 860000U;
    range_sos(now, 300U, 0U);
    range_rearm(now + 1100U, 300U, 1U);
    committed = last_tuple;
    CHECK(board_profile_request_amplitude(0U));
    range_stop(now + 1500U, &committed);
    CHECK(board_profile_amplitude() == 300U && board_profile_requested_amplitude() == 0U &&
        board_profile_apply_pending() && board_profile_amplitude() == 0U);

    /* Preserve immediate-off coverage in the same actual wire model. */
    setup(); CHECK(write_bias(NULL)); mems_enable(NULL, true);
    test_scan.mems_enabled = true; test_scan.state = SCAN_RUNNING;
    test_scan.mems_phase = MEMS_PHASE_SCANNING; test_scan.at_speed = true;
    CHECK(preload_y(0U));
    CHECK(scan_prepare_next_sos(&test_scan, 20000U)); sos_enable(NULL, true);
    CHECK(preload_y(0U));
    mems_dma_fault = 1U; mems_emergency_expected = 1U;
    TIM5->CNT = 24000U; raise_sos_flags(); board_sos_irq();
    CHECK(test_scan.error == SCAN_DAC_FAILURE && !test_scan.mems_enabled && !sos_receiving &&
        !staged_ready && filter_clocks_continuous());
    mems_sequence_result = 0U;
    __BKPT(0);
}

