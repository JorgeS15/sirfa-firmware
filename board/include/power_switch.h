/* ON/OFF switch. It only asks: the MCU keeps its own supply on until the RF chain is
 * off in the right order and the settings are saved. */
#ifndef POWER_SWITCH_H
#define POWER_SWITCH_H

#include <stdbool.h>

/* Keeps the supply on from now on. Call it as early as possible. */
void power_switch_init(void);

/* True while the switch has been off for 50 ms or more. */
bool power_switch_is_off(void);

/* Releases the supply. The reader goes off, unless the switch is on again. */
void power_switch_release(void);

#endif
