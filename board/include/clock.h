/* Clocks, caches and the microsecond counter. */
#ifndef CLOCK_H
#define CLOCK_H

#include <stdint.h>

/* CPU at 280 MHz from the 25 MHz oscillator. Also starts HAL_GetTick(). */
void clock_init(void);

/* Free-running, wraps around after 71 minutes. */
uint32_t clock_us(void);

void clock_wait_us(uint32_t time_us);

#endif
