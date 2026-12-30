/* Actual board SPI serialization, filter clocks, EN, line ISR and core phases. */
#include "../Core/Src/board_g474.c"
#include "dma.h"
#include <string.h>

volatile uint32_t mems_sequence_result, mems_emergency_expected;
volatile uint32_t mems_sequence_stage, mems_frame_slot;
volatile uint32_t mems_dma_fault;
uint32_t SystemCoreClock = 144000000U;
static scan_controller_t test_scan;
#define CHECK(x) do { if (!(x)) { mems_sequence_result = __LINE__; __BKPT(1); return; } } while (0)

/* Only the clock-query/base-start HAL adapters are mocked. board_init itself
   and all subsequent board/scan transitions execute the production ARM code. */
TIM_HandleTypeDef htim5, htim6;
IWDG_HandleTypeDef hiwdg;
uint32_t HAL_RCC_GetHCLKFreq(void) { return BOARD_TIMER_HZ; }
uint32_t HAL_RCC_GetPCLK1Freq(void) { return BOARD_TIMER_HZ; }
uint32_t HAL_RCC_GetPCLK2Freq(void) { return BOARD_TIMER_HZ; }
uint32_t HAL_RCCEx_GetPeriphCLKFreq(uint32_t peripheral)
{ (void)peripheral; return BOARD_TIMER_HZ; }
void HAL_RCC_EnableCSS(void) { RCC->CR |= RCC_CR_CSSON; }
HAL_StatusTypeDef HAL_TIM_Base_Start(TIM_HandleTypeDef *timer)
{ timer->Instance->CR1 |= TIM_CR1_CEN; return HAL_OK; }
HAL_StatusTypeDef HAL_TIM_Base_Start_IT(TIM_HandleTypeDef *timer)
{ timer->Instance->DIER |= TIM_DIER_UIE; return HAL_TIM_Base_Start(timer); }
HAL_StatusTypeDef HAL_IWDG_Refresh(IWDG_HandleTypeDef *watchdog)
{ (void)watchdog; return HAL_OK; }

static bool filter_clocks_continuous(void)
{
    return (TIM3->CR1 & TIM_CR1_CEN) != 0U &&
        (TIM3->CCER & (TIM_CCER_CC1E | TIM_CCER_CC2E)) == (TIM_CCER_CC1E | TIM_CCER_CC2E) &&
        (GPIOC->MODER & GPIO_MODER_MODE6) == GPIO_MODER_MODE6_1 &&
        (GPIOB->MODER & GPIO_MODER_MODE5) == GPIO_MODER_MODE5_1 &&
        TIM3->CNT == 1234U && TIM3->EGR == 0U;
}

void Error_Handler(void) { mems_sequence_result = 0xeeeeU; __BKPT(1); }
static bool test_motor(void *context, bool on)
{
    (void)context;
    if (!on) return true;
    TIM2->CR1 &= ~TIM_CR1_CEN;
    /* Initialization command encoding is inherited and already tested; this
       model enters with SPI ready and verifies the actual four-channel writes. */
    return write_bias(NULL);
}
static void test_power(void *context, bool on) { (void)context; (void)on; }

static void poll(uint32_t now, bool speed)
{
    TIM5->CNT = now;
    scan_poll(&test_scan, now, speed);
}
static __attribute__((noinline, noclone)) void raise_line_flag(void)
{ TIM7->SR = TIM_SR_UIF; }
static __attribute__((noinline, noclone)) void raise_sos_flags(void)
{ TIM2->SR = TIM_SR_CC1IF | TIM_SR_UIF; }
static void line_tick(uint32_t now)
{
    TIM5->CNT = now;
    raise_line_flag();
    board_line_move_irq();
}
static void setup(void)
{
    scan_port_t port = { NULL, test_motor, mems_enable, write_y, prepare_pulse,
        cancel_pulse, test_power, sos_enable, write_bias, move_mems, init_mems };
    board_profile_init();
    mems_dma_fault = 0U;
    scan_init(&test_scan, &board_scan_config, &port);
    board_early_safe_pins();
    TIM5->CNT = 0U;
    TIM5->PSC = 143U; TIM5->ARR = UINT32_MAX;
    TIM6->PSC = 143U; TIM6->ARR = 999U;
    TIM3->PSC = 0U; TIM3->ARR = 7799U;
    TIM3->CCR1 = TIM3->CCR2 = 3900U;
    TIM3->CR1 = 0U; TIM3->CCER = 0U;
    htim5.Instance = TIM5; htim6.Instance = TIM6;
    /* Execute the generated SPI initializer and real ST HAL, so the register
       check catches stale generated code as well as the wrong IOC phase. */
    hspi1.State = HAL_SPI_STATE_RESET;
    SPI1->CR1 = SPI_CR1_CPOL | SPI_CR1_CPHA;
    MX_DMA_Init();
    MX_SPI1_Init();
    CHECK((SPI1->CR1 & (SPI_CR1_CPOL | SPI_CR1_CPHA)) == 0U);
    CHECK((SPI1->CR1 & SPI_CR1_BR_Msk) == SPI_BAUDRATEPRESCALER_16);
    CHECK((SPI1->CR2 & SPI_CR2_DS_Msk) == SPI_DATASIZE_8BIT);
    CHECK((SPI1->CR2 & SPI_CR2_NSSP) == 0U);
    CHECK(hspi1.hdmatx != NULL && hspi1.hdmatx->Instance == DMA1_Channel1);
    CHECK((DMA1_Channel1->CCR & (DMA_CCR_DIR | DMA_CCR_MINC | DMA_CCR_PL)) ==
        (DMA_CCR_DIR | DMA_CCR_MINC | DMA_CCR_PL));
    CHECK((GPIOA->MODER & (GPIO_MODER_MODE5 | GPIO_MODER_MODE7)) ==
        (GPIO_MODER_MODE5_1 | GPIO_MODER_MODE7_1));
    SPI_1LINE_TX(&hspi1);
    __HAL_SPI_ENABLE(&hspi1);
    SPI1->SR = SPI_SR_TXE;
    TIM2->PSC = 143U;
    TIM2->CR1 = TIM_CR1_OPM | TIM_CR1_URS;
    TIM2->SMCR = TIM_TS_TI1FP1 | TIM_SLAVEMODE_TRIGGER;
    TIM2->CCMR1 = TIM_CCMR1_CC1S_0 | (BOARD_SOS_INPUT_FILTER << TIM_CCMR1_IC1F_Pos);
    TIM2->CCER = TIM_CCER_CC1P | TIM_CCER_CC2E;
    TIM2->DIER = TIM_DIER_UIE;
    TIM7->PSC = 143U; TIM7->ARR = 49U;
    MODIFY_REG(GPIOA->MODER, GPIO_MODER_MODE0, GPIO_MODER_MODE0_1);
    MODIFY_REG(GPIOA->AFR[0], GPIO_AFRL_AFSEL0, GPIO_AF1_TIM2);
    GPIOA->BSRR = DAC_CS_PIN;
    CHECK(board_init(&test_scan));
    CHECK((TIM3->CR1 & TIM_CR1_CEN) != 0U && (GPIOB->ODR & MEMS_ENABLE_PIN) == 0U);
    /* The register model does not advance TIM3 automatically. A sentinel
       catches any counter reset or update event caused by START/STOP/EN. */
    TIM3->CNT = 1234U; TIM3->EGR = 0U;
    CHECK(filter_clocks_continuous());
    last_tuple_valid = false;
}

void mems_sequence_test(void)
{
    uint32_t i, t, before;
    y_dac_row_t stopped_at;
    /* Transfer error, no DMA progress, and TC-before-stalled-FIFO must all
       time out safely without leaving a DMA request or SYNC active. */
    for (i = 1U; i <= 3U; ++i) {
        setup();
        mems_dma_fault = i;
        CHECK(!spi_word(0x007333U));
        CHECK((DMA1_Channel1->CCR & DMA_CCR_EN) == 0U);
        CHECK((SPI1->CR2 & SPI_CR2_TXDMAEN) == 0U);
        CHECK((SPI1->CR1 & SPI_CR1_SPE) == 0U);
        CHECK((DMA1->ISR & (DMA_ISR_TCIF1 | DMA_ISR_TEIF1)) == 0U);
        CHECK((GPIOA->ODR & DAC_CS_PIN) != 0U && filter_clocks_continuous());
    }
    setup();
    CHECK(test_scan.state == SCAN_IDLE && filter_clocks_continuous());
    CHECK(scan_start(&test_scan, 0U, true) == SCAN_OK);
    CHECK(filter_clocks_continuous());
    poll(500000U, true); poll(600000U, true);
    CHECK(test_scan.state == SCAN_WAIT_MEMS && test_scan.mems_enabled && !sos_receiving);
    CHECK(last_tuple_valid && memcmp(&last_tuple, &board_bias, sizeof(last_tuple)) == 0);
    CHECK((TIM3->CR1 & TIM_CR1_CEN) != 0U && (GPIOB->ODR & MEMS_ENABLE_PIN) != 0U);
    CHECK(filter_clocks_continuous());
    poll(620000U, true);
    for (i = 1U; i <= 200U; ++i) poll(620000U + i * 1000U, true);
    CHECK(test_scan.mems_phase == MEMS_PHASE_START_HOLD && !sos_receiving);
    CHECK(memcmp(&last_tuple, &board_y_rows[0], sizeof(last_tuple)) == 0);
    poll(840000U, true); CHECK(test_scan.state == SCAN_WAIT_SYNC && sos_receiving);
    for (i = 1U; i <= 4U; ++i) {
        t = 840000U + i * 4000U;
        TIM5->CNT = t; scan_on_sos(&test_scan, t);
    }
    CHECK(test_scan.state == SCAN_RUNNING);

    /* Ordinary line and blank flyback choose their motion independently. */
    TIM5->CNT = 860000U; CHECK(write_y(NULL, 1U, false));
    CHECK(line_moving == (BOARD_MEMS_LINE_RAMP_ENABLED != 0));
    if (BOARD_MEMS_LINE_RAMP_ENABLED)
        for (i = 1U; i <= 10U; ++i) line_tick(860000U + i * 50U);
    CHECK(!line_moving && memcmp(&last_tuple, &board_y_rows[1], sizeof(last_tuple)) == 0);
    CHECK(write_tuple(&board_y_rows[23])); /* Place test fixture at the final row. */
    TIM5->CNT = 864000U; CHECK(write_y(NULL, 0U, true));
    CHECK(line_moving == (BOARD_MEMS_FLYBACK_RAMP_ENABLED != 0));
    if (BOARD_MEMS_FLYBACK_RAMP_ENABLED)
        for (i = 1U; i <= 10U; ++i) line_tick(864000U + i * 50U);
    CHECK(!line_moving && memcmp(&last_tuple, &board_y_rows[0], sizeof(last_tuple)) == 0);

    /* STOP snapshots the latest command, including half-way through flyback. */
    CHECK(write_tuple(&board_y_rows[23]));
    TIM5->CNT = 868000U; CHECK(write_y(NULL, 0U, true));
    if (BOARD_MEMS_FLYBACK_RAMP_ENABLED)
        for (i = 1U; i <= 4U; ++i) line_tick(868000U + i * 50U);
    stopped_at = last_tuple;
    TIM5->CNT = 868250U; scan_stop(&test_scan, 868250U);
    CHECK(test_scan.mems_enabled && !line_moving && !sos_receiving &&
        test_scan.mems_phase == MEMS_PHASE_MOVE_CENTER);
    CHECK(memcmp(&motion_start, &stopped_at, sizeof(stopped_at)) == 0 &&
          memcmp(&last_tuple, &stopped_at, sizeof(stopped_at)) == 0);
    before = line_step;
    line_tick(868300U); CHECK(line_step == before && !line_moving);
    for (i = 1U; i <= 200U; ++i) poll(868250U + i * 1000U, false);
    CHECK(test_scan.mems_enabled && test_scan.mems_phase == MEMS_PHASE_CENTER_HOLD &&
        memcmp(&last_tuple, &board_bias, sizeof(last_tuple)) == 0);
    poll(1088250U, false);
    CHECK(!test_scan.mems_enabled && test_scan.power_on);
    poll(1088251U, false); poll(1188251U, false);
    CHECK(test_scan.state == SCAN_IDLE && !test_scan.mems_enabled && !test_scan.shutdown_pending);
    CHECK((GPIOB->ODR & MEMS_ENABLE_PIN) == 0U && filter_clocks_continuous());
    scan_stop(&test_scan, 1188252U);
    CHECK(filter_clocks_continuous());
    CHECK(scan_start(&test_scan, 1188253U, true) == SCAN_OK);
    CHECK(filter_clocks_continuous());
    scan_fail(&test_scan, SCAN_SOS_TIMEOUT, 1188254U);
    CHECK(test_scan.state == SCAN_FAULT && filter_clocks_continuous());

    /* A 1 us hardware pulse can finish before IRQ entry while the Y ramp is
       still being started. Line completion is counted once and motion continues. */
    setup(); CHECK(write_bias(NULL)); mems_enable(NULL, true);
    test_scan.mems_enabled = true; test_scan.state = SCAN_RUNNING;
    test_scan.mems_phase = MEMS_PHASE_SCANNING; test_scan.at_speed = true;
    CHECK(scan_set_delay(&test_scan, 1U) == SCAN_OK);
    TIM5->CNT = 10000U; CHECK(scan_prepare_next_sos(&test_scan, 10000U));
    CHECK(TIM2->CCR2 == 1U && TIM2->ARR == 10U);
    CHECK(write_tuple(&board_y_rows[0])); /* Startup has already reached first Y. */
    sos_enable(NULL, true);
    mems_sequence_stage = 1U;
    for (before = 0U; before < 25U; ++before) {
        bool ramp = before == 24U ? (BOARD_MEMS_FLYBACK_RAMP_ENABLED != 0) :
            (BOARD_MEMS_LINE_RAMP_ENABLED != 0);
        mems_frame_slot = before;
        t = 14000U + before * 4000U;
        TIM5->CNT = t; raise_sos_flags(); board_sos_irq();
        CHECK(test_scan.state == SCAN_RUNNING && test_scan.line_count == (before < 24U ? before + 1U : 24U) &&
            !test_scan.pending_pulse && line_moving == ramp && line_step == 0U);
        if (ramp) for (i = 1U; i <= 10U; ++i) line_tick(t + i * 50U);
        CHECK(!line_moving && memcmp(&last_tuple, &board_y_rows[before < 24U ? before : 0U], sizeof(last_tuple)) == 0);
        TIM5->CNT = t + 1100U; rearm_sos_if_ready(t + 1100U);
    }
    mems_sequence_stage = 0U;
    CHECK(test_scan.line_count == 24U && test_scan.frame_count == 1U && test_scan.slot == 0U);
    scan_stop(&test_scan, 111150U);
    for (i = 1U; i <= 200U; ++i) poll(111150U + i * 1000U, false);
    poll(331150U, false); CHECK(!test_scan.mems_enabled);
    CHECK(filter_clocks_continuous());

    if (BOARD_MEMS_LINE_RAMP_ENABLED || BOARD_MEMS_FLYBACK_RAMP_ENABLED) {
        /* A stalled active ramp still faults before the next SOS can be armed. */
        setup();
        CHECK(write_bias(NULL)); mems_enable(NULL, true);
        test_scan.mems_enabled = true; test_scan.state = SCAN_RUNNING;
        test_scan.mems_phase = MEMS_PHASE_SCANNING;
        test_scan.at_speed = true;
        TIM5->CNT = 10000U; CHECK(write_y(NULL, 0U, BOARD_MEMS_FLYBACK_RAMP_ENABLED != 0));
        line_tick(10760U);
        CHECK(test_scan.error == SCAN_MEMS_MOVE_DEADLINE && !line_moving && test_scan.mems_enabled);
        CHECK(filter_clocks_continuous());
        t = test_scan.mems_tick_us;
        for (i = 1U; i <= 200U; ++i) poll(t + i * 1000U, false);
        poll(t + 220000U, false);
        CHECK(test_scan.state == SCAN_FAULT && !test_scan.mems_enabled && filter_clocks_continuous());
        CHECK(scan_clear_fault(&test_scan) == SCAN_OK && filter_clocks_continuous());
        CHECK(scan_start(&test_scan, t + 220001U, true) == SCAN_OK && filter_clocks_continuous());
    }

    /* SPI failure during a ramp must not queue more motion on an uncertain DAC. */
    setup(); CHECK(write_bias(NULL)); mems_enable(NULL, true);
    test_scan.mems_enabled = true; test_scan.state = SCAN_RUNNING;
    test_scan.mems_phase = MEMS_PHASE_SCANNING;
    test_scan.at_speed = true;
    mems_emergency_expected = 1U;
    if (BOARD_MEMS_LINE_RAMP_ENABLED || BOARD_MEMS_FLYBACK_RAMP_ENABLED) {
        TIM5->CNT = 20000U; CHECK(write_y(NULL, 0U, BOARD_MEMS_FLYBACK_RAMP_ENABLED != 0));
        SPI1->SR = SPI_SR_TXE | SPI_SR_BSY;
        line_tick(20050U);
    } else {
        CHECK(scan_prepare_next_sos(&test_scan, 20000U));
        sos_enable(NULL, true); TIM5->CNT = 24000U;
        SPI1->SR = SPI_SR_TXE | SPI_SR_BSY;
        raise_sos_flags(); board_sos_irq();
    }
    CHECK(test_scan.error == SCAN_DAC_FAILURE && !test_scan.mems_enabled && !line_moving && !sos_receiving);
    CHECK((GPIOB->ODR & MEMS_ENABLE_PIN) == 0U);
    CHECK(filter_clocks_continuous());

    /* A failed direct line write takes the same immediate DAC-fault path. */
    setup(); CHECK(write_bias(NULL)); mems_enable(NULL, true);
    test_scan.mems_enabled = true; test_scan.state = SCAN_RUNNING;
    test_scan.mems_phase = MEMS_PHASE_SCANNING;
    test_scan.at_speed = true; test_scan.slot = 1U;
    CHECK(scan_prepare_next_sos(&test_scan, 30000U));
    sos_enable(NULL, true); TIM5->CNT = 34000U;
    SPI1->SR = SPI_SR_TXE | SPI_SR_BSY;
    raise_sos_flags(); board_sos_irq();
    if (BOARD_MEMS_LINE_RAMP_ENABLED) line_tick(34050U);
    CHECK(test_scan.error == SCAN_DAC_FAILURE && !test_scan.mems_enabled && !line_moving && !sos_receiving);
    CHECK((GPIOB->ODR & MEMS_ENABLE_PIN) == 0U);
    CHECK(filter_clocks_continuous());
    /* Fatal output disable also leaves the already initialized FCLK alone. */
    controller = NULL;
    DMA1_Channel1->CCR |= DMA_CCR_EN;
    board_emergency_off();
    CHECK((GPIOB->ODR & MEMS_ENABLE_PIN) == 0U && filter_clocks_continuous());
    CHECK((DMA1_Channel1->CCR & DMA_CCR_EN) == 0U &&
        (SPI1->CR2 & SPI_CR2_TXDMAEN) == 0U && (GPIOA->ODR & DAC_CS_PIN) != 0U);
    mems_sequence_result = 0U;
    __BKPT(0);
}
