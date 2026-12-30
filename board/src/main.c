/* SIRFA reader. docs/board.md explains how the program is organized. */
#include "clock.h"
#include "gpio.h"
#include "i2c_bus.h"
#include "measure.h"
#include "power_switch.h"
#include "screen.h"
#include "watchdog.h"

#define EXPANDER_RESET_US 10U /* PCAL6416A: 30 ns at least */

/* The MCU can restart alone, without a power cycle, and find the I/O expander with
 * the supplies still on. Its reset turns them off before anything else. */
static void turn_supplies_off(void)
{
    gpio_output(PIN_SYN_CE, false);
    gpio_output(PIN_BOOST_EN, false);
    gpio_output(PIN_BUCK_EN, false);
    gpio_output(PIN_EXP_RST, false);
    clock_wait_us(EXPANDER_RESET_US);
    gpio_write(PIN_EXP_RST, true);
    clock_wait_us(EXPANDER_RESET_US);
}

int main(void)
{
    clock_init();
    gpio_init();
    power_switch_init();
    turn_supplies_off();
    gpio_output(PIN_SE_RST, false); /* the STSAFE-A110 is not used yet */
    watchdog_init();
    i2c_bus_init();
    measure_init();
    screen_init();

    uint32_t seen = measure_count();
    for (;;) {
        const uint32_t now = measure_count();
        if (now != seen) { /* both the interrupt and this loop are alive */
            seen = now;
            watchdog_feed();
        }
        screen_poll();
        __WFI();
    }
}
