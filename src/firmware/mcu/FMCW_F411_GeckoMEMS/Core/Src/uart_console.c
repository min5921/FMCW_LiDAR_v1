#include "uart_console.h"
#include "console_queue.h"
#include "usart.h"
#include <string.h>

_Static_assert(CONSOLE_TX_Pin == GPIO_PIN_9 && CONSOLE_RX_Pin == GPIO_PIN_10,
    "Keep USART1 on PA9/PA10; PA3 is the power relay");

static console_queue_t queue;
static uint32_t read_generation;
static uint8_t rx_byte;
/* HAL owns this storage until TC (the last stop bit), not merely TXE. */
static uint8_t tx_packet[64];
static volatile bool rx_armed, tx_busy;

static uint32_t lock_uart(void)
{
    uint32_t enabled = NVIC_GetEnableIRQ(USART1_IRQn);
    NVIC_DisableIRQ(USART1_IRQn);
    __DSB();
    __ISB();
    return enabled;
}

static void unlock_uart(uint32_t enabled)
{
    __DMB();
    if (enabled != 0U) NVIC_EnableIRQ(USART1_IRQn);
}

static bool arm_rx(void)
{
    rx_armed = HAL_UART_Receive_IT(&huart1, &rx_byte, 1U) == HAL_OK;
    return rx_armed;
}

bool uart_console_init(void)
{
    uint32_t lock = lock_uart();
    bool ready = huart1.Instance == USART1 && huart1.Init.BaudRate == 115200U &&
        huart1.Init.WordLength == UART_WORDLENGTH_8B &&
        huart1.Init.StopBits == UART_STOPBITS_1 && huart1.Init.Parity == UART_PARITY_NONE &&
        huart1.Init.Mode == UART_MODE_TX_RX && huart1.Init.HwFlowCtl == UART_HWCONTROL_NONE;
    if (ready) {
        console_queue_session(&queue, true);
        read_generation = queue.generation;
        tx_busy = false;
        /* No DMA is configured: this clears stale RX flags/data without waiting. */
        ready = HAL_UART_AbortReceive(&huart1) == HAL_OK && arm_rx();
    }
    unlock_uart(lock);
    return ready;
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *uart)
{
    if (uart != &huart1) return;
    rx_armed = false;
    /* HAL calls RxCplt before ErrorCallback for a received byte with FE/NE/ORE.
       Rearming here would clear ErrorCode before HAL finishes error handling. */
    if (uart->ErrorCode != HAL_UART_ERROR_NONE) return;
    console_queue_receive(&queue, &rx_byte, 1U);
    if (!arm_rx()) console_queue_rx_error(&queue);
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *uart)
{
    if (uart != &huart1) return;
    console_queue_rx_error(&queue);
    rx_armed = false;
    /* Recover receive only; an in-flight TX buffer must remain untouched. */
    if (HAL_UART_AbortReceive(uart) == HAL_OK) (void)arm_rx();
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *uart)
{
    if (uart == &huart1) tx_busy = false;
}

void uart_console_poll(void)
{
    uint32_t lock = lock_uart();
    if (queue.online && !rx_armed) (void)arm_rx();
    if (queue.online && !tx_busy) {
        size_t length = console_queue_peek_tx(&queue, tx_packet, sizeof(tx_packet));
        if (length != 0U && HAL_UART_Transmit_IT(&huart1, tx_packet, (uint16_t)length) == HAL_OK) {
            tx_busy = true;
            console_queue_commit_tx(&queue, length);
        }
    }
    unlock_uart(lock);
}

bool uart_console_get(char *ch, bool *reset_line, bool *rx_overflow, bool *rx_error)
{
    uint32_t lock = lock_uart();
    bool got;
    *reset_line = read_generation != queue.generation;
    read_generation = queue.generation;
    *rx_overflow = queue.rx_overflow;
    *rx_error = queue.rx_error;
    queue.rx_overflow = queue.rx_error = false;
    got = console_queue_get(&queue, ch);
    unlock_uart(lock);
    return got;
}

bool uart_console_send(const char *text)
{
    size_t length = strlen(text);
    uint32_t lock = lock_uart();
    bool sent = read_generation == queue.generation &&
        console_queue_send(&queue, (const uint8_t *)text, length);
    unlock_uart(lock);
    return sent;
}

bool uart_console_current(void)
{
    uint32_t lock = lock_uart();
    bool current = queue.online && read_generation == queue.generation;
    unlock_uart(lock);
    return current;
}
