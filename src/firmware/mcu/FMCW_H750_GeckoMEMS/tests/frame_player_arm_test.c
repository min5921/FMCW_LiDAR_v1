/* Run the actual H750 player/SPI/DAC code without a physical board. */
#include "main.h"
#include "frame_player.h"
#include "spi24_tx.h"
#include "mirrorcle_drv.h"
#include "board_h750.h"
#include <stdbool.h>
#include <string.h>

volatile uint32_t player_test_result, player_test_phase, spi_model_fault;
static SPI_HandleTypeDef test_spi;
static TIM_HandleTypeDef test_tim;
static bool gecko, pending_stop;

#define CHECK(x) do { if (!(x)) { player_test_result = __LINE__; __BKPT(1); return; } } while (0)

uint32_t board_lock(void) { uint32_t p = __get_PRIMASK(); __disable_irq(); return p; }
uint32_t board_now_us(void) { return TIM5->CNT; }
void board_unlock(uint32_t p) { __set_PRIMASK(p); }
bool Firmware_GeckoActive(void) { return gecko; }
bool Firmware_StopPending(void) { return pending_stop; }
HAL_StatusTypeDef HAL_TIM_Base_Stop_IT(TIM_HandleTypeDef *timer)
{
    timer->Instance->DIER &= ~TIM_DIER_UIE;
    timer->Instance->CR1 &= ~TIM_CR1_CEN;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_TIM_Base_Start_IT(TIM_HandleTypeDef *timer)
{
    timer->Instance->DIER |= TIM_DIER_UIE;
    timer->Instance->CR1 |= TIM_CR1_CEN;
    return HAL_OK;
}

void frame_player_arm_test(void)
{
    uint32_t i;
    test_spi.Instance = SPI1;
    test_tim.Instance = TIM6;
    /* Settings owned by generated MX_SPI1_Init, checked separately against
       the .ioc. The register model enters with that peripheral configured. */
    SPI1->CFG1 = SPI_DATASIZE_24BIT | SPI_BAUDRATEPRESCALER_4;
    SPI1->CFG2 = SPI_MODE_MASTER | SPI_DIRECTION_2LINES_TXONLY | SPI_NSS_SOFT;
    RCC->APB1LENR |= RCC_APB1LENR_TIM5EN;
    TIM5->CR1 = TIM_CR1_CEN;
    GPIOA->BSRR = CS_Pin;
    SPI24_Init(&test_spi);
    FramePlayer_Init(&test_tim);
    CHECK(!FramePlayer_Start());
    CHECK(FramePlayer_LoadFrameABCD(100U, 200U, 300U, 400U, 255U));
    CHECK(FramePlayer_LoadFrameABCD(500U, 600U, 700U, 800U, 0U));
    CHECK(FramePlayer_GetLoadedCount() == 2U);
    gecko = true;
    CHECK(!FramePlayer_Start());
    gecko = false; pending_stop = true;
    CHECK(!FramePlayer_Start());
    pending_stop = false;
    CHECK(FramePlayer_Start());
    CHECK((GPIOA->ODR & Enable_Pin) != 0U);
    player_test_phase = 1U;
    FramePlayer_OnTimTick();
    CHECK((GPIOA->ODR & M_Btrig_Pin) != 0U && FramePlayer_GetPlayIndex() == 1U);
    FramePlayer_OnTimTick();
    CHECK((GPIOA->ODR & M_Btrig_Pin) == 0U && FramePlayer_GetPlayIndex() == 0U);

    /* The model requests a UART STOP at the marker read, between the initial
       stop check and the GPIO write. A pending IRQ must not be followed by a
       new High trigger. In the critical section it is delivered on unlock. */
    player_test_phase = 2U;
    FramePlayer_OnTimTick();
    CHECK((GPIOA->ODR & M_Btrig_Pin) == 0U);
    FramePlayer_StopImmediate();
    CHECK(FramePlayer_GetLoadedCount() == 2U && FramePlayer_GetState() == PLAYER_READY);
    CHECK((GPIOA->ODR & (Enable_Pin | M_Btrig_Pin)) == 0U);

    player_test_phase = 3U;
    for (i = 1U; i <= 2U; ++i) {
        CHECK(FramePlayer_Start());
        spi_model_fault = i;
        FramePlayer_OnTimTick();
        CHECK(FramePlayer_GetState() == PLAYER_READY);
        CHECK((GPIOA->ODR & (Enable_Pin | M_Btrig_Pin)) == 0U);
        CHECK((SPI1->CR1 & SPI_CR1_SPE) == 0U && (GPIOA->ODR & CS_Pin) != 0U);
        CHECK(SPI24_GetStatus() == (i == 1U ? SPI24_STATUS_TX_READY_TIMEOUT : SPI24_STATUS_END_TIMEOUT));
        CHECK(strcmp(FramePlayer_TakeError(), "ERR:PLAYBACK_SPI\r\n") == 0 && FramePlayer_TakeError() == NULL);
        spi_model_fault = 0U;
    }
    player_test_phase = 5U;
    CHECK(FramePlayer_Start());
    spi_model_fault = 3U;
    FramePlayer_OnTimTick();
    CHECK(FramePlayer_GetState() == PLAYER_READY && (TIM6->CR1 & TIM_CR1_CEN) == 0U);
    CHECK((GPIOA->ODR & (Enable_Pin | M_Btrig_Pin)) == 0U && FramePlayer_GetLoadedCount() == 2U);
    CHECK(strcmp(FramePlayer_TakeError(), "ERR:PLAYBACK_OVERRUN\r\n") == 0 && FramePlayer_TakeError() == NULL);
    spi_model_fault = 0U;
    player_test_phase = 4U;
    FramePlayer_ResetBuffer();
    CHECK(FramePlayer_GetLoadedCount() == 0U && FramePlayer_GetState() == PLAYER_IDLE);
    CHECK((GPIOA->ODR & (Enable_Pin | M_Btrig_Pin)) == 0U);
    player_test_result = 0U;
    __BKPT(0);
}
