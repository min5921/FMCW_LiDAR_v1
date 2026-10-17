#ifndef TEST_USART_H
#define TEST_USART_H
#include "main.h"
#define GPIO_PIN_9 (1U << 9)
#define GPIO_PIN_10 (1U << 10)
#define CONSOLE_TX_Pin GPIO_PIN_9
#define CONSOLE_RX_Pin GPIO_PIN_10

enum { HAL_OK, HAL_ERROR, HAL_BUSY };
typedef int HAL_StatusTypeDef;
enum { UART_WORDLENGTH_8B = 0, UART_STOPBITS_1 = 0, UART_PARITY_NONE = 0,
       UART_MODE_TX_RX = 12, UART_HWCONTROL_NONE = 0, HAL_UART_ERROR_NONE = 0,
       HAL_UART_ERROR_FE = 4, HAL_UART_ERROR_ORE = 8 };
#define USART1 ((void *)0x40013800)
typedef struct {
    void *Instance;
    struct { uint32_t BaudRate, WordLength, StopBits, Parity, Mode, HwFlowCtl; } Init;
    uint32_t ErrorCode;
} UART_HandleTypeDef;
extern UART_HandleTypeDef huart1;
HAL_StatusTypeDef HAL_UART_Receive_IT(UART_HandleTypeDef *, uint8_t *, uint16_t);
HAL_StatusTypeDef HAL_UART_Transmit_IT(UART_HandleTypeDef *, const uint8_t *, uint16_t);
HAL_StatusTypeDef HAL_UART_AbortReceive(UART_HandleTypeDef *);
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *);
void HAL_UART_ErrorCallback(UART_HandleTypeDef *);
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *);
#endif
