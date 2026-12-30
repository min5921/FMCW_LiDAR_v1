/* Exercise actual CubeMX initializers, HAL GPIO/timer code and board gates.
   Clock frequency queries and elapsed ticks are supplied by the test fixture. */
#define main firmware_main_unused
#include "../Core/Src/main.c"
#undef main
#include "../Core/Src/board_h750.c"

volatile uint32_t board_test_result;
volatile uint32_t board_model_request;
static scan_controller_t test_scan;
static uint32_t test_ticks;
uint32_t SystemCoreClock = 480000000U;

uint32_t HAL_GetTick(void) { return ++test_ticks; }
uint32_t HAL_RCC_GetHCLKFreq(void) { return 240000000U; }
uint32_t HAL_RCC_GetPCLK1Freq(void) { return 120000000U; }
uint32_t HAL_RCC_GetPCLK2Freq(void) { return 120000000U; }
void UARTCMD_SendString(const char *text) { (void)text; }

#define CHECK(x) do { if (!(x)) { board_test_result = __LINE__; __BKPT(1); return; } } while (0)
#define PIN_MODE(port, n) (((port)->MODER >> (2U * (n))) & 3U)
#define PIN_AF(port, n) (((port)->AFR[(n) / 8U] >> (4U * ((n) % 8U))) & 15U)

void board_gpio_arm_test(void)
{
    uint32_t saved, started, i;
    volatile uint32_t delay = 1U;
    /* PB7 belongs to neither trigger mode. Leave an unrelated configuration
       there to catch accidental writes to the former trigger output. */
    GPIOB->MODER = 3U << 14U;
    board_early_safe_pins();
    CHECK((GPIOB->ODR & (GECKO_RUN_PIN | GECKO_POWER_PIN)) ==
          (GECKO_RUN_PIN | GECKO_POWER_PIN));
    CHECK((GPIOA->ODR & (MEMS_ENABLE_PIN | REF_PIN | M_Btrig_Pin)) == 0U);
    MX_GPIO_Init();
    MX_DMA_Init();
    MX_TIM1_Init();
    MX_TIM2_Init();
    MX_TIM4_Init();
    MX_TIM5_Init();
    MX_TIM6_Init();
    MX_TIM7_Init();
    MX_TIM8_Init();
    MX_IWDG1_Init();
    CHECK(PIN_AF(GPIOA, 8U) == GPIO_AF1_TIM1 && PIN_MODE(GPIOA, 8U) == 1U);
    CHECK(PIN_AF(GPIOB, 6U) == GPIO_AF2_TIM4 && PIN_MODE(GPIOB, 6U) == 2U);
    CHECK(PIN_MODE(GPIOA, 9U) == 1U && PIN_MODE(GPIOB, 7U) == 3U);
    CHECK(TIM4->PSC == 239U && TIM4->ARR == 509U && TIM4->CCR2 == 500U);
    CHECK((TIM4->CCMR1 & TIM_CCMR1_CC1S) == TIM_CCMR1_CC1S_0);
    CHECK((TIM4->CCMR1 & TIM_CCMR1_IC1F) == (3U << TIM_CCMR1_IC1F_Pos));
    CHECK((TIM4->CCER & TIM_CCER_CC1P) != 0U);
    CHECK((TIM4->SMCR & TIM_SMCR_SMS) == 0U && (TIM4->CR1 & TIM_CR1_CEN) == 0U);
    CHECK((GPIOB->OTYPER & GECKO_RUN_PIN) != 0U);

    /* Missing AF configuration must be diagnosed at boot. */
    saved = GPIOA->AFR[1];
    GPIOA->AFR[1] &= ~15U;
    CHECK(!board_init(&test_scan));
    GPIOA->AFR[1] = saved;
    saved = GPIOB->AFR[0];
    GPIOB->AFR[0] &= ~(15U << 24U);
    CHECK(!board_init(&test_scan));
    GPIOB->AFR[0] = saved;
    saved = DMAMUX1_Channel0->CCR;
    DMAMUX1_Channel0->CCR = 0U;
    CHECK(!board_init(&test_scan));
    DMAMUX1_Channel0->CCR = saved;
    CHECK(board_init(&test_scan));
    CHECK((TIM5->CR1 & TIM_CR1_CEN) != 0U && (TIM7->CR1 & TIM_CR1_CEN) != 0U);
    CHECK((TIM1->CR1 & TIM_CR1_CEN) == 0U && PIN_MODE(GPIOA, 9U) == 1U);
    SCB->CCR |= SCB_CCR_DC_Msk;
    CHECK(TriggerPA9_Init());
    SCB->CCR &= ~SCB_CCR_DC_Msk;

    CHECK(board_reference_only(true));
    CHECK(PIN_MODE(GPIOA, 8U) == 2U && PIN_AF(GPIOA, 8U) == GPIO_AF1_TIM1);
    CHECK((TIM1->BDTR & TIM_BDTR_MOE) != 0U && (TIM1->CR1 & TIM_CR1_CEN) != 0U);
    CHECK(board_reference_only(false));
    CHECK(PIN_MODE(GPIOA, 8U) == 1U && PIN_AF(GPIOA, 8U) == GPIO_AF1_TIM1);
    CHECK((GPIOA->ODR & REF_PIN) == 0U);
    CHECK(board_reference_only(true));

    /* Run the timer-register model while the CPU is busy. GPIO edge writes
       come from CC2/update DMA requests, without calling an interrupt handler. */
    for (i=0U; i<3U; ++i) {
        CHECK(prepare_pulse(NULL, delay, 10U, true));
        sos_arm();
        board_model_request = 7U;
        started = board_now_us();
        while ((uint32_t)(board_now_us() - started) <= delay + 10U) {}
        CHECK((GPIOA->ODR & M_Btrig_Pin) == 0U && (TIM4->CR1 & TIM_CR1_CEN) == 0U);
        sos_gate();
        CHECK(TriggerPA9_Complete());
        delay = i == 0U ? 500U : 3739U;
    }

    CHECK(prepare_pulse(NULL, 500U, 10U, true));
    CHECK(PIN_MODE(GPIOA, 9U) == 1U && PIN_MODE(GPIOB, 7U) == 3U);
    CHECK(TIM4->ARR == 509U && TIM4->CCR2 == 500U);
    CHECK(DMA1_Stream0->PAR == (uint32_t)(uintptr_t)&GPIOA->BSRR);
    CHECK(DMA1_Stream1->PAR == (uint32_t)(uintptr_t)&GPIOA->BSRR);
    CHECK(DMA1_Stream0->NDTR == 1U && DMA1_Stream1->NDTR == 1U);
    board_model_request = 1U; /* Hardware TIM4 CC2 request. */
    CHECK((GPIOA->ODR & M_Btrig_Pin) != 0U);
    CHECK((TIM1->CR1 & TIM_CR1_CEN) != 0U); /* Independent REF kept running. */
    board_model_request = 2U; /* Hardware TIM4 update request. */
    CHECK((GPIOA->ODR & M_Btrig_Pin) == 0U && TriggerPA9_Complete());
    CHECK(prepare_pulse(NULL, 1U, 10U, true));
    CHECK(TIM4->ARR == 10U && TIM4->CCR2 == 1U);
    board_model_request = 1U;
    board_model_request = 2U;
    CHECK(TriggerPA9_Complete());
    CHECK(prepare_pulse(NULL, 3739U, 10U, true));
    CHECK(TIM4->ARR == 3748U && TIM4->CCR2 == 3739U);
    cancel_pulse(NULL);

    CHECK(prepare_pulse(NULL, 500U, 10U, false));
    board_model_request = 1U;
    board_model_request = 2U;
    CHECK((GPIOA->ODR & M_Btrig_Pin) == 0U);
    CHECK((DMA1_Stream0->CR & DMA_SxCR_EN) == 0U && (DMA1_Stream1->CR & DMA_SxCR_EN) == 0U);
    CHECK(prepare_pulse(NULL, 500U, 10U, true));
    board_fast_stop_isr(true); /* STOP before the rising request. */
    board_model_request = 1U;
    CHECK((GPIOA->ODR & M_Btrig_Pin) == 0U);
    CHECK(prepare_pulse(NULL, 500U, 10U, true));
    board_model_request = 1U;
    CHECK((GPIOA->ODR & M_Btrig_Pin) != 0U);
    board_fast_stop_isr(true); /* STOP during High. */
    CHECK((GPIOA->ODR & M_Btrig_Pin) == 0U);
    CHECK(prepare_pulse(NULL, 500U, 10U, true));
    board_model_request = 3U; /* An accepted High write drains on DMA disable. */
    board_fast_stop_isr(true);
    CHECK((GPIOA->ODR & M_Btrig_Pin) == 0U);
    /* Waveform can now own PA9. Stale timer events cannot modify its marker. */
    GPIOA->BSRR = M_Btrig_Pin;
    board_model_request = 1U;
    board_model_request = 2U;
    CHECK((GPIOA->ODR & M_Btrig_Pin) != 0U);
    GPIOA->BSRR = (uint32_t)M_Btrig_Pin << 16U;
    CHECK(PIN_MODE(GPIOA, 8U) == 1U && PIN_MODE(GPIOB, 7U) == 3U);
    CHECK((TIM1->CR1 & TIM_CR1_CEN) == 0U && (GPIOB->ODR & GECKO_RUN_PIN) != 0U);

    CHECK(prepare_pulse(NULL, 500U, 10U, true));
    board_model_request = 5U; /* DMA transfer error. */
    CHECK(!TriggerPA9_Complete() && (GPIOA->ODR & M_Btrig_Pin) == 0U);
    CHECK(prepare_pulse(NULL, 500U, 10U, true));
    board_model_request = 1U; /* Missing reset transfer must time out safely. */
    CHECK(!TriggerPA9_Complete() && (GPIOA->ODR & M_Btrig_Pin) == 0U);
    CHECK(HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1) == HAL_OK);
    CHECK(HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_3) == HAL_OK);
    CHECK(TIM2->PSC == 0U && TIM2->ARR == 12999U && TIM2->CCR1 == 6500U && TIM2->CCR3 == 6500U);
    CHECK(PIN_AF(GPIOA, 2U) == GPIO_AF1_TIM2 && PIN_AF(GPIOA, 15U) == GPIO_AF1_TIM2);
    CHECK((TIM2->CR1 & TIM_CR1_CEN) != 0U);
    board_test_result = 0U;
    __BKPT(0);
}
