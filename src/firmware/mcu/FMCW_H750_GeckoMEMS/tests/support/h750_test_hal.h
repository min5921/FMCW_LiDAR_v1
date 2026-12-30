#ifndef H750_TEST_HAL_H
#define H750_TEST_HAL_H
#include <stdint.h>
#include <stddef.h>
typedef struct __UART_HandleTypeDef { uint32_t ErrorCode; } UART_HandleTypeDef;
typedef enum { HAL_OK, HAL_ERROR } HAL_StatusTypeDef;
#define HAL_UART_ERROR_NONE 0U
#define __DMB() ((void)0)
#define __disable_irq() ((void)0)
#define __enable_irq() ((void)0)
#define __get_PRIMASK() 0U
#define __HAL_UART_CLEAR_OREFLAG(uart) ((void)(uart))
HAL_StatusTypeDef HAL_UART_Receive_IT(UART_HandleTypeDef *uart, uint8_t *data, uint16_t size);
HAL_StatusTypeDef HAL_UART_AbortReceive(UART_HandleTypeDef *uart);
HAL_StatusTypeDef HAL_UART_Transmit(UART_HandleTypeDef *uart, uint8_t *data, uint16_t size, uint32_t timeout);
#endif
