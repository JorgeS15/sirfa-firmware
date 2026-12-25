/* Handlers of the CPU itself. Those of the peripherals are with their drivers. */
#include "fatal.h"

void SysTick_Handler(void)
{
    HAL_IncTick();
}

void NMI_Handler(void)
{
    fatal();
}

void HardFault_Handler(void)
{
    fatal();
}

void MemManage_Handler(void)
{
    fatal();
}

void BusFault_Handler(void)
{
    fatal();
}

void UsageFault_Handler(void)
{
    fatal();
}
