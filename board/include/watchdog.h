/* Restarts the reader, with the RF supplies off, if the program stops. */
#ifndef WATCHDOG_H
#define WATCHDOG_H

#include <stdbool.h>

void watchdog_init(void);
void watchdog_feed(void);

/* True if the watchdog caused the last restart. */
bool watchdog_restarted(void);

#endif
