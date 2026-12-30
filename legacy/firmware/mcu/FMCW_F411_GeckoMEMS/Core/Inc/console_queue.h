#ifndef FMCW_CONSOLE_QUEUE_H
#define FMCW_CONSOLE_QUEUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CONSOLE_RX_CAPACITY 512U
#define CONSOLE_TX_CAPACITY 1024U

/* The adapter serializes these operations against the USART1 interrupt only.
   No scan callback or UART transfer operation belongs in this queue. */
typedef struct {
    uint8_t rx[CONSOLE_RX_CAPACITY];
    uint8_t tx[CONSOLE_TX_CAPACITY];
    size_t rx_read, rx_write, rx_count;
    size_t tx_read, tx_write, tx_count;
    uint32_t generation;
    bool online, discard_rx, rx_overflow, rx_error;
} console_queue_t;

void console_queue_session(console_queue_t *q, bool online);
void console_queue_receive(console_queue_t *q, const uint8_t *data, size_t length);
/* Invalidate partial/queued commands after framing/noise/overrun errors. */
void console_queue_rx_error(console_queue_t *q);
bool console_queue_get(console_queue_t *q, char *ch);
bool console_queue_send(console_queue_t *q, const uint8_t *data, size_t length);
size_t console_queue_peek_tx(const console_queue_t *q, uint8_t *data, size_t capacity);
void console_queue_commit_tx(console_queue_t *q, size_t length);

#endif
