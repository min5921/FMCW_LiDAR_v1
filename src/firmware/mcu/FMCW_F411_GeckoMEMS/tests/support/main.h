#ifndef TEST_UART_MAIN_H
#define TEST_UART_MAIN_H
#include <stdint.h>
enum { USART1_IRQn = 37 };
uint32_t NVIC_GetEnableIRQ(int irq);
void NVIC_DisableIRQ(int irq);
void NVIC_EnableIRQ(int irq);
#define __DSB() ((void)0)
#define __ISB() ((void)0)
#define __DMB() ((void)0)
#endif
