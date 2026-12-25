/* The reader and the serial port, which run in a timer interrupt. The main loop is
 * left for the screen, which can then take its time to draw. */
#ifndef MEASURE_H
#define MEASURE_H

#include "sirfa/reader.h"

/* Loads the settings and starts the interrupt. */
void measure_init(void);

/* The main loop holds the lock while it uses the reader, the control bus (I2C1), the
 * external flash or snprintf() with floating point, which takes memory from the heap.
 * Keep it short, because the measurement waits. It does not nest. */
void measure_lock(void);
void measure_unlock(void);

/* Only with the lock held. */
reader_t *measure_reader(void);

/* Grows while the interrupt is alive. */
uint32_t measure_count(void);

#endif
