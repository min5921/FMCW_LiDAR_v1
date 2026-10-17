#include "board_g474.h"
#include "board_profile.h"
#include "main.h"
#include "iwdg.h"
#include "spi.h"
#include "tim.h"

/* GECKO pin 4: open/high = disabled, Low = enabled. */
#define GECKO_RUN_PIN GPIO_PIN_12
#define GECKO_POWER_PIN GPIO_PIN_3
#define MEMS_ENABLE_PIN GPIO_PIN_13
#define AT_SPEED_PIN GPIO_PIN_7
#define DAC_CS_PIN GPIO_PIN_4
#define SOS_PIN GPIO_PIN_0
#define BTRIG_PIN GPIO_PIN_1
#define REF_PIN GPIO_PIN_8
#define FLASH_CS_PIN GPIO_PIN_11
#define SPI_TIMEOUT_US 100U

static scan_controller_t *controller;
static bool sos_receiving;
static bool sos_blanked;
static uint32_t sos_blank_started_us;
static y_dac_row_t last_tuple, motion_start, motion_end;
static bool last_tuple_valid, motion_to_start;
static y_dac_row_t line_start, line_end;
static bool line_moving;
static uint16_t line_step;
static uint32_t line_started_us;

_Static_assert(BOARD_MEMS_LINE_STEPS >= 2U &&
    BOARD_MEMS_RAMP_DURATION_US < BOARD_MEMS_LINE_DEADLINE_US &&
    BOARD_MEMS_LINE_DEADLINE_US < (BOARD_MEMS_SLOW_TEST ?
        3800U * BOARD_SOS_PER_SLOT - BOARD_SOS_BLANK_US : BOARD_SOS_BLANK_US),
    "Complete motion before the next Y slot can be armed");

static void stop_line_move(void)
{
    TIM7->CR1 &= ~TIM_CR1_CEN;
    TIM7->DIER &= ~TIM_DIER_UIE;
    TIM7->SR = 0U;
    line_moving = false;
}
/* Pin gating uses fast register writes. Fail compilation if the IOC pins change. */
_Static_assert(GECKO_REF_Pin == GPIO_PIN_8 && B_TRIGGER_Pin == GPIO_PIN_1 &&
    SOS_IN_Pin == GPIO_PIN_0 && MEMS_DAC_CS_Pin == GPIO_PIN_4 &&
    GECKO_ENABLE_Pin == GPIO_PIN_12 && GECKO_POWER_Pin == GPIO_PIN_3 &&
    GECKO_AT_SPEED_Pin == GPIO_PIN_7 &&
    MEMS_ENABLE_Pin == GPIO_PIN_13 && MEMS_PWM_1_Pin == GPIO_PIN_6 &&
    MEMS_PWM_2_Pin == GPIO_PIN_5 && BOARD_FLASH_CS_Pin == GPIO_PIN_11,
    "Update board_g474 pin gating together with the CubeMX pinout");

static void gpio_mode(GPIO_TypeDef *port, uint32_t pin, uint32_t mode,
                      uint32_t af, uint32_t pull)
{
    GPIO_InitTypeDef g = {0};
    g.Pin = pin;
    g.Mode = mode;
    g.Pull = pull;
    g.Speed = GPIO_SPEED_FREQ_HIGH;
    g.Alternate = af;
    HAL_GPIO_Init(port, &g);
}

uint32_t board_now_us(void) { return TIM5->CNT; }
uint32_t board_lock(void) { uint32_t p = __get_PRIMASK(); __disable_irq(); return p; }
void board_unlock(uint32_t p) { __set_PRIMASK(p); }

void board_early_safe_pins(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    gpio_mode(GPIOA, SOS_PIN, GPIO_MODE_INPUT, 0U, GPIO_PULLUP);
    GPIOB->BSRR = GECKO_RUN_PIN | FLASH_CS_PIN;
    gpio_mode(GPIOB, GECKO_RUN_PIN, GPIO_MODE_OUTPUT_OD, 0U, GPIO_NOPULL);
    /* Active-Low relay module: preload OFF before changing PA3 to an output. */
    GPIOA->BSRR = GECKO_POWER_PIN;
    gpio_mode(GPIOA, GECKO_POWER_PIN, GPIO_MODE_OUTPUT_PP, 0U, GPIO_PULLUP);
    gpio_mode(GPIOB, FLASH_CS_PIN, GPIO_MODE_OUTPUT_PP, 0U, GPIO_NOPULL);
    GPIOA->BSRR = DAC_CS_PIN;
    gpio_mode(GPIOA, DAC_CS_PIN | BTRIG_PIN | REF_PIN,
              GPIO_MODE_OUTPUT_PP, 0U, GPIO_NOPULL);
    HAL_GPIO_WritePin(GPIOB, MEMS_ENABLE_PIN,
        BOARD_MEMS_ENABLE_ACTIVE_HIGH ? GPIO_PIN_RESET : GPIO_PIN_SET);
    gpio_mode(GPIOB, MEMS_ENABLE_PIN, GPIO_MODE_OUTPUT_PP, 0U, GPIO_NOPULL);
}

/* Physically override the timer AF with a Low GPIO. CC2E alone may leave Hi-Z. */
static void cancel_pulse(void *unused)
{
    (void)unused;
    GPIOA->BSRR = (uint32_t)BTRIG_PIN << 16U;
    MODIFY_REG(GPIOA->MODER, GPIO_MODER_MODE1, GPIO_MODER_MODE1_0);
}

static void reference_off(void)
{
    TIM1->CR1 &= ~TIM_CR1_CEN;
    TIM1->BDTR &= ~TIM_BDTR_MOE;
    GPIOA->BSRR = (uint32_t)REF_PIN << 16U;
    MODIFY_REG(GPIOA->MODER, GPIO_MODER_MODE8, GPIO_MODER_MODE8_0);
}

bool board_reference_only(bool enable)
{
    uint64_t divisor = ((uint64_t)TIM1->PSC + 1U) * ((uint64_t)TIM1->ARR + 1U);
    if (!enable) { reference_off(); return true; }
    /* Clock/period/duty come from MX_TIM1_Init, rather than a second initializer. */
    if (board_scan_config.pwm_hz != BOARD_GECKO_REF_HZ ||
        board_scan_config.pwm_duty_permille != 500U ||
        divisor * board_scan_config.pwm_hz != BOARD_TIMER_HZ ||
        2U * (uint64_t)TIM1->CCR1 != (uint64_t)TIM1->ARR + 1U) return false;
    TIM1->CNT = 0U;
    TIM1->EGR = TIM_EGR_UG;
    TIM1->SR = 0U;
    TIM1->CCER |= TIM_CCER_CC1E;
    MODIFY_REG(GPIOA->MODER, GPIO_MODER_MODE8, GPIO_MODER_MODE8_1);
    TIM1->BDTR |= TIM_BDTR_MOE;
    TIM1->CR1 |= TIM_CR1_CEN;
    return true;
}

/* CC1E only gates capture, not TI1FP1's slave-controller trigger path. Gate
   both paths while leaving the current counter/output pulse untouched. */
static void sos_gate(void)
{
    TIM2->SMCR &= ~TIM_SMCR_SMS;
    TIM2->CCER &= ~TIM_CCER_CC1E;
    TIM2->DIER &= ~TIM_DIER_CC1IE;
}

static void sos_arm(void)
{
    TIM2->SR = ~(TIM_SR_CC1IF | TIM_SR_CC1OF);
    TIM2->DIER |= TIM_DIER_CC1IE;
    TIM2->CCER |= TIM_CCER_CC1E;
    MODIFY_REG(TIM2->SMCR, TIM_SMCR_SMS, TIM_SLAVEMODE_TRIGGER);
}

/* Start once after board initialization. EN, STOP and scan faults must not
   gate or rephase the driver's continuously running filter clocks. */
static void start_filter_clocks(void)
{
    if (!BOARD_MEMS_DRIVE_PWM_REQUIRED) return;
    TIM3->CNT = 0U;
    TIM3->EGR = TIM_EGR_UG;
    TIM3->SR = 0U;
    MODIFY_REG(GPIOC->MODER, GPIO_MODER_MODE6, GPIO_MODER_MODE6_1);
    MODIFY_REG(GPIOB->MODER, GPIO_MODER_MODE5, GPIO_MODER_MODE5_1);
    TIM3->CCER |= TIM_CCER_CC1E | TIM_CCER_CC2E;
    TIM3->CR1 |= TIM_CR1_CEN;
}

static void mems_enable(void *unused, bool enable)
{
    (void)unused;
    if (enable) {
        HAL_GPIO_WritePin(GPIOB, MEMS_ENABLE_PIN,
            BOARD_MEMS_ENABLE_ACTIVE_HIGH ? GPIO_PIN_SET : GPIO_PIN_RESET);
    } else {
        stop_line_move();
        sos_gate();
        sos_receiving = false;
        sos_blanked = false;
        TIM2->SR = ~(TIM_SR_CC1IF | TIM_SR_CC1OF);
        HAL_GPIO_WritePin(GPIOB, MEMS_ENABLE_PIN,
            BOARD_MEMS_ENABLE_ACTIVE_HIGH ? GPIO_PIN_RESET : GPIO_PIN_SET);
    }
}

static void sos_enable(void *unused, bool enable)
{
    (void)unused;
    sos_gate();
    if (!enable) stop_line_move();
    sos_receiving = enable;
    sos_blanked = false;
    TIM2->SR = ~(TIM_SR_CC1IF | TIM_SR_CC1OF);
    if (enable) sos_arm();
}

static bool wait_spi(uint32_t flag, bool set, uint32_t started)
{
    while (((SPI1->SR & flag) != 0U) != set) {
        if ((uint32_t)(board_now_us() - started) >= SPI_TIMEOUT_US) return false;
    }
    return true;
}

static bool spi_word(uint32_t word)
{
    const uint8_t bytes[3] = { (uint8_t)(word >> 16U), (uint8_t)(word >> 8U), (uint8_t)word };
    uint32_t start = board_now_us();
    uint32_t status;
    /* This DMA channel is owned exclusively here after CubeMX/HAL setup.
       No DMA IRQ or HAL tick timeout is needed from scan IRQ/locked contexts.
       G474 has no native 24-bit SPI frame: one DMA buffer supplies 8+8+8 bits
       with NSS pulse insertion disabled and SYNC held Low for the whole word. */
    SPI1->CR2 &= ~SPI_CR2_TXDMAEN;
    DMA1_Channel1->CCR &= ~DMA_CCR_EN;
    DMA1->IFCR = DMA_IFCR_CGIF1;
    DMA1_Channel1->CPAR = (uint32_t)&SPI1->DR;
    DMA1_Channel1->CMAR = (uint32_t)bytes;
    DMA1_Channel1->CNDTR = sizeof(bytes);
    __DMB();
    GPIOA->BSRR = (uint32_t)DAC_CS_PIN << 16U;
    DMA1_Channel1->CCR |= DMA_CCR_EN;
    SPI1->CR2 |= SPI_CR2_TXDMAEN;
    for (;;) {
        status = DMA1->ISR;
        if ((status & DMA_ISR_TEIF1) != 0U) goto failure;
        if ((status & DMA_ISR_TCIF1) != 0U) break;
        if ((uint32_t)(board_now_us() - start) >= SPI_TIMEOUT_US) goto failure;
    }
    SPI1->CR2 &= ~SPI_CR2_TXDMAEN;
    DMA1_Channel1->CCR &= ~DMA_CCR_EN;
    DMA1->IFCR = DMA_IFCR_CGIF1;
    __DSB();
    /* DMA TC means the bytes reached SPI, not that the final clock happened.
       TXE is only a FIFO threshold; wait for FIFO empty and then wire idle. */
    if (DMA1_Channel1->CNDTR != 0U ||
        !wait_spi(SPI_SR_FTLVL, false, start) || !wait_spi(SPI_SR_BSY, false, start))
        goto failure;
    GPIOA->BSRR = DAC_CS_PIN;
    start = board_now_us();
    while ((uint32_t)(board_now_us() - start) < 1U) { /* DAC SYNC high gap */ }
    return true;
failure:
    SPI1->CR2 &= ~SPI_CR2_TXDMAEN;
    DMA1_Channel1->CCR &= ~DMA_CCR_EN;
    DMA1->IFCR = DMA_IFCR_CGIF1;
    __DSB();
    GPIOA->BSRR = DAC_CS_PIN;
    SPI1->CR1 &= ~SPI_CR1_SPE;
    return false;
}

static bool write_tuple(const y_dac_row_t *r)
{
    bool ok;
    last_tuple_valid = false;
    /* Same AD5664 protocol as existing H750: write A/B/C, D commits all. */
    ok = spi_word(r->a) && spi_word((1U << 16U) | r->b) &&
           spi_word((2U << 16U) | r->c) &&
           spi_word((2U << 19U) | (3U << 16U) | r->d);
    if (ok) { last_tuple = *r; last_tuple_valid = true; }
    return ok;
}

static bool spi_init(void)
{
    __HAL_SPI_DISABLE(&hspi1);
    __HAL_RCC_SPI1_FORCE_RESET();
    __HAL_RCC_SPI1_RELEASE_RESET();
    if (HAL_SPI_Init(&hspi1) != HAL_OK) return false;
    SPI_1LINE_TX(&hspi1);
    __HAL_SPI_ENABLE(&hspi1);
    return true;
}

static bool init_mems(void *unused)
{
    (void)unused;
    if (controller == NULL || !board_profile_valid(&controller->config)) return false;
    if (!spi_init()) return false;
    last_tuple_valid = false;
    if (!spi_word(0x280001U) || !spi_word(0x380001U) || !spi_word(0x20000FU) ||
        !spi_word(0x300000U) || !write_tuple(&board_bias)) return false;
    /* No polygon outputs are enabled by DAC initialization. */
    TIM2->CR1 &= ~TIM_CR1_CEN;
    TIM2->CNT = 0U;
    TIM2->SR = 0U;
    return true;
}

static bool motor(void *unused, bool enable)
{
    GPIOB->BSRR = GECKO_RUN_PIN; /* OD released = disable */
    if (!enable) { reference_off(); return true; }
    if (!init_mems(unused)) return false;
    if (!board_reference_only(true)) return false;
    GPIOB->BSRR = (uint32_t)GECKO_RUN_PIN << 16U;
    return true;
}

static void power(void *unused, bool enable)
{
    (void)unused;
    bool high = enable == (BOARD_GECKO_POWER_ACTIVE_HIGH != 0);
    HAL_GPIO_WritePin(GPIOA, GECKO_POWER_PIN, high ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static bool write_y(void *unused, uint16_t row, bool flyback)
{
    uint32_t started;
    (void)unused;
    if (row >= board_y_row_count || !last_tuple_valid || line_moving) return false;
    if (!(flyback ? BOARD_MEMS_FLYBACK_RAMP_ENABLED : BOARD_MEMS_LINE_RAMP_ENABLED)) {
        /* One complete A/B/C/D transaction; D latches the four outputs together.
           B-trigger remains independently timed from the pre-armed SOS timer. */
        stop_line_move();
        line_step = 0U;
        started = board_now_us();
        return write_tuple(&board_y_rows[row]) &&
            (uint32_t)(board_now_us() - started) <= board_scan_config.dac_write_budget_us;
    }
    line_start = last_tuple;
    line_end = board_y_rows[row];
    line_step = 0U;
    line_started_us = board_now_us();
    line_moving = true;
    TIM7->CR1 &= ~TIM_CR1_CEN;
    TIM7->ARR = BOARD_MEMS_RAMP_TICK_US - 1U;
    TIM7->CNT = 0U;
    TIM7->EGR = TIM_EGR_UG;
    TIM7->SR = 0U;
    TIM7->DIER |= TIM_DIER_UIE;
    TIM7->CR1 |= TIM_CR1_CEN;
    return true;
}

void board_line_move_irq(void)
{
    y_dac_row_t next;
    uint32_t started;
    if ((TIM7->SR & TIM_SR_UIF) == 0U) return;
    TIM7->SR = ~TIM_SR_UIF;
    if (!line_moving) return;
    if (controller == NULL || controller->state != SCAN_RUNNING) { stop_line_move(); return; }
    started = board_now_us();
    if ((uint32_t)(started - line_started_us) > BOARD_MEMS_LINE_DEADLINE_US) {
        stop_line_move();
        scan_fail(controller, SCAN_MEMS_MOVE_DEADLINE, started);
        return;
    }
    ++line_step;
    if (!board_mems_interpolate(&next, &line_start, &line_end, line_step, BOARD_MEMS_LINE_STEPS) ||
        !write_tuple(&next) ||
        (uint32_t)(board_now_us() - started) > board_scan_config.dac_write_budget_us) {
        stop_line_move();
        scan_fail(controller, SCAN_DAC_FAILURE, board_now_us());
        return;
    }
    if (line_step == BOARD_MEMS_LINE_STEPS) stop_line_move();
}

static bool write_bias(void *unused)
{
    uint32_t started = board_now_us();
    (void)unused;
    return write_tuple(&board_bias) &&
        (uint32_t)(board_now_us() - started) <= board_scan_config.dac_write_budget_us;
}

static bool move_mems(void *unused, uint16_t step, uint16_t steps, bool to_start)
{
    y_dac_row_t next;
    uint32_t started = board_now_us();
    (void)unused;
    if (!last_tuple_valid || line_moving) return false;
    if (step == 0U) {
        motion_start = last_tuple;
        motion_end = to_start ? board_y_rows[0] : board_bias;
        motion_to_start = to_start;
        return board_mems_interpolate(&next, &motion_start, &motion_end, 0U, steps);
    }
    if (to_start != motion_to_start ||
        !board_mems_interpolate(&next, &motion_start, &motion_end, step, steps)) return false;
    return write_tuple(&next) &&
        (uint32_t)(board_now_us() - started) <= board_scan_config.dac_write_budget_us;
}

static bool prepare_pulse(void *unused, uint32_t delay, uint32_t width, bool emit)
{
    (void)unused;
    if ((TIM2->CR1 & TIM_CR1_CEN) != 0U || (TIM2->CCER & TIM_CCER_CC1E) != 0U ||
        (TIM2->SMCR & TIM_SMCR_SMS) != 0U || (line_moving && emit) || delay == 0U || width == 0U)
        return false;
    cancel_pulse(NULL);
    /* Only a stopped, gated timer is reset. The next SOS remains the physical
       time origin, including DELAY 1; no GPIO switch or compare write in-flight. */
    TIM2->ARR = delay + width - 1U;
    TIM2->CCR2 = delay;
    TIM2->CNT = 0U;
    TIM2->EGR = TIM_EGR_UG;
    TIM2->SR = 0U;
    if (emit) MODIFY_REG(GPIOA->MODER, GPIO_MODER_MODE1, GPIO_MODER_MODE1_1);
    return true;
}

scan_port_t board_scan_port(void)
{
    scan_port_t p = { NULL, motor, mems_enable, write_y, prepare_pulse, cancel_pulse, power,
                     sos_enable, write_bias, move_mems, init_mems };
    return p;
}

bool board_at_speed(void)
{
    bool high = (GPIOB->IDR & AT_SPEED_PIN) != 0U;
    return BOARD_GECKO_AT_SPEED_ACTIVE_HIGH ? high : !high;
}

bool board_init(scan_controller_t *scan)
{
    /* MX_* owns clocks, GPIO AF, timer modes, SPI, UART and watchdog setup. */
    if (HAL_RCC_GetHCLKFreq() != BOARD_TIMER_HZ ||
        HAL_RCC_GetPCLK1Freq() != BOARD_TIMER_HZ ||
        HAL_RCC_GetPCLK2Freq() != BOARD_TIMER_HZ ||
        HAL_RCCEx_GetPeriphCLKFreq(RCC_PERIPHCLK_USART1) != BOARD_TIMER_HZ ||
        TIM5->PSC != 143U || TIM5->ARR != UINT32_MAX ||
        TIM6->PSC != 143U || TIM6->ARR != 999U ||
        TIM7->PSC != 143U || TIM7->ARR != BOARD_MEMS_LINE_STEP_US - 1U ||
        /* Preserve the legacy filter frequency; both FCLK inputs need 50% duty. */
        TIM3->PSC != 0U || TIM3->ARR != 7799U ||
        2U * (uint64_t)TIM3->CCR1 != (uint64_t)TIM3->ARR + 1U ||
        2U * (uint64_t)TIM3->CCR2 != (uint64_t)TIM3->ARR + 1U ||
        TIM2->PSC != 143U || (TIM2->CR1 & TIM_CR1_OPM) == 0U ||
        (TIM2->CCMR1 & TIM_CCMR1_CC1S) != TIM_CCMR1_CC1S_0 ||
        (TIM2->CCMR1 & (TIM_CCMR1_CC2S | TIM_CCMR1_IC1PSC)) != 0U ||
        (TIM2->CCMR1 & TIM_CCMR1_IC1F) != (BOARD_SOS_INPUT_FILTER << TIM_CCMR1_IC1F_Pos) ||
        (uint64_t)BOARD_SOS_BLANK_US + BOARD_SUPERVISOR_PERIOD_US +
            board_scan_config.irq_guard_us >= board_scan_config.sos_period_min_us ||
        (GPIOA->MODER & GPIO_MODER_MODE0) != GPIO_MODER_MODE0_1 ||
        (GPIOA->AFR[0] & GPIO_AFRL_AFSEL0) != GPIO_AF1_TIM2 ||
        (TIM2->SMCR & (TIM_SMCR_SMS | TIM_SMCR_TS)) !=
            (TIM_SMCR_SMS_1 | TIM_SMCR_SMS_2 | TIM_SMCR_TS_0 | TIM_SMCR_TS_2) ||
        ((TIM2->CCER & TIM_CCER_CC1P) != 0U) != (BOARD_SOS_FALLING_EDGE != 0) ||
        hspi1.Init.Direction != SPI_DIRECTION_1LINE ||
        hspi1.Init.Mode != SPI_MODE_MASTER ||
        hspi1.Init.DataSize != SPI_DATASIZE_8BIT ||
        hspi1.Init.FirstBit != SPI_FIRSTBIT_MSB ||
        hspi1.Init.CLKPolarity != SPI_POLARITY_LOW ||
        hspi1.Init.CLKPhase != SPI_PHASE_1EDGE ||
        hspi1.Init.BaudRatePrescaler != SPI_BAUDRATEPRESCALER_16 ||
        hspi1.Init.NSSPMode != SPI_NSS_PULSE_DISABLE ||
        hspi1.hdmatx == NULL || hspi1.hdmatx->Instance != DMA1_Channel1 ||
        (DMA1_Channel1->CCR & (DMA_CCR_DIR | DMA_CCR_PINC | DMA_CCR_MINC |
            DMA_CCR_PSIZE | DMA_CCR_MSIZE | DMA_CCR_CIRC | DMA_CCR_PL |
            DMA_CCR_MEM2MEM | DMA_CCR_TCIE | DMA_CCR_HTIE | DMA_CCR_TEIE)) !=
            (DMA_CCR_DIR | DMA_CCR_MINC | DMA_CCR_PL) ||
        (DMAMUX1_Channel0->CCR & DMAMUX_CxCR_DMAREQ_ID) != DMA_REQUEST_SPI1_TX ||
        GECKO_REF_GPIO_Port != GPIOA || B_TRIGGER_GPIO_Port != GPIOA ||
        SOS_IN_GPIO_Port != GPIOA || MEMS_DAC_CS_GPIO_Port != GPIOA ||
        GECKO_ENABLE_GPIO_Port != GPIOB || GECKO_POWER_GPIO_Port != GPIOA ||
        (GPIOA->MODER & GPIO_MODER_MODE3) != GPIO_MODER_MODE3_0 ||
        (GPIOA->OTYPER & GECKO_POWER_PIN) != 0U ||
        (GPIOA->PUPDR & GPIO_PUPDR_PUPD3) != GPIO_PUPDR_PUPD3_0 ||
        (GPIOA->ODR & GECKO_POWER_PIN) == 0U ||
        BOARD_GECKO_POWER_ACTIVE_HIGH != 0 ||
        GECKO_AT_SPEED_GPIO_Port != GPIOB ||
        MEMS_ENABLE_GPIO_Port != GPIOB || MEMS_PWM_1_GPIO_Port != GPIOC ||
        MEMS_PWM_2_GPIO_Port != GPIOB || BOARD_FLASH_CS_GPIO_Port != GPIOB)
        return false;
    reference_off();
    stop_line_move();
    mems_enable(NULL, false);
    cancel_pulse(NULL);
    HAL_RCC_EnableCSS();
    TIM5->CNT = 0U;
    if (HAL_TIM_Base_Start(&htim5) != HAL_OK) return false;
    /* PWM_ConfigChannel enables compare preload. Runtime delay must take effect
       on the current SOS-started line, so CCR2 writes must be immediate. */
    TIM2->CCMR1 &= ~TIM_CCMR1_OC2PE;
    TIM2->CR1 = (TIM2->CR1 & ~TIM_CR1_CEN) | TIM_CR1_URS;
    TIM2->CNT = 0U;
    TIM2->ARR = board_scan_config.delay_us + board_scan_config.trigger_width_us - 1U;
    TIM2->CCR2 = board_scan_config.delay_us;
    TIM2->EGR = TIM_EGR_UG;
    TIM2->SR = 0U;
    /* Arm SOS only after MEMS bias/start motion and settling have completed. */
    TIM2->CCER |= TIM_CCER_CC2E;
    TIM2->DIER = TIM_DIER_UIE;
    controller = scan;
    TIM6->CR1 |= TIM_CR1_URS;
    TIM6->SR = 0U;
    if (HAL_TIM_Base_Start_IT(&htim6) != HAL_OK) return false;
    start_filter_clocks();
    return true;
}

void board_watchdog_refresh(void) { (void)HAL_IWDG_Refresh(&hiwdg); }

static void rearm_sos_if_ready(uint32_t now)
{
    if (controller != NULL && sos_receiving && sos_blanked &&
        (uint32_t)(now - sos_blank_started_us) >= BOARD_SOS_BLANK_US &&
        (TIM2->CR1 & TIM_CR1_CEN) == 0U && (TIM2->SR & TIM_SR_UIF) == 0U &&
        !controller->pending_pulse && scan_prepare_next_sos(controller, now)) {
        sos_blanked = false;
        sos_arm();
    }
}

void board_sos_irq(void)
{
    uint32_t status = TIM2->SR;
    uint32_t now;
    bool new_sos = sos_receiving && !sos_blanked &&
        (status & (TIM_SR_CC1IF | TIM_SR_CC1OF)) != 0U;
    if (new_sos) {
        /* Close before DAC work or flag acknowledgement. Include overcapture
           arriving between the initial SR read and closing the input paths. */
        sos_gate();
        status |= TIM2->SR & TIM_SR_CC1OF;
    }
    now = board_now_us();
    if (controller == NULL) { TIM2->SR = 0U; return; }
    if (new_sos && (status & TIM_SR_CC1OF) != 0U) {
        TIM2->SR = ~(TIM_SR_CC1OF | TIM_SR_CC1IF | TIM_SR_UIF);
        scan_fail(controller, SCAN_CAPTURE_OVERRUN, now);
        return;
    }
    if ((status & (TIM_SR_CC1IF | TIM_SR_CC1OF)) != 0U)
        TIM2->SR = ~(TIM_SR_CC1IF | TIM_SR_CC1OF);
    if (new_sos) {
        sos_blank_started_us = now;
        sos_blanked = true;
        scan_on_at_speed(controller, now, board_at_speed());
        scan_on_sos(controller, now);
    }
    /* DELAY 1 can finish before IRQ entry or during DAC writes. Process the SOS
       first, then the current UIF, rather than losing its line completion. */
    if ((TIM2->SR & TIM_SR_UIF) != 0U) {
        TIM2->SR = ~TIM_SR_UIF;
        scan_on_pulse_complete(controller);
    }
    rearm_sos_if_ready(board_now_us());
}

void board_at_speed_irq(void)
{
    if (__HAL_GPIO_EXTI_GET_IT(AT_SPEED_PIN) != 0U) {
        __HAL_GPIO_EXTI_CLEAR_IT(AT_SPEED_PIN);
        if (controller != NULL)
            scan_on_at_speed(controller, board_now_us(), board_at_speed());
    }
}

void board_supervisor_irq(void)
{
    if ((TIM6->SR & TIM_SR_UIF) != 0U) {
        uint32_t now = board_now_us();
        TIM6->SR = ~TIM_SR_UIF;
        if (controller != NULL && line_moving &&
            (uint32_t)(now - line_started_us) > BOARD_MEMS_LINE_DEADLINE_US) {
            stop_line_move();
            scan_fail(controller, SCAN_MEMS_MOVE_DEADLINE, now);
        }
        if (controller != NULL) {
            scan_poll(controller, now, board_at_speed());
            scan_on_mems_tick(controller, board_now_us());
        }
        rearm_sos_if_ready(board_now_us());
    }
}

void board_emergency_off(void)
{
    __disable_irq();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    /* Never leave SOS connected to an accidentally enabled timer output. */
    stop_line_move();
    gpio_mode(GPIOA, SOS_PIN, GPIO_MODE_INPUT, 0U, GPIO_PULLUP);
    GPIOB->BSRR = GECKO_RUN_PIN;
    gpio_mode(GPIOB, GECKO_RUN_PIN, GPIO_MODE_OUTPUT_OD, 0U, GPIO_NOPULL);
    HAL_GPIO_WritePin(GPIOB, MEMS_ENABLE_PIN,
        BOARD_MEMS_ENABLE_ACTIVE_HIGH ? GPIO_PIN_RESET : GPIO_PIN_SET);
    gpio_mode(GPIOB, MEMS_ENABLE_PIN, GPIO_MODE_OUTPUT_PP, 0U, GPIO_NOPULL);
    if ((RCC->AHB1ENR & RCC_AHB1ENR_DMA1EN) != 0U) {
        SPI1->CR2 &= ~SPI_CR2_TXDMAEN;
        DMA1_Channel1->CCR &= ~DMA_CCR_EN;
        DMA1->IFCR = DMA_IFCR_CGIF1;
        __DSB();
    }
    SPI1->CR1 &= ~SPI_CR1_SPE;
    GPIOA->BSRR = DAC_CS_PIN;
    cancel_pulse(NULL);
    GPIOA->BSRR = (uint32_t)REF_PIN << 16U;
    MODIFY_REG(GPIOA->MODER, GPIO_MODER_MODE8, GPIO_MODER_MODE8_0);
    /* Keep an already running FCLK on both pins even with MEMS EN disabled.
       A clock failure or hardware reset can still interrupt/change it. */
    /* Fatal handlers cannot use TIM6/SysTick. Release ENABLE first, then wait
       with the CPU cycle counter before raising the active-Low supply command.
       CSS switches to 16 MHz HSI; SystemCoreClock may still describe the PLL. */
    if (controller != NULL && controller->power_on) {
        uint32_t hz = (RCC->CFGR & RCC_CFGR_SWS) == RCC_CFGR_SWS_HSI ?
            HSI_VALUE : SystemCoreClock;
        uint32_t ticks = (hz / 1000000U) * BOARD_GECKO_DISABLE_HOLD_US;
        uint32_t start;
        if (hiwdg.Instance == IWDG) (void)HAL_IWDG_Refresh(&hiwdg);
        CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
        DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
        start = DWT->CYCCNT;
        while ((uint32_t)(DWT->CYCCNT - start) < ticks) {}
    }
    power(NULL, false);
    gpio_mode(GPIOA, GECKO_POWER_PIN, GPIO_MODE_OUTPUT_PP, 0U, GPIO_PULLUP);
}
