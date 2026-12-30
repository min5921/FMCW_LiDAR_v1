#include "trigger_pa9.h"
#include "main.h"
#include "board_h750.h"

/* TIM4 CC2 sets PA9; TIM4 update resets PA9. Both are hardware DMA requests.
   TIM1/PA8 remains the independent 1.5 kHz polygon reference. PA9 stays GPIO
   output in both modes, so waveform markers use the same physical wire. */
#define DMA_TRIGGER_REQUESTS (TIM_DIER_CC2DE | TIM_DIER_UDE)
#define DMA_TRIGGER_FLAGS (DMA_LIFCR_CFEIF0 | DMA_LIFCR_CDMEIF0 | DMA_LIFCR_CTEIF0 | \
    DMA_LIFCR_CHTIF0 | DMA_LIFCR_CTCIF0 | DMA_LIFCR_CFEIF1 | DMA_LIFCR_CDMEIF1 | \
    DMA_LIFCR_CTEIF1 | DMA_LIFCR_CHTIF1 | DMA_LIFCR_CTCIF1)
#define DMA_TRIGGER_ERRORS (DMA_LISR_FEIF0 | DMA_LISR_DMEIF0 | DMA_LISR_TEIF0 | \
    DMA_LISR_FEIF1 | DMA_LISR_DMEIF1 | DMA_LISR_TEIF1)
#define DMA_TRIGGER_DONE (DMA_LISR_TCIF0 | DMA_LISR_TCIF1)

/* Dedicated whole cache lines in AXI SRAM, initialized once and never changed
   while DMA is armed. DMA1 cannot read the CPU's DTCM or dirty cache lines. */
static uint32_t trigger_words[16] __attribute__((aligned(32)));
static bool initialized, armed, failed;

static bool stop_dma(void)
{
    uint32_t remaining = 20000U;
    TIM4->DIER &= ~DMA_TRIGGER_REQUESTS;
    if ((RCC->AHB1ENR & RCC_AHB1ENR_DMA1EN) == 0U) return true;
    DMA1_Stream0->CR &= ~DMA_SxCR_EN;
    DMA1_Stream1->CR &= ~DMA_SxCR_EN;
    /* EN reads Low only after in-flight transactions have drained. Do this
       before the final GPIO Low, including in the high-priority STOP ISR. */
    while (((DMA1_Stream0->CR | DMA1_Stream1->CR) & DMA_SxCR_EN) != 0U) {
        if (--remaining == 0U) {
            /* DMA1 is exclusively owned by these two trigger streams. */
            __HAL_RCC_DMA1_FORCE_RESET();
            __DSB();
            __HAL_RCC_DMA1_RELEASE_RESET();
            failed = true;
            return false;
        }
    }
    __DSB();
    DMA1->LIFCR = DMA_TRIGGER_FLAGS;
    return true;
}

void TriggerPA9_Cancel(void)
{
    (void)stop_dma();
    armed = false;
    GPIOA->BSRR = (uint32_t)M_Btrig_Pin << 16U;
}

bool TriggerPA9_Init(void)
{
    const uint32_t config_mask = DMA_SxCR_DIR | DMA_SxCR_PSIZE | DMA_SxCR_MSIZE |
        DMA_SxCR_PINC | DMA_SxCR_MINC | DMA_SxCR_CIRC | DMA_SxCR_DBM | DMA_SxCR_PFCTRL |
        DMA_SxCR_PL | DMA_SxCR_PBURST | DMA_SxCR_MBURST |
        DMA_SxCR_TCIE | DMA_SxCR_HTIE | DMA_SxCR_TEIE | DMA_SxCR_DMEIE;
    const uint32_t expected = DMA_MEMORY_TO_PERIPH | DMA_PDATAALIGN_WORD |
        DMA_MDATAALIGN_WORD | DMA_PRIORITY_VERY_HIGH;
    uintptr_t address = (uintptr_t)trigger_words;
    initialized = armed = failed = false;
    if ((RCC->AHB1ENR & RCC_AHB1ENR_DMA1EN) == 0U ||
        (DMA1_Stream0->CR & config_mask) != expected ||
        (DMA1_Stream1->CR & config_mask) != expected ||
        (DMAMUX1_Channel0->CCR & DMAMUX_CxCR_DMAREQ_ID) != DMA_REQUEST_TIM4_CH2 ||
        (DMAMUX1_Channel1->CCR & DMAMUX_CxCR_DMAREQ_ID) != DMA_REQUEST_TIM4_UP ||
        (TIM4->CR2 & TIM_CR2_CCDS) != 0U ||
        address < 0x24000000U || address + sizeof(trigger_words) > 0x24080000U ||
        ((GPIOA->MODER >> 18U) & 3U) != 1U) return false;
    TriggerPA9_Cancel();
    if (failed) return false;
    trigger_words[0] = M_Btrig_Pin;
    trigger_words[8] = (uint32_t)M_Btrig_Pin << 16U;
    if ((SCB->CCR & SCB_CCR_DC_Msk) != 0U)
        SCB_CleanDCache_by_Addr(trigger_words, (int32_t)sizeof(trigger_words));
    __DSB();
    initialized = true;
    return true;
}

bool TriggerPA9_Prepare(void)
{
    if (!initialized || failed || (TIM4->CR1 & TIM_CR1_CEN) != 0U ||
        (TIM4->SMCR & TIM_SMCR_SMS) != 0U) return false;
    TriggerPA9_Cancel();
    if (failed) return false;
    DMA1_Stream0->PAR = (uint32_t)(uintptr_t)&GPIOA->BSRR;
    DMA1_Stream1->PAR = (uint32_t)(uintptr_t)&GPIOA->BSRR;
    DMA1_Stream0->M0AR = (uint32_t)(uintptr_t)&trigger_words[0];
    DMA1_Stream1->M0AR = (uint32_t)(uintptr_t)&trigger_words[8];
    DMA1_Stream0->NDTR = 1U;
    DMA1_Stream1->NDTR = 1U;
    __DMB();
    DMA1_Stream1->CR |= DMA_SxCR_EN;
    DMA1_Stream0->CR |= DMA_SxCR_EN;
    armed = true;
    /* Software EGR/UG must have completed before enabling update DMA. */
    TIM4->DIER |= DMA_TRIGGER_REQUESTS;
    return true;
}

bool TriggerPA9_Complete(void)
{
    uint32_t started = board_now_us();
    if (!armed) return true;
    /* UIF and the final reset-DMA request share a timer event. Allow that
       hardware write to finish before the controller cancels/reuses streams. */
    while ((DMA1->LISR & DMA_TRIGGER_DONE) != DMA_TRIGGER_DONE ||
           ((DMA1_Stream0->CR | DMA1_Stream1->CR) & DMA_SxCR_EN) != 0U) {
        if ((DMA1->LISR & DMA_TRIGGER_ERRORS) != 0U ||
            (uint32_t)(board_now_us() - started) >= 100U) {
            TriggerPA9_Cancel();
            return false;
        }
    }
    if ((DMA1->LISR & DMA_TRIGGER_ERRORS) != 0U) {
        TriggerPA9_Cancel();
        return false;
    }
    TriggerPA9_Cancel();
    return true;
}
