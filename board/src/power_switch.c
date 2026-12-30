#include "power_switch.h"

#include "clock.h"
#include "gpio.h"

#define STABLE_US 50000U /* the contacts of the switch bounce */

static uint32_t on_at; /* last time the switch was seen on */
static bool off;

void power_switch_init(void)
{
    gpio_output(PIN_PWR_HOLD, true);
    gpio_input(PIN_PWR_OFF);
    on_at = clock_us();
}

bool power_switch_is_off(void)
{
    const uint32_t now = clock_us();
    if (!gpio_read(PIN_PWR_OFF)) {
        on_at = now;
        off = false;
        gpio_write(PIN_PWR_HOLD, true);
    } else if (now - on_at >= STABLE_US) {
        off = true; /* stays: the clock wraps around */
    }
    return off;
}

void power_switch_release(void)
{
    gpio_write(PIN_PWR_HOLD, false);
}
