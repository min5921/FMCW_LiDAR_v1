/* Exercise actual board IRQ/gating code with scan_controller on Cortex-M4.
   Include the board unit to attach a test controller without faking clocks or
   UART initialization. Only DAC/motor/supply callbacks are substituted. */
#include "../Core/Src/board_f411.c"

volatile uint32_t sos_blanking_result;
uint32_t SystemCoreClock = 96000000U;
static scan_controller_t test_scan;
static uint32_t writes;
static bool finish_during_write;
static __attribute__((noinline, noclone)) void raise_status(TIM_TypeDef *timer, uint32_t flags);

void Error_Handler(void)
{
    sos_blanking_result |= 0x80000000U;
    __BKPT(0);
    for (;;) {}
}

static bool test_motor(void *context, bool on)
{
    (void)context;
    (void)on;
    return true;
}

static void test_power(void *context, bool on)
{
    (void)context;
    (void)on;
}

static bool test_write(void *context, uint16_t row, bool flyback)
{
    (void)context;
    (void)row;
    if (flyback != !test_scan.pending_pulse) sos_blanking_result |= 524288U;
    writes++;
    /* A measured line keeps the timer AF connected during all DAC work.
       Flyback is forced Low before its row write. */
    if (test_scan.pending_pulse) {
        if ((GPIOA->MODER & GPIO_MODER_MODE1) != GPIO_MODER_MODE1_1)
            sos_blanking_result |= 131072U;
        if (finish_during_write) {
            TIM5->CNT += 20U;
            TIM2->CR1 &= ~TIM_CR1_CEN;
            TIM2->CNT = 0U;
            raise_status(TIM2, TIM_SR_UIF);
            finish_during_write = false;
        }
    } else if ((GPIOA->MODER & GPIO_MODER_MODE1) != GPIO_MODER_MODE1_0) {
        sos_blanking_result |= 262144U;
    }
    return true;
}

static bool test_bias(void *context) { (void)context; return true; }
static bool test_move(void *context, uint16_t step, uint16_t steps, bool to_start)
{ (void)context; (void)step; (void)steps; (void)to_start; return true; }

static bool armed(void)
{
    return (TIM2->CCER & TIM_CCER_CC1E) != 0U &&
        (TIM2->DIER & TIM_DIER_CC1IE) != 0U &&
        (TIM2->SMCR & TIM_SMCR_SMS) == TIM_SLAVEMODE_TRIGGER;
}

static bool gated(void)
{
    return (TIM2->CCER & TIM_CCER_CC1E) == 0U &&
        (TIM2->DIER & TIM_DIER_CC1IE) == 0U &&
        (TIM2->SMCR & TIM_SMCR_SMS) == 0U;
}

static void setup_delay(uint32_t now, uint32_t delay, scan_state_t state, uint16_t slot)
{
    scan_port_t port = { NULL, test_motor, mems_enable, test_write,
                        prepare_pulse, cancel_pulse, test_power, sos_enable, test_bias, test_move, NULL };
    scan_init(&test_scan, &board_scan_config, &port);
    controller = &test_scan;
    board_profile_init();
    last_tuple = board_bias;
    last_tuple_valid = true;
    test_scan.state = state;
    test_scan.slot = slot;
    test_scan.config.delay_us = delay;
    test_scan.config.mems_step_us = test_scan.config.mems_settle_us = 1U;
    test_scan.config.mems_move_steps = 2U;
    test_scan.mems_enabled = true;
    test_scan.mems_phase = MEMS_PHASE_SCANNING;
    test_scan.at_speed = true;
    test_scan.sync_started_us = now;
    writes = 0U;
    finish_during_write = false;
    GPIOB->IDR = 0U; /* Active-Low At Speed asserted. */
    GPIOB->ODR |= DAC_CS_PIN;
    SPI1->SR = SPI_SR_TXE;
    TIM5->CNT = now;
    TIM2->CR1 = TIM_CR1_OPM | TIM_CR1_URS;
    TIM2->CNT = TIM2->SR = 0U;
    TIM2->ARR = 509U;
    TIM2->CCR2 = 500U;
    TIM2->CCER = TIM_CCER_CC2E | TIM_CCER_CC1P;
    TIM2->DIER = TIM_DIER_UIE;
    TIM2->SMCR = TIM_TS_TI1FP1;
    TIM2->CCMR1 = TIM_CCMR1_CC1S_0 | (BOARD_SOS_INPUT_FILTER << TIM_CCMR1_IC1F_Pos) |
        TIM_CCMR1_OC2M_0 | TIM_CCMR1_OC2M_1 | TIM_CCMR1_OC2M_2;
    if (!scan_prepare_next_sos(&test_scan, now)) sos_blanking_result |= 524288U;
    mems_enable(NULL, true);
    sos_enable(NULL, true);
}

static void setup(uint32_t now) { setup_delay(now, 500U, SCAN_RUNNING, 0U); }

/* Minimal register event model, not an analog sensor/timer simulation. */
static __attribute__((noinline, noclone)) void raise_status(TIM_TypeDef *timer, uint32_t flags)
{
    timer->SR |= flags;
}

static void edge(uint32_t now)
{
    TIM5->CNT = now;
    if ((TIM2->SMCR & TIM_SMCR_SMS) == TIM_SLAVEMODE_TRIGGER)
        TIM2->CR1 |= TIM_CR1_CEN;
    if ((TIM2->CCER & TIM_CCER_CC1E) != 0U) {
        raise_status(TIM2, TIM_SR_CC1IF);
        if ((TIM2->DIER & TIM_DIER_CC1IE) != 0U) board_sos_irq();
    }
}

static void complete(uint32_t now)
{
    TIM5->CNT = now;
    TIM2->CR1 &= ~TIM_CR1_CEN;
    TIM2->CNT = 0U;
    raise_status(TIM2, TIM_SR_UIF);
    board_sos_irq();
}

static void tick(uint32_t now)
{
    TIM5->CNT = now;
    raise_status(TIM4, TIM_SR_UIF);
    board_supervisor_irq();
}

void sos_blanking_test(void)
{
    uint32_t i, start = 10000U;
    setup(start);
    if (!armed()) sos_blanking_result |= 1U;
    edge(start);
    if (!gated() || writes != 1U || !test_scan.pending_pulse ||
        (TIM2->CR1 & TIM_CR1_CEN) == 0U || TIM2->CCR2 != 500U)
        sos_blanking_result |= 2U;
    TIM2->CNT = 100U;
    edge(start + 100U);
    edge(start + 200U);
    if (test_scan.sos_count != 1U || writes != 1U || TIM2->CNT != 100U ||
        TIM2->ARR != 509U || TIM2->CCR2 != 500U || !test_scan.pending_pulse)
        sos_blanking_result |= 4U;
    complete(start + 510U);
    edge(start + 600U); /* No timer re-start after the pulse finishes. */
    if ((TIM2->CR1 & TIM_CR1_CEN) != 0U || test_scan.line_count != 1U ||
        test_scan.pending_pulse) sos_blanking_result |= 8U;
    tick(start + 999U);
    if (!gated()) sos_blanking_result |= 16U;
    tick(start + 1000U);
    if (!armed()) sos_blanking_result |= 32U;

    /* A full frame: chatter during blanking adds neither rows nor triggers. */
    for (i = 1U; i < 25U; ++i) {
        uint32_t now = start + i * 4000U;
        edge(now);
        edge(now + 20U);
        edge(now + 300U);
        complete(now + 510U);
        tick(now + 1999U); /* Latest normal re-arm phase before next SOS. */
        if (!armed() || test_scan.state != SCAN_RUNNING)
            sos_blanking_result |= 64U;
    }
    if (test_scan.sos_count != 25U || test_scan.line_count != 24U ||
        test_scan.frame_count != 1U || writes != 25U || test_scan.slot != 0U ||
        test_scan.last_period_us != 4000U) sos_blanking_result |= 128U;

    /* Long DELAY stays gated until pulse completion; no in-flight reset. */
    setup_delay(start, 3000U, SCAN_RUNNING, 0U);
    edge(start);
    TIM2->CNT = 1000U;
    tick(start + 1000U);
    if (!gated() || TIM2->CNT != 1000U || TIM2->CCR2 != 3000U ||
        TIM2->ARR != 3009U || !test_scan.pending_pulse)
        sos_blanking_result |= 256U;
    complete(start + 3010U);
    if (!armed() || !test_scan.pulse_prepared) sos_blanking_result |= 256U;

    /* Maximum supported delay leaves 51 us before the earliest next SOS.
       Four 24-clock/6 MHz input writes plus SYNC gaps must fit that window. */
    setup_delay(start, 3739U, SCAN_RUNNING, 0U);
    edge(start);
    TIM2->CNT = 3748U;
    tick(start + 3748U);
    if (!gated() || !test_scan.pending_pulse || TIM2->CCR2 != 3739U)
        sos_blanking_result |= 16777216U;
    complete(start + 3749U);
    if (!armed() || !staged_ready || staged_row != 1U ||
        test_scan.state != SCAN_RUNNING || TIM5->CNT >= start + 3800U)
        sos_blanking_result |= 16777216U;

    /* A late preload must use the time after SPI, not a stale timestamp from
       before the four words. Crossing the next-SOS deadline leaves it gated. */
    setup_delay(start, 3739U, SCAN_RUNNING, 0U);
    edge(start);
    complete(start + 3790U);
    if (!gated() || test_scan.error != SCAN_TRIGGER_DEADLINE)
        sos_blanking_result |= 16777216U;

    /* Stop/At Speed loss during the window must never re-arm capture. */
    setup(start);
    test_scan.power_on = true;
    edge(start);
    scan_stop(&test_scan, start + 100U);
    tick(start + 2000U);
    if (!gated() || test_scan.state != SCAN_STOPPING || !test_scan.shutdown_pending)
        sos_blanking_result |= 512U;
    tick(start + 100100U);
    tick(start + 200100U);
    tick(start + 200101U);
    tick(start + 300101U);
    if (!gated() || test_scan.state != SCAN_IDLE || test_scan.shutdown_pending)
        sos_blanking_result |= 512U;
    setup(start);
    edge(start);
    GPIOB->IDR = AT_SPEED_PIN;
    complete(start + 510U);
    tick(start + 1000U);
    if (!armed() || test_scan.state != SCAN_RUNNING || !test_scan.speed_loss_pending)
        sos_blanking_result |= 1024U;
    for (i = 1U; i <= 5U; ++i) {
        uint32_t now = start + i * 4000U;
        edge(now);
        complete(now + 510U);
        if (i < 5U) tick(now + 1000U);
    }
    tick(start + 20999U);
    if (test_scan.state != SCAN_RUNNING || !test_scan.speed_loss_pending ||
        test_scan.line_count != 6U) sos_blanking_result |= 1024U;
    tick(start + 21000U);
    if (!gated() || test_scan.error != SCAN_SPEED_LOST)
        sos_blanking_result |= 1024U;

    /* Pre-ISR overcapture is still a fault; a late extra edge is not hidden. */
    setup(start);
    raise_status(TIM2, TIM_SR_CC1IF | TIM_SR_CC1OF);
    board_sos_irq();
    tick(start + 2000U);
    if (!gated() || test_scan.error != SCAN_CAPTURE_OVERRUN || writes != 0U)
        sos_blanking_result |= 2048U;

    /* Microsecond timestamp wrap still yields the same blanking interval. */
    setup(UINT32_MAX - 500U);
    edge(UINT32_MAX - 500U);
    complete(9U);
    tick(498U); /* 999 us elapsed. */
    if (!gated()) sos_blanking_result |= 4096U;
    tick(499U); /* 1000 us elapsed. */
    if (!armed()) sos_blanking_result |= 8192U;

    /* A late edge outside the window is validated, not silently discarded. */
    setup(start);
    edge(start);
    complete(start + 510U);
    tick(start + 1000U);
    edge(start + 2000U);
    if (!gated() || test_scan.error != SCAN_SOS_PERIOD)
        sos_blanking_result |= 16384U;

    /* Startup qualification remains four blank edges, then the first line. */
    setup_delay(start, 500U, SCAN_WAIT_SYNC, 0U);
    for (i = 0U; i < 4U; ++i) {
        uint32_t now = start + i * 4000U;
        if ((GPIOA->MODER & GPIO_MODER_MODE1) != GPIO_MODER_MODE1_0)
            sos_blanking_result |= 32768U;
        edge(now);
        complete(now + 510U);
        tick(now + 1000U);
    }
    if (test_scan.state != SCAN_RUNNING || writes != 0U ||
        test_scan.sos_count != 4U || test_scan.pending_pulse)
        sos_blanking_result |= 32768U;
    edge(start + 16000U);
    complete(start + 16510U);
    if (writes != 1U || test_scan.line_count != 1U)
        sos_blanking_result |= 32768U;

    /* Missing SOS is still detected, even after the guard has re-opened. */
    setup(start);
    edge(start);
    complete(start + 510U);
    tick(start + 1000U);
    tick(start + 12000U);
    if (!gated() || test_scan.error != SCAN_SOS_TIMEOUT)
        sos_blanking_result |= 65536U;

    /* A late request cannot change the already prepared 500 us pulse. */
    setup(start);
    if (scan_set_delay(&test_scan, 1U) != SCAN_OK || TIM2->CCR2 != 500U)
        sos_blanking_result |= 1048576U;
    edge(start);
    if (TIM2->CCR2 != 500U || test_scan.config.delay_us != 500U)
        sos_blanking_result |= 1048576U;
    complete(start + 510U);
    tick(start + 1000U);
    if (!armed() || !test_scan.pulse_prepared || TIM2->CCR2 != 1U ||
        TIM2->ARR != 10U || test_scan.config.delay_us != 1U)
        sos_blanking_result |= 1048576U;
    finish_during_write = true;
    edge(start + 4000U);
    if (test_scan.line_count != 2U || test_scan.pending_pulse ||
        test_scan.state != SCAN_RUNNING || (TIM2->SR & TIM_SR_UIF) != 0U)
        sos_blanking_result |= 2097152U;

    /* Pulse completed before ISR entry: CC1IF+UIF must count exactly one line. */
    setup_delay(start, 1U, SCAN_RUNNING, 0U);
    TIM5->CNT = start + 20U;
    raise_status(TIM2, TIM_SR_CC1IF | TIM_SR_UIF);
    board_sos_irq();
    board_sos_irq(); /* A queued IRQ with cleared flags cannot count twice. */
    if (test_scan.sos_count != 1U || writes != 1U || test_scan.line_count != 1U ||
        test_scan.pending_pulse || (TIM2->SR & TIM_SR_UIF) != 0U)
        sos_blanking_result |= 4194304U;

    /* 1 us flyback remains blank; the following line is prepared normally. */
    setup_delay(start, 1U, SCAN_RUNNING, 24U);
    if (test_scan.pulse_prepared || (GPIOA->MODER & GPIO_MODER_MODE1) != GPIO_MODER_MODE1_0)
        sos_blanking_result |= 8388608U;
    edge(start);
    complete(start + 11U);
    tick(start + 1000U);
    if (test_scan.line_count != 0U || test_scan.slot != 0U || !test_scan.pulse_prepared)
        sos_blanking_result |= 8388608U;
    finish_during_write = true;
    edge(start + 4000U);
    if (test_scan.line_count != 1U || test_scan.pending_pulse || writes != 2U)
        sos_blanking_result |= 8388608U;
    __BKPT(0);
    for (;;) {}
}
