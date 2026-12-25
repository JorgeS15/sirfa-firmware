/* Short names for the few GPIO operations of the board. */
#ifndef GPIO_H
#define GPIO_H

#include <stdbool.h>

#include "pins.h"

/* Clocks of every port in use. */
void gpio_init(void);

/* The level is written before the pin becomes an output. */
void gpio_output(GPIO_TypeDef *port, uint32_t pins, bool level);
void gpio_input(GPIO_TypeDef *port, uint32_t pins);
void gpio_analog(GPIO_TypeDef *port, uint32_t pins);
void gpio_alternate(GPIO_TypeDef *port, uint32_t pins, uint32_t function, uint32_t speed);
void gpio_alternate_open_drain(GPIO_TypeDef *port, uint32_t pins, uint32_t function);

static inline void gpio_write(GPIO_TypeDef *port, uint32_t pins, bool level)
{
    port->BSRR = level ? pins : pins << 16U;
}

static inline bool gpio_read(GPIO_TypeDef *port, uint32_t pin)
{
    return (port->IDR & pin) != 0U;
}

#endif
