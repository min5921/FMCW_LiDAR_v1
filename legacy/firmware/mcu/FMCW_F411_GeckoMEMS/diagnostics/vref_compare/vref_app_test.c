/* Exercise the diagnostic overlays through the real UART/application code.
 * The existing fixture supplies only HAL UART completion and board adapters.
 * SPI/EN/FCLK behavior is checked separately by the Cortex-M4 wire model. */
#define main original_uart_regression_main
#include "../../tests/uart_console_tests.c"
#undef main

int main(void)
{
    unsigned int i;
    const char *label = strstr(BOARD_BOOT_TAG, "_QUIET_") != NULL ? "QUIET" : "REPEAT";
    char expected[40];
    queue_boundaries();
    App_Init();
    poll_app(1U);
    CHECK(strstr(output, BOARD_BOOT_TAG) != NULL && starts == 0U && !mems_on);
    CHECK(board_profile_amplitude() == 0U && board_profile_requested_amplitude() == 0U);
    for (i = 0U; i < BOARD_Y_POINT_COUNT; ++i) {
        CHECK(memcmp(&board_y_rows[i], &board_bias, sizeof(board_bias)) == 0);
    }
    (void)snprintf(expected, sizeof(expected), "VREF_TEST=%s\r\n", label);
    clear_output(); feed("STATUS\n");
    CHECK(strstr(output, "STATUS STATE=IDLE ERROR=OK READY=1") != NULL);
    CHECK(strstr(output, "Y_AMP_PM=0 REQUESTED_Y_AMP_PM=0 Y_AMP_MAX_PM=1000 ") != NULL);
    CHECK(strstr(output, expected) != NULL);
    clear_output(); feed("YAMP 0.500\n");
    CHECK(strcmp(output, "ERR:BAD_CONFIG\r\n") == 0);
    CHECK(board_profile_amplitude() == 0U && board_profile_requested_amplitude() == 0U);
    clear_output(); feed("YAMP 0\n");
    CHECK(strcmp(output, "ACK:YAMP REQUESTED_PM=0 APPLIED_PM=0\r\n") == 0);

    clear_output(); feed("START\n");
    CHECK(strcmp(output, "ACK:START\r\n") == 0 && starts == 1U && power_on && !motor_on);
    clock_us = 499999U; poll_app(1U); CHECK(!motor_on);
    clock_us = 500000U; poll_app(1U); CHECK(motor_on && motor_starts == 1U);
    clear_output(); feed("STOP\n");
    CHECK(strstr(output, "ACK:STOP") == NULL && !motor_on && power_on);
    clock_us = 600000U; poll_app(1U); CHECK(!power_on);
    CHECK(strstr(output, "ACK:STOP") == NULL);
    clock_us = 700000U; poll_app(1U);
    CHECK(strstr(output, "ACK:STOP\r\n") != NULL && app_scan->state == SCAN_IDLE);

    clear_output(); feed("MEMS_START\n");
    CHECK(strcmp(output, "ACK:MEMS_START\r\n") == 0 && dac_inits == 1U && mems_on && !power_on);
    clock_us = 720000U; poll_app(1U);
    for (i = 1U; i <= 200U; ++i) { clock_us = 720000U + i * 1000U; poll_app(1U); }
    clock_us = 940000U; poll_app(1U);
    CHECK(app_scan->state == SCAN_RUNNING && app_scan->mems_phase == MEMS_PHASE_SCANNING && mems_on);
    clear_output(); feed("YAMP 1.000\n");
    CHECK(strcmp(output, "ERR:BAD_CONFIG\r\n") == 0 && board_profile_amplitude() == 0U);
    app_scan->sos_count = app_scan->line_count = app_scan->frame_count = UINT32_MAX;
    app_scan->mems_slot_count = app_scan->mems_frame_count = UINT32_MAX;
    clear_output(); feed("STATUS\n");
    CHECK(strstr(output, "STATUS STATE=RUNNING ERROR=OK") != NULL);
    CHECK(strstr(output, "FRAMES=4294967295 ") != NULL && strstr(output, expected) != NULL);
    CHECK(strstr(output, "MODE=MEMS_ONLY") != NULL);
    receive_error(HAL_UART_ERROR_ORE, false);
    clear_output(); feed("\nSTATUS\n");
    CHECK(strstr(output, "ERR:UART_RX\r\n") != NULL && strstr(output, expected) != NULL);
    CHECK(app_scan->state == SCAN_RUNNING && mems_on);

    clear_output(); feed("STOP\n");
    CHECK(strstr(output, "ACK:STOP") == NULL && mems_on && app_scan->state == SCAN_STOPPING);
    for (i = 1U; i <= 200U; ++i) { clock_us = 940000U + i * 1000U; poll_app(1U); }
    CHECK(mems_on && strstr(output, "ACK:STOP") == NULL);
    clock_us = 1160000U; poll_app(1U);
    CHECK(!mems_on && !power_on && app_scan->state == SCAN_IDLE);
    CHECK(strstr(output, "ACK:STOP\r\n") != NULL);
    printf("PASS %s diagnostic UART: fixed bias, labels, range rejection, RX recovery and completed STOP.\n", label);
    return 0;
}
