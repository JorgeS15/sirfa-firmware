/* Errors that leave no way to go on. */
#ifndef FATAL_H
#define FATAL_H

#include "stm32h7xx_hal.h"

/* Turns the RF supplies off and stops. The watchdog then restarts the reader. */
_Noreturn void fatal(void);

static inline void check(HAL_StatusTypeDef status)
{
    if (status != HAL_OK) {
        fatal();
    }
}

#endif
