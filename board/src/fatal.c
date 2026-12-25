#include "fatal.h"

#include "gpio.h"

_Noreturn void fatal(void)
{
    __disable_irq();
    gpio_write(PIN_SYN_CE, false);
    gpio_write(PIN_BOOST_EN, false);
    gpio_write(PIN_BUCK_EN, false);
    /* In reset, the I/O expander leaves the enable lines to their pull-downs. */
    gpio_write(PIN_EXP_RST, false);
    for (;;) {
    }
}
