/* Runs the actual CubeMX TIM2 initializer and ST HAL in a Cortex-M emulator.
   MMIO contains register storage, not a physical timer/sensor model. */
#include "main.h"
#include "tim.h"
#include "board_profile.h"

volatile uint32_t tim2_test_result;
volatile uint32_t tim2_test_ccmr1;
volatile uint32_t tim2_test_ccer;
volatile uint32_t tim3_test_arr, tim3_test_ccr1, tim3_test_ccr2;
uint32_t SystemCoreClock = 144000000U;

uint32_t HAL_GetTick(void) { return 0U; }
void Error_Handler(void)
{
    tim2_test_result = 0xBAD00000U;
    __BKPT(0);
    for (;;) {}
}

void tim2_register_test(void)
{
    uint32_t failed = 0U;
    MX_TIM2_Init();
    MX_TIM3_Init();
    tim3_test_arr = TIM3->ARR;
    tim3_test_ccr1 = TIM3->CCR1;
    tim3_test_ccr2 = TIM3->CCR2;
    if (TIM3->PSC != 0U || TIM3->ARR != 7799U ||
        2U * TIM3->CCR1 != TIM3->ARR + 1U ||
        2U * TIM3->CCR2 != TIM3->ARR + 1U)
        failed |= 1024U;
    if (((GPIOC->MODER >> 12U) & 3U) != 2U ||
        ((GPIOC->AFR[0] >> 24U) & 15U) != 2U ||
        ((GPIOB->MODER >> 10U) & 3U) != 2U ||
        ((GPIOB->AFR[0] >> 20U) & 15U) != 2U)
        failed |= 2048U;
    HAL_NVIC_SetPriorityGrouping(NVIC_PRIORITYGROUP_4);
    MX_TIM7_Init();
    if (TIM7->PSC != 143U || TIM7->ARR != 49U || NVIC_GetPriority(TIM7_DAC_IRQn) != 0U)
        failed |= 512U;
    /* Same channel enable as board_init: safe only after CC1S selects input. */
    TIM2->CCER |= TIM_CCER_CC1E | TIM_CCER_CC2E;
    tim2_test_ccmr1 = TIM2->CCMR1;
    tim2_test_ccer = TIM2->CCER;
    if ((TIM2->CCMR1 & TIM_CCMR1_CC1S) != TIM_CCMR1_CC1S_0) failed |= 1U;
    if ((TIM2->CCMR1 & TIM_CCMR1_CC2S) != 0U) failed |= 2U;
    if ((TIM2->CCER & (TIM_CCER_CC1P | TIM_CCER_CC1NP)) != TIM_CCER_CC1P) failed |= 4U;
    if ((TIM2->SMCR & (TIM_SMCR_SMS | TIM_SMCR_TS)) != (TIM_SLAVEMODE_TRIGGER | TIM_TS_TI1FP1)) failed |= 8U;
    if ((TIM2->CR1 & TIM_CR1_OPM) == 0U) failed |= 16U;
    if (((GPIOA->MODER >> 0U) & 3U) != 2U || (GPIOA->AFR[0] & 15U) != 1U) failed |= 32U;
    if (((GPIOA->PUPDR >> 0U) & 3U) != 1U) failed |= 64U;
    if (TIM2->PSC != 143U || TIM2->ARR != 509U || TIM2->CCR2 != 500U) failed |= 128U;
    if ((TIM2->CCMR1 & TIM_CCMR1_IC1F) != (BOARD_SOS_INPUT_FILTER << TIM_CCMR1_IC1F_Pos)) failed |= 256U;
    tim2_test_result = failed;
    __BKPT(0);
    for (;;) {}
}
