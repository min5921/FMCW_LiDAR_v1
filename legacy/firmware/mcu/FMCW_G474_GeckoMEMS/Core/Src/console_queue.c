#include "console_queue.h"

void console_queue_session(console_queue_t *q, bool online)
{
    q->rx_read = q->rx_write = q->rx_count = 0U;
    q->tx_read = q->tx_write = q->tx_count = 0U;
    q->discard_rx = q->rx_overflow = q->rx_error = false;
    q->online = online;
    ++q->generation;
}

void console_queue_rx_error(console_queue_t *q)
{
    q->rx_read = q->rx_write = q->rx_count = 0U;
    q->discard_rx = q->rx_error = true;
    ++q->generation;
}

void console_queue_receive(console_queue_t *q, const uint8_t *data, size_t length)
{
    size_t i;
    if (!q->online) return;
    for (i = 0U; i < length; ++i) {
        uint8_t ch = data[i];
        if (q->discard_rx) {
            if (ch == '\n') q->discard_rx = false;
            continue;
        }
        if (q->rx_count == CONSOLE_RX_CAPACITY) {
            /* Drop the broken stream, including the app's partial line. Never
               execute a command assembled across missing bytes. */
            q->rx_read = q->rx_write = q->rx_count = 0U;
            q->rx_overflow = true;
            q->discard_rx = ch != '\n';
            ++q->generation;
            continue;
        }
        q->rx[q->rx_write] = ch;
        q->rx_write = (q->rx_write + 1U) % CONSOLE_RX_CAPACITY;
        ++q->rx_count;
    }
}

bool console_queue_get(console_queue_t *q, char *ch)
{
    if (q->rx_count == 0U) return false;
    *ch = (char)q->rx[q->rx_read];
    q->rx_read = (q->rx_read + 1U) % CONSOLE_RX_CAPACITY;
    --q->rx_count;
    return true;
}

bool console_queue_send(console_queue_t *q, const uint8_t *data, size_t length)
{
    size_t i;
    /* Queue an entire response or none of it. The host serializes commands and
       waits for ACK/STATUS, so exhaustion indicates a stalled/flooded link. */
    if (!q->online || length > CONSOLE_TX_CAPACITY - q->tx_count) return false;
    for (i = 0U; i < length; ++i) {
        q->tx[q->tx_write] = data[i];
        q->tx_write = (q->tx_write + 1U) % CONSOLE_TX_CAPACITY;
    }
    q->tx_count += length;
    return true;
}

size_t console_queue_peek_tx(const console_queue_t *q, uint8_t *data, size_t capacity)
{
    size_t i, length = q->tx_count < capacity ? q->tx_count : capacity;
    for (i = 0U; i < length; ++i)
        data[i] = q->tx[(q->tx_read + i) % CONSOLE_TX_CAPACITY];
    return length;
}

void console_queue_commit_tx(console_queue_t *q, size_t length)
{
    if (length > q->tx_count) return;
    q->tx_read = (q->tx_read + length) % CONSOLE_TX_CAPACITY;
    q->tx_count -= length;
}
