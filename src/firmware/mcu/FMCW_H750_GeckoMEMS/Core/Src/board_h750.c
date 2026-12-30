#include "board_h750.h"
#include "board_profile.h"
#include "main.h"
#include "spi24_tx.h"
#include "firmware_app.h"
#include "trigger_pa9.h"
extern SPI_HandleTypeDef hspi1;

/* GECKO pin 4: open/high = disabled, Low = enabled. */
#define GECKO_RUN_PIN GPIO_PIN_12
#define GECKO_POWER_PIN GPIO_PIN_9
#define MEMS_ENABLE_PIN GPIO_PIN_11
#define AT_SPEED_PIN GPIO_PIN_8
#define DAC_CS_PIN GPIO_PIN_4
#define SOS_PIN GPIO_PIN_6
#define REF_PIN GPIO_PIN_8
#define SPI_TIMEOUT_US 100U

static scan_controller_t *controller;
static bool sos_receiving;
static bool sos_blanked;
static uint32_t sos_blank_started_us;
static y_dac_row_t last_tuple, motion_start, motion_end;
static bool last_tuple_valid, motion_to_start;
/* The input registers may hold a future row while the DAC outputs still hold
   last_tuple. Only a successful update command advances that committed tuple. */
static y_dac_row_t staged_tuple;
static uint16_t staged_row;
static bool staged_ready;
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
    TIM8->CR1 &= ~TIM_CR1_CEN;
    TIM8->DIER &= ~TIM_DIER_UIE;
    TIM8->SR = 0U;
    line_moving = false;
}
/* Keep the original H750 DAC, enable and waveform marker pins. */
_Static_assert(CS_Pin == GPIO_PIN_4 && Enable_Pin == GPIO_PIN_11 &&
    M_Btrig_Pin == GPIO_PIN_9, "H750 legacy pin mapping changed");
_Static_assert(BOARD_GECKO_POWER_ACTIVE_HIGH == 0 && BOARD_MEMS_ENABLE_ACTIVE_HIGH == 1,
    "This H750 wiring requires an active-low relay and active-high MEMS enable");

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
    GPIOB->BSRR = GECKO_RUN_PIN | GECKO_POWER_PIN;
    gpio_mode(GPIOB, GECKO_RUN_PIN, GPIO_MODE_OUTPUT_OD, 0U, GPIO_NOPULL);
    gpio_mode(GPIOB, GECKO_POWER_PIN, GPIO_MODE_OUTPUT_PP, 0U, GPIO_PULLUP);
    GPIOA->BSRR = DAC_CS_PIN | ((uint32_t)(MEMS_ENABLE_PIN | REF_PIN | M_Btrig_Pin) << 16U);
    gpio_mode(GPIOA, DAC_CS_PIN | MEMS_ENABLE_PIN | REF_PIN | M_Btrig_Pin,
              GPIO_MODE_OUTPUT_PP, 0U, GPIO_NOPULL);
    gpio_mode(GPIOB, SOS_PIN, GPIO_MODE_INPUT, 0U, GPIO_PULLUP);
}

static void cancel_pulse(void *unused)
{
    (void)unused;
    TriggerPA9_Cancel();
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
    /* CubeMX owns the initial clock, period, duty and alternate function. */
    if (board_scan_config.pwm_hz != BOARD_GECKO_REF_HZ ||
        board_scan_config.pwm_duty_permille != 500U ||
        (GPIOA->AFR[1] & 0xFU) != GPIO_AF1_TIM1 ||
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
    TIM4->SMCR &= ~TIM_SMCR_SMS;
    TIM4->CCER &= ~TIM_CCER_CC1E;
    TIM4->DIER &= ~TIM_DIER_CC1IE;
}

static void sos_arm(void)
{
    TIM4->SR = ~(TIM_SR_CC1IF | TIM_SR_CC1OF);
    TIM4->DIER |= TIM_DIER_CC1IE;
    TIM4->CCER |= TIM_CCER_CC1E;
    MODIFY_REG(TIM4->SMCR, TIM_SMCR_SMS, TIM_SLAVEMODE_TRIGGER);
}

static void mems_enable(void *unused, bool enable)
{
    (void)unused;
    if (enable) {
        HAL_GPIO_WritePin(GPIOA, MEMS_ENABLE_PIN,
            BOARD_MEMS_ENABLE_ACTIVE_HIGH ? GPIO_PIN_SET : GPIO_PIN_RESET);
    } else {
        staged_ready = false;
        stop_line_move();
        sos_gate();
        sos_receiving = false;
        sos_blanked = false;
        TIM4->SR = ~(TIM_SR_CC1IF | TIM_SR_CC1OF);
        HAL_GPIO_WritePin(GPIOA, MEMS_ENABLE_PIN,
            BOARD_MEMS_ENABLE_ACTIVE_HIGH ? GPIO_PIN_RESET : GPIO_PIN_SET);
    }
}

static void sos_enable(void *unused, bool enable)
{
    (void)unused;
    sos_gate();
    staged_ready = false;
    if (!enable) stop_line_move();
    sos_receiving = enable;
    sos_blanked = false;
    TIM4->SR = ~(TIM_SR_CC1IF | TIM_SR_CC1OF);
    if (enable) sos_arm();
}

static bool spi_word(uint32_t word)
{
    uint32_t started;
    if (!SPI24_SendWord_Reg(word)) return false;
    /* Preserve the F411 port's explicit SYNC-high interval in Gecko mode. */
    started = board_now_us();
    while ((uint32_t)(board_now_us() - started) < 1U) {}
    return true;
}

static bool write_tuple(const y_dac_row_t *r)
{
    bool ok;
    staged_ready = false;
    last_tuple_valid = false;
    /* Same AD5664 protocol as existing H750: write A/B/C, D commits all. */
    ok = spi_word(r->a) && spi_word((1U << 16U) | r->b) &&
           spi_word((2U << 16U) | r->c) &&
           spi_word((2U << 19U) | (3U << 16U) | r->d);
    if (ok) { last_tuple = *r; last_tuple_valid = true; }
    return ok;
}

static bool use_sos_commit(void)
{
    /* Internal diagnostic ticks and the optional slow/ramped line profile
       retain their immediate tuple writes, with no external SOS to commit. */
    return !BOARD_MEMS_SLOW_TEST && !BOARD_MEMS_LINE_RAMP_ENABLED &&
        controller != NULL && !controller->mems_only;
}

/* Called with capture gated, no motion in progress and IRQs serialized. Four
   command-000 writes affect input registers only (LDAC mask remains 0000). */
static bool preload_y(uint16_t row)
{
    const y_dac_row_t *r;
    uint32_t started;
    staged_ready = false;
    if (row >= board_y_row_count || !last_tuple_valid || line_moving) return false;
    r = &board_y_rows[row];
    started = board_now_us();
    if (!spi_word(r->a) || !spi_word((1U << 16U) | r->b) ||
        !spi_word((2U << 16U) | r->c) || !spi_word((3U << 16U) | r->d) ||
        (uint32_t)(board_now_us() - started) > board_scan_config.dac_write_budget_us)
        return false;
    staged_tuple = *r;
    staged_row = row;
    staged_ready = true;
    return true;
}

static bool commit_y(uint16_t row)
{
    if (!staged_ready || staged_row != row) return false;
    staged_ready = false;
    /* Command 001 + address 111 updates all four outputs from their input
       registers on the 24th falling SCLK edge. No row data is sent here. */
    last_tuple_valid = false;
    if (!spi_word(0x0F0000U)) return false;
    last_tuple = staged_tuple;
    last_tuple_valid = true;
    return true;
}

static bool spi_init(void)
{
    __HAL_SPI_DISABLE(&hspi1);
    __HAL_RCC_SPI1_FORCE_RESET();
    __HAL_RCC_SPI1_RELEASE_RESET();
    if (HAL_SPI_Init(&hspi1) != HAL_OK) return false;
    SPI24_Init(&hspi1);
    return true;
}

static bool init_mems(void *unused)
{
    (void)unused;
    staged_ready = false;
    if (controller == NULL || !board_profile_valid(&controller->config)) return false;
    if (!spi_init()) return false;
    last_tuple_valid = false;
    if (!spi_word(0x280001U) || !spi_word(0x380001U) || !spi_word(0x20000FU) ||
        !spi_word(0x300000U) || !write_tuple(&board_bias)) return false;
    /* No polygon outputs are enabled by DAC initialization. */
    TIM4->CR1 &= ~TIM_CR1_CEN;
    TIM4->CNT = 0U;
    TIM4->SR = 0U;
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
    HAL_GPIO_WritePin(GPIOB, GECKO_POWER_PIN, high ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static bool write_y(void *unused, uint16_t row, bool flyback)
{
    uint32_t started;
    (void)unused;
    if (row >= board_y_row_count || !last_tuple_valid || line_moving) return false;
    if (flyback) {
        /* Finish the old frame before changing its row table. Ramp from the
           last actual old-row tuple to row zero of the newly requested range. */
        staged_ready = false;
        if (!board_profile_apply_pending()) return false;
    }
    if (!flyback && use_sos_commit()) {
        started = board_now_us();
        return commit_y(row) &&
            (uint32_t)(board_now_us() - started) <= board_scan_config.dac_write_budget_us;
    }
    if (!(flyback ? BOARD_MEMS_FLYBACK_RAMP_ENABLED : BOARD_MEMS_LINE_RAMP_ENABLED)) {
        /* One complete A/B/C/D transaction; D latches the four outputs together.
           PA9 B-trigger is independently timed by pre-armed TIM4 DMA requests. */
        stop_line_move();
        line_step = 0U;
        started = board_now_us();
        return write_tuple(&board_y_rows[row]) &&
            (uint32_t)(board_now_us() - started) <= board_scan_config.dac_write_budget_us;
    }
    /* Flyback/interpolation owns the input registers until its final update. */
    staged_ready = false;
    line_start = last_tuple;
    line_end = board_y_rows[row];
    line_step = 0U;
    line_started_us = board_now_us();
    line_moving = true;
    TIM8->CR1 &= ~TIM_CR1_CEN;
    TIM8->ARR = BOARD_MEMS_RAMP_TICK_US - 1U;
    TIM8->CNT = 0U;
    TIM8->EGR = TIM_EGR_UG;
    TIM8->SR = 0U;
    TIM8->DIER |= TIM_DIER_UIE;
    TIM8->CR1 |= TIM_CR1_CEN;
    return true;
}

void board_line_move_irq(void)
{
    y_dac_row_t next;
    uint32_t started;
    if ((TIM8->SR & TIM_SR_UIF) == 0U) return;
    TIM8->SR = ~TIM_SR_UIF;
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
    if ((TIM4->CR1 & TIM_CR1_CEN) != 0U || (TIM4->CCER & TIM_CCER_CC1E) != 0U ||
        (TIM4->SMCR & TIM_SMCR_SMS) != 0U || (line_moving && emit) || delay == 0U || width == 0U)
        return false;
    cancel_pulse(NULL);
    /* Only a stopped, gated timer is reset. The next SOS remains the physical
       time origin, including DELAY 1. UG happens with both DMA requests gated. */
    TIM4->ARR = delay + width - 1U;
    TIM4->CCR2 = delay;
    TIM4->CNT = 0U;
    TIM4->EGR = TIM_EGR_UG;
    TIM4->SR = 0U;
    return !emit || TriggerPA9_Prepare();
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
    /* .ioc / MX_*_Init own all initial peripheral settings. Validate the
       generated configuration rather than silently replacing it here. */
    if (scan == NULL || HAL_RCC_GetHCLKFreq() != BOARD_TIMER_HZ ||
        2U * HAL_RCC_GetPCLK1Freq() != BOARD_TIMER_HZ ||
        2U * HAL_RCC_GetPCLK2Freq() != BOARD_TIMER_HZ) return false;
    if (TIM1->PSC != 3U || TIM1->ARR != 39999U || TIM1->CCR1 != 20000U ||
        (TIM1->CCMR1 & TIM_CCMR1_OC1M) != TIM_OCMODE_PWM1 ||
        TIM4->PSC != 239U || TIM4->ARR != 509U || TIM4->CCR2 != 500U ||
        (TIM4->CCMR1 & TIM_CCMR1_CC1S) != TIM_CCMR1_CC1S_0 ||
        (TIM4->CCMR1 & TIM_CCMR1_IC1F) != (BOARD_SOS_INPUT_FILTER << TIM_CCMR1_IC1F_Pos) ||
        (TIM4->CCMR1 & TIM_CCMR1_OC2M) != TIM_OCMODE_TIMING ||
        (TIM4->CCER & (TIM_CCER_CC1P | TIM_CCER_CC1NP)) != TIM_CCER_CC1P ||
        (TIM4->SMCR & TIM_SMCR_TS) != TIM_TS_TI1FP1 ||
        (TIM4->CR1 & TIM_CR1_OPM) == 0U ||
        TIM5->PSC != 239U || TIM5->ARR != UINT32_MAX ||
        TIM7->PSC != 239U || TIM7->ARR != 999U ||
        TIM8->PSC != 239U || TIM8->ARR != BOARD_MEMS_LINE_STEP_US - 1U)
        return false;
    /* OUTPUT mode ignores HAL's Alternate argument. These AFR fields must
       already have been programmed by generated AF-mode GPIO initialization. */
    if ((GPIOA->AFR[1] & 0xFU) != GPIO_AF1_TIM1 ||
        ((GPIOB->AFR[0] >> 24U) & 0xFU) != GPIO_AF2_TIM4 ||
        (GPIOB->OTYPER & GECKO_RUN_PIN) == 0U ||
        (IWDG1->PR & IWDG_PR_PR) != IWDG_PRESCALER_64 ||
        IWDG1->RLR != 1999U || IWDG1->WINR != 4095U ||
        (RCC->CSR & RCC_CSR_LSIRDY) == 0U) return false;

    controller = scan;
    TIM5->CNT = 0U;
    TIM5->SR = 0U;
    TIM5->CR1 |= TIM_CR1_CEN;
    reference_off();
    stop_line_move();
    mems_enable(NULL, false);
    cancel_pulse(NULL);
    TIM4->CR1 = (TIM4->CR1 & ~TIM_CR1_CEN) | TIM_CR1_OPM | TIM_CR1_URS;
    TIM4->CCER |= TIM_CCER_CC2E;
    TIM4->DIER = TIM_DIER_UIE;
    TIM4->SR = 0U;
    TIM8->CR1 |= TIM_CR1_URS;
    TIM7->CR1 |= TIM_CR1_URS;
    TIM7->CNT = 0U;
    TIM7->SR = 0U;
    TIM7->DIER = TIM_DIER_UIE;
    TIM7->CR1 |= TIM_CR1_CEN;
    board_watchdog_refresh();
    return TriggerPA9_Init();
}

void board_watchdog_refresh(void) { IWDG1->KR = 0xAAAAU; }

static void rearm_sos_if_ready(uint32_t now)
{
    uint32_t lock = board_lock();
    now = board_now_us();
    if (controller != NULL && sos_receiving && sos_blanked &&
        (uint32_t)(now - sos_blank_started_us) >= BOARD_SOS_BLANK_US &&
        (TIM4->CR1 & TIM_CR1_CEN) == 0U && (TIM4->SR & TIM_SR_UIF) == 0U &&
        !controller->pending_pulse && (!use_sos_commit() || !line_moving)) {
        /* slot has advanced only after the preceding B-trigger completed.
           Qualifying SOS events and the blank flyback slot never commit rows. */
        if (use_sos_commit() && controller->state == SCAN_RUNNING &&
            controller->sos_subslot == 0U && controller->slot < controller->config.y_lines &&
            (!staged_ready || staged_row != controller->slot) &&
            !preload_y(controller->slot)) {
            scan_fail(controller, SCAN_DAC_FAILURE, board_now_us());
        } else if (scan_prepare_next_sos(controller, board_now_us())) {
            /* Check the arming deadline after staging, not against stale time. */
            sos_blanked = false;
            sos_arm();
        }
    }
    board_unlock(lock);
}

void board_sos_irq(void)
{
    uint32_t status = TIM4->SR;
    uint32_t now;
    bool new_sos = sos_receiving && !sos_blanked &&
        (status & (TIM_SR_CC1IF | TIM_SR_CC1OF)) != 0U;
    if (new_sos) {
        /* Close before DAC work or flag acknowledgement. Include overcapture
           arriving between the initial SR read and closing the input paths. */
        sos_gate();
        status |= TIM4->SR & TIM_SR_CC1OF;
    }
    now = board_now_us();
    if (controller == NULL) { TIM4->SR = 0U; return; }
    if (new_sos && (status & TIM_SR_CC1OF) != 0U) {
        TIM4->SR = ~(TIM_SR_CC1OF | TIM_SR_CC1IF | TIM_SR_UIF);
        scan_fail(controller, SCAN_CAPTURE_OVERRUN, now);
        return;
    }
    if ((status & (TIM_SR_CC1IF | TIM_SR_CC1OF)) != 0U)
        TIM4->SR = ~(TIM_SR_CC1IF | TIM_SR_CC1OF);
    if (new_sos) {
        sos_blank_started_us = now;
        sos_blanked = true;
        scan_on_at_speed(controller, now, board_at_speed());
        scan_on_sos(controller, now);
    }
    /* DELAY 1 can finish before IRQ entry or during DAC writes. Process the SOS
       first, then the current UIF, rather than losing its line completion. */
    if ((TIM4->SR & TIM_SR_UIF) != 0U) {
        TIM4->SR = ~TIM_SR_UIF;
        if (!TriggerPA9_Complete()) {
            scan_fail(controller, SCAN_TRIGGER_DEADLINE, board_now_us());
            return;
        }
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
    if ((TIM7->SR & TIM_SR_UIF) != 0U) {
        uint32_t now = board_now_us();
        TIM7->SR = ~TIM_SR_UIF;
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

void board_fast_stop_isr(bool gecko)
{
    sos_gate();
    cancel_pulse(NULL);
    reference_off();
    GPIOB->BSRR = GECKO_RUN_PIN;
    if (!gecko) {
        GPIOA->BSRR = (uint32_t)(MEMS_ENABLE_PIN | M_Btrig_Pin) << 16U;
        TIM6->CR1 &= ~TIM_CR1_CEN;
    }
}

void board_emergency_off(void)
{
    uint32_t started, remaining = 50000000U;
    __disable_irq();
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    GPIOA->BSRR = (uint32_t)(MEMS_ENABLE_PIN | M_Btrig_Pin | REF_PIN) << 16U;
    TriggerPA9_Cancel();
    GPIOB->BSRR = GECKO_RUN_PIN;
    gpio_mode(GPIOB, GECKO_RUN_PIN, GPIO_MODE_OUTPUT_OD, 0U, GPIO_NOPULL);
    gpio_mode(GPIOA, MEMS_ENABLE_PIN | M_Btrig_Pin | REF_PIN, GPIO_MODE_OUTPUT_PP, 0U, GPIO_NOPULL);
    SPI1->CR1 &= ~SPI_CR1_SPE;
    GPIOA->BSRR = DAC_CS_PIN;
    if (controller != NULL && controller->power_on) {
        CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
        DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
        started = DWT->CYCCNT;
        while ((uint32_t)(DWT->CYCCNT - started) <
               (SystemCoreClock / 1000000U) * BOARD_GECKO_DISABLE_HOLD_US && --remaining != 0U) {}
    }
    GPIOB->BSRR = GECKO_POWER_PIN;
    gpio_mode(GPIOB, GECKO_POWER_PIN, GPIO_MODE_OUTPUT_PP, 0U, GPIO_PULLUP);
}
