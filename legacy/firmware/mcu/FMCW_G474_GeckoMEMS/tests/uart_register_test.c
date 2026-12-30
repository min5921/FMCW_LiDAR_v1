/* Run generated USART1 initialization and the real ST HAL IRQ/console adapter.
   MMIO is modeled by check_uart_registers.py; no physical board is accessed. */
#include "usart.h"
#include "uart_console.h"
#include <string.h>

volatile uint32_t test_result;
static uint32_t ticks;
#define CHECK(x) do { if (!(x)) { test_result = __LINE__; __BKPT(1); return; } } while (0)

void Error_Handler(void) { test_result = 0xeeeeU; __BKPT(1); }
uint32_t HAL_GetTick(void) { return ticks++; }
uint32_t HAL_RCC_GetSysClockFreq(void) { return 144000000U; }
uint32_t HAL_RCC_GetPCLK1Freq(void) { return 144000000U; }
uint32_t HAL_RCC_GetPCLK2Freq(void) { return 144000000U; }
uint32_t HAL_RCCEx_GetPeriphCLKFreq(uint32_t peripheral) { (void)peripheral; return 144000000U; }
HAL_StatusTypeDef HAL_RCCEx_PeriphCLKConfig(RCC_PeriphCLKInitTypeDef *config)
{
    if (config->PeriphClockSelection != RCC_PERIPHCLK_USART1 ||
        config->Usart1ClockSelection != RCC_USART1CLKSOURCE_PCLK2) return HAL_ERROR;
    return HAL_OK;
}

static void irq_flags(uint32_t flags, uint8_t data)
{
    USART1->RDR = data;
    USART1->ISR = flags | USART_ISR_TEACK | USART_ISR_REACK;
    HAL_UART_IRQHandler(&huart1);
}
static void receive_text(const char *s)
{
    while (*s != '\0') irq_flags(USART_ISR_RXNE_RXFNE, (uint8_t)*s++);
}

void uart_register_test(void)
{
    char ch;
    bool reset, overflow, error;
    unsigned int i;
    HAL_NVIC_SetPriorityGrouping(NVIC_PRIORITYGROUP_4);
    USART1->ISR = USART_ISR_TEACK | USART_ISR_REACK | USART_ISR_TXE_TXFNF | USART_ISR_TC;
    MX_USART1_UART_Init();
    CHECK(USART1->BRR == 1250U);
    CHECK((USART1->CR1 & (USART_CR1_UE | USART_CR1_TE | USART_CR1_RE)) ==
          (USART_CR1_UE | USART_CR1_TE | USART_CR1_RE));
    CHECK((USART1->CR1 & (USART_CR1_M0 | USART_CR1_M1 | USART_CR1_PCE |
          USART_CR1_OVER8 | USART_CR1_FIFOEN)) == 0U);
    CHECK((USART1->CR2 & USART_CR2_STOP) == 0U);
    CHECK((USART1->CR3 & (USART_CR3_RTSE | USART_CR3_CTSE | USART_CR3_DMAR | USART_CR3_DMAT)) == 0U);
    CHECK((GPIOA->MODER & (GPIO_MODER_MODE9 | GPIO_MODER_MODE10)) ==
          (GPIO_MODER_MODE9_1 | GPIO_MODER_MODE10_1));
    CHECK(((GPIOA->AFR[1] >> 4U) & 0xffU) == 0x77U);
    CHECK((GPIOA->PUPDR & (GPIO_PUPDR_PUPD9 | GPIO_PUPDR_PUPD10)) ==
          (GPIO_PUPDR_PUPD9_0 | GPIO_PUPDR_PUPD10_0));
    CHECK(NVIC_GetPriority(USART1_IRQn) == 5U && NVIC_GetEnableIRQ(USART1_IRQn) == 1U);
    CHECK(uart_console_init());
    CHECK((USART1->CR1 & USART_CR1_RXNEIE_RXFNEIE) != 0U);
    receive_text("START\n");
    for (i = 0U; i < 6U; ++i) {
        CHECK(uart_console_get(&ch, &reset, &overflow, &error));
        CHECK(ch == "START\n"[i] && !reset && !overflow && !error);
    }

    /* FE with RXNE calls RxCplt before ErrorCallback inside the actual HAL.
       Error must remain visible until recovery, and the partial line is lost. */
    receive_text("STA");
    irq_flags(USART_ISR_FE | USART_ISR_RXNE_RXFNE, 'R');
    CHECK(huart1.RxState == HAL_UART_STATE_BUSY_RX && huart1.ErrorCode == HAL_UART_ERROR_NONE);
    CHECK(!uart_console_get(&ch, &reset, &overflow, &error) && reset && error);
    receive_text("T\nSTATUS\n");
    for (i = 0U; i < 7U; ++i) {
        CHECK(uart_console_get(&ch, &reset, &overflow, &error));
        CHECK(ch == "STATUS\n"[i] && !reset && !overflow && !error);
    }

    CHECK(uart_console_send("ABC")); uart_console_poll();
    CHECK(huart1.gState == HAL_UART_STATE_BUSY_TX && huart1.TxXferCount == 3U);
    CHECK(uart_console_send("TAIL"));
    irq_flags(USART_ISR_ORE, 0U); /* RX recovery must leave TX in progress. */
    CHECK(huart1.RxState == HAL_UART_STATE_BUSY_RX && huart1.TxXferCount == 3U);
    for (i = 0U; i < 3U; ++i) {
        uart_console_poll();
        irq_flags(USART_ISR_TXE_TXFNF, 0U);
        CHECK((uint8_t)USART1->TDR == "ABC"[i]);
    }
    irq_flags(USART_ISR_TXE_TXFNF, 0U); /* HAL switches TXEIE to TCIE on this IRQ. */
    CHECK(huart1.gState == HAL_UART_STATE_BUSY_TX && (USART1->CR1 & USART_CR1_TCIE) != 0U);
    uart_console_poll(); CHECK(huart1.TxXferCount == 0U); /* Still owns buffer until TC. */
    irq_flags(USART_ISR_TC, 0U); CHECK(huart1.gState == HAL_UART_STATE_READY);
    uart_console_poll(); CHECK(huart1.TxXferCount == 4U);
    for (i = 0U; i < 4U; ++i) {
        irq_flags(USART_ISR_TXE_TXFNF, 0U);
        CHECK((uint8_t)USART1->TDR == "TAIL"[i]);
    }
    irq_flags(USART_ISR_TXE_TXFNF, 0U);
    irq_flags(USART_ISR_TC, 0U);
    CHECK(huart1.gState == HAL_UART_STATE_READY);
    CHECK(!uart_console_get(&ch, &reset, &overflow, &error) && reset && error);
    receive_text("\nSTATUS\n");
    CHECK(uart_console_get(&ch, &reset, &overflow, &error) && ch == 'S');
    test_result = 0U;
    __BKPT(0);
}
