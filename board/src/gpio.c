#include "gpio.h"

static void configure(GPIO_TypeDef *port, uint32_t pins, uint32_t mode, uint32_t function,
                      uint32_t speed)
{
    GPIO_InitTypeDef init = {
        .Pin = pins, .Mode = mode, .Pull = GPIO_NOPULL, .Speed = speed, .Alternate = function};
    HAL_GPIO_Init(port, &init);
}

void gpio_init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();
    __HAL_RCC_GPIOF_CLK_ENABLE();
    __HAL_RCC_GPIOG_CLK_ENABLE();
    __HAL_RCC_GPIOH_CLK_ENABLE();
}

void gpio_output(GPIO_TypeDef *port, uint32_t pins, bool level)
{
    gpio_write(port, pins, level);
    configure(port, pins, GPIO_MODE_OUTPUT_PP, 0, GPIO_SPEED_FREQ_LOW);
}

void gpio_input(GPIO_TypeDef *port, uint32_t pins)
{
    configure(port, pins, GPIO_MODE_INPUT, 0, GPIO_SPEED_FREQ_LOW);
}

void gpio_analog(GPIO_TypeDef *port, uint32_t pins)
{
    configure(port, pins, GPIO_MODE_ANALOG, 0, GPIO_SPEED_FREQ_LOW);
}

void gpio_alternate(GPIO_TypeDef *port, uint32_t pins, uint32_t function, uint32_t speed)
{
    configure(port, pins, GPIO_MODE_AF_PP, function, speed);
}

void gpio_alternate_open_drain(GPIO_TypeDef *port, uint32_t pins, uint32_t function)
{
    configure(port, pins, GPIO_MODE_AF_OD, function, GPIO_SPEED_FREQ_LOW);
}
