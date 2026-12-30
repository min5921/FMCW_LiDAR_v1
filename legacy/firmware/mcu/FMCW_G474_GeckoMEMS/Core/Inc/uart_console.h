#ifndef FMCW_UART_CONSOLE_H
#define FMCW_UART_CONSOLE_H

#include <stdbool.h>

/* Main-loop API. USART1 is configured by CubeMX: PA9 TX, PA10 RX, 115200 8-N-1.
   RX/TX use interrupts; scan interrupts remain higher priority. */
bool uart_console_init(void);
void uart_console_poll(void);
bool uart_console_get(char *ch, bool *reset_line, bool *rx_overflow, bool *rx_error);
bool uart_console_current(void);
bool uart_console_send(const char *text);

#endif
