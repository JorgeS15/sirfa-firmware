/* Touch panel GT911, on the control bus I2C1. */
#ifndef TOUCH_H
#define TOUCH_H

#include <stdbool.h>
#include <stdint.h>

/* Starts the panel, starts it again if it stops answering, and asks it for news. It
 * uses I2C1, so call it often with measure_lock(). */
void touch_poll(void);

/* The last known state. The position stays after the finger leaves. */
bool touch_read(int32_t *x, int32_t *y);

#endif
