/* Executes the actual early-safe hook and CubeMX GPIO initialization. */
#include "board_g474.h"
#include "gpio.h"
#include "main.h"

volatile uint32_t power_gpio_result;
uint32_t SystemCoreClock = 16000000U;

void Error_Handler(void)
{
    power_gpio_result |= 0x80000000U;
    __asm volatile ("bkpt #0");
    for (;;) {}
}

static uint32_t check_pins(void)
{
    uint32_t errors = 0U;
    if ((GPIOA->MODER & GPIO_MODER_MODE3) != GPIO_MODER_MODE3_0 ||
        (GPIOA->OTYPER & GECKO_POWER_Pin) != 0U ||
        (GPIOA->PUPDR & GPIO_PUPDR_PUPD3) != GPIO_PUPDR_PUPD3_0 ||
        (GPIOA->ODR & GECKO_POWER_Pin) == 0U) errors |= 1U;
    if ((GPIOB->MODER & GPIO_MODER_MODE12) != GPIO_MODER_MODE12_0 ||
        (GPIOB->OTYPER & GECKO_ENABLE_Pin) == 0U ||
        (GPIOB->ODR & GECKO_ENABLE_Pin) == 0U) errors |= 2U;
    return errors;
}

void power_gpio_test(void)
{
    scan_port_t port = board_scan_port();
    board_early_safe_pins();
    power_gpio_result = check_pins();
    MX_GPIO_Init();
    power_gpio_result |= check_pins() << 4U;
    port.power(port.context, true);
    if ((GPIOA->ODR & GECKO_POWER_Pin) != 0U) power_gpio_result |= 0x100U;
    port.power(port.context, false);
    if ((GPIOA->ODR & GECKO_POWER_Pin) == 0U) power_gpio_result |= 0x200U;
    __asm volatile ("bkpt #0");
    for (;;) {}
}
