/* The hardware behind the interface of the core, sirfa/hal.h. */
#ifndef READER_HAL_H
#define READER_HAL_H

#include "sirfa/hal.h"

/* Sets up the RF side of the board, with every supply off. */
void reader_hal_init(sirfa_hal_t *hal);

/* Keeps the state of the input supplies up to date. */
void reader_hal_poll(void);

#endif
