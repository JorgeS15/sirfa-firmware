/* Input supplies: DC jack or USB-C. */
#ifndef SUPPLY_H
#define SUPPLY_H

#include <stdbool.h>

/* Needs analog_init(). */
void supply_init(void);

/* Reads the jack and the USB-C source and sets the input limit of the charger.
 * Call it often: it keeps its own pace. */
void supply_poll(void);

/* True with the jack, or with a USB-C source of 3 A: enough for the RF chain. */
bool supply_ok(void);

#endif
