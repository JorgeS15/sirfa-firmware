/* Clock tree, from the 25 MHz oscillator ATX-H11 (HSE in bypass):
 *
 *   PLL1  25 / 5 x 112 = 560 MHz   P/2  = 280 MHz  CPU, AXI and AHB
 *   PLL2  25 / 5 x 80  = 400 MHz   P/16 = 25 MHz   ADC1 and ADC2
 *   PLL3  25 / 5 x 96  = 480 MHz   Q/10 = 48 MHz   USB
 *                                  R/19 = 25.3 MHz  pixel clock of the display
 *   HSI48                                          random numbers
 *
 * The four APB buses run at 140 MHz and their timers at 280 MHz. */
#include "clock.h"

#include "fatal.h"
#include "stm32h7xx_hal.h"

static void supply_and_voltage(void)
{
    /* VCAP is tied to VFBSMPS: the SMPS feeds the core directly. */
    check(HAL_PWREx_ConfigSupply(PWR_DIRECT_SMPS_SUPPLY));
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE0);
    while (!__HAL_PWR_GET_FLAG(PWR_FLAG_VOSRDY)) {
    }
}

static void system_clock(void)
{
    RCC_OscInitTypeDef oscillators = {
        .OscillatorType = RCC_OSCILLATORTYPE_HSE | RCC_OSCILLATORTYPE_HSI48,
        .HSEState = RCC_HSE_BYPASS,
        .HSI48State = RCC_HSI48_ON,
        .PLL = {.PLLState = RCC_PLL_ON,
                .PLLSource = RCC_PLLSOURCE_HSE,
                .PLLM = 5,
                .PLLN = 112,
                .PLLP = 2,
                .PLLQ = 4,
                .PLLR = 2,
                .PLLRGE = RCC_PLL1VCIRANGE_2,
                .PLLVCOSEL = RCC_PLL1VCOWIDE,
                .PLLFRACN = 0},
    };
    check(HAL_RCC_OscConfig(&oscillators));

    RCC_ClkInitTypeDef buses = {
        .ClockType = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_PCLK1 |
                     RCC_CLOCKTYPE_PCLK2 | RCC_CLOCKTYPE_D1PCLK1 | RCC_CLOCKTYPE_D3PCLK1,
        .SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK,
        .SYSCLKDivider = RCC_SYSCLK_DIV1,
        .AHBCLKDivider = RCC_HCLK_DIV1,
        .APB1CLKDivider = RCC_APB1_DIV2,
        .APB2CLKDivider = RCC_APB2_DIV2,
        .APB3CLKDivider = RCC_APB3_DIV2,
        .APB4CLKDivider = RCC_APB4_DIV2,
    };
    /* 6 wait states: 252 to 280 MHz at VOS0 (table in stm32h7xx_ll_utils.c). */
    check(HAL_RCC_ClockConfig(&buses, FLASH_LATENCY_6));
}

static void peripheral_clocks(void)
{
    RCC_PeriphCLKInitTypeDef clocks = {
        .PeriphClockSelection = RCC_PERIPHCLK_ADC | RCC_PERIPHCLK_USB | RCC_PERIPHCLK_RNG |
                                RCC_PERIPHCLK_OSPI | RCC_PERIPHCLK_I2C1,
        .PLL2 = {.PLL2M = 5,
                 .PLL2N = 80,
                 .PLL2P = 16,
                 .PLL2Q = 8,
                 .PLL2R = 8,
                 .PLL2RGE = RCC_PLL2VCIRANGE_2,
                 .PLL2VCOSEL = RCC_PLL2VCOWIDE,
                 .PLL2FRACN = 0},
        .PLL3 = {.PLL3M = 5,
                 .PLL3N = 96,
                 .PLL3P = 10,
                 .PLL3Q = 10,
                 .PLL3R = 19,
                 .PLL3RGE = RCC_PLL3VCIRANGE_2,
                 .PLL3VCOSEL = RCC_PLL3VCOWIDE,
                 .PLL3FRACN = 0},
        .AdcClockSelection = RCC_ADCCLKSOURCE_PLL2,
        .UsbClockSelection = RCC_USBCLKSOURCE_PLL3,
        .RngClockSelection = RCC_RNGCLKSOURCE_HSI48,
        .OspiClockSelection = RCC_OSPICLKSOURCE_HCLK,
        .I2c123ClockSelection = RCC_I2C123CLKSOURCE_HSI,
    };
    check(HAL_RCCEx_PeriphCLKConfig(&clocks));
}

/* TIM2 counts microseconds, with 32 bits. */
static void microsecond_counter(void)
{
    __HAL_RCC_TIM2_CLK_ENABLE();
    TIM2->PSC = 2U * HAL_RCC_GetPCLK1Freq() / 1000000U - 1U;
    TIM2->ARR = UINT32_MAX;
    TIM2->EGR = TIM_EGR_UG;
    TIM2->CR1 = TIM_CR1_CEN;
}

void clock_init(void)
{
    SCB_EnableICache();
    SCB_EnableDCache();
    check(HAL_Init());
    __HAL_RCC_SYSCFG_CLK_ENABLE();
    supply_and_voltage();
    system_clock();
    peripheral_clocks();
    microsecond_counter();
}

uint32_t clock_us(void)
{
    return TIM2->CNT;
}

void clock_wait_us(uint32_t time_us)
{
    const uint32_t start = clock_us();
    while (clock_us() - start < time_us) {
    }
}
