#include "fatal.h"

#include "gpio.h"

_Noreturn void fatal(void)
{
    __disable_irq();
    /* Every line that goes to the RF board stays low while its supplies fall. */
    gpio_write(PIN_SYN_CE, false);
    gpio_write(SYN_BUS_PORT, SYN_CS_PIN | SYN_SCLK_PIN | SYN_SDIO_PIN, false);
    gpio_write(TX_ATT_PORT, 0x3FU << TX_ATT_SHIFT, false);
    gpio_write(RX_ATT_PORT, 0x3FU << RX_ATT_SHIFT, false);
    gpio_write(PIN_FILT_SEL, false);
    gpio_write(PIN_BOOST_EN, false);
    gpio_write(PIN_BUCK_EN, false);
    /* In reset, the I/O expander leaves the enable lines to their pull-downs. */
    gpio_write(PIN_EXP_RST, false);
    for (;;) {
    }
}
