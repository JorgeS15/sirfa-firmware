#include "watchdog.h"

#include "fatal.h"

/* 32 kHz / 32 = 1 kHz. The longest thing the reader does in one go is to erase a
 * sector of the external flash, 0.4 s. */
#define TIMEOUT_MS 4000U

static IWDG_HandleTypeDef watchdog;
static bool restarted;

void watchdog_init(void)
{
    restarted = __HAL_RCC_GET_FLAG(RCC_FLAG_IWDG1RST) != 0U;
    __HAL_RCC_CLEAR_RESET_FLAGS();
    __HAL_DBGMCU_FREEZE_IWDG1(); /* while a debugger has the CPU stopped */
    watchdog = (IWDG_HandleTypeDef){.Instance = IWDG1,
                                    .Init = {.Prescaler = IWDG_PRESCALER_32,
                                             .Reload = TIMEOUT_MS - 1U,
                                             .Window = IWDG_WINDOW_DISABLE}};
    check(HAL_IWDG_Init(&watchdog));
}

void watchdog_feed(void)
{
    (void)HAL_IWDG_Refresh(&watchdog);
}

bool watchdog_restarted(void)
{
    return restarted;
}
