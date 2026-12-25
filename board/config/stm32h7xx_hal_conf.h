/* Drivers of the ST HAL that the reader uses. Based on the template of ST. */
#ifndef STM32H7XX_HAL_CONF_H
#define STM32H7XX_HAL_CONF_H

#define HAL_MODULE_ENABLED
#define HAL_ADC_MODULE_ENABLED
#define HAL_CORTEX_MODULE_ENABLED
#define HAL_DMA_MODULE_ENABLED
#define HAL_EXTI_MODULE_ENABLED
#define HAL_FLASH_MODULE_ENABLED
#define HAL_GPIO_MODULE_ENABLED
#define HAL_I2C_MODULE_ENABLED
#define HAL_IWDG_MODULE_ENABLED
#define HAL_LTDC_MODULE_ENABLED
#define HAL_MDMA_MODULE_ENABLED
#define HAL_OSPI_MODULE_ENABLED
#define HAL_PWR_MODULE_ENABLED
#define HAL_RCC_MODULE_ENABLED
#define HAL_RNG_MODULE_ENABLED

#define HSE_VALUE 25000000UL
#define HSE_STARTUP_TIMEOUT 100UL
#define CSI_VALUE 4000000UL
#define HSI_VALUE 64000000UL
#define LSE_VALUE 32768UL
#define LSE_STARTUP_TIMEOUT 5000UL
#define LSI_VALUE 32000UL
#define EXTERNAL_CLOCK_VALUE 12288000UL

#define VDD_VALUE 3300UL
#define TICK_INT_PRIORITY 0UL /* the highest: the HAL timeouts work inside interrupts */
#define USE_RTOS 0
#define USE_SPI_CRC 0U

#include "stm32h7xx_hal_rcc.h"
#include "stm32h7xx_hal_gpio.h"
#include "stm32h7xx_hal_dma.h"
#include "stm32h7xx_hal_mdma.h"
#include "stm32h7xx_hal_exti.h"
#include "stm32h7xx_hal_cortex.h"
#include "stm32h7xx_hal_adc.h"
#include "stm32h7xx_hal_flash.h"
#include "stm32h7xx_hal_i2c.h"
#include "stm32h7xx_hal_iwdg.h"
#include "stm32h7xx_hal_ltdc.h"
#include "stm32h7xx_hal_ospi.h"
#include "stm32h7xx_hal_pwr.h"
#include "stm32h7xx_hal_rng.h"

#define assert_param(expr) ((void)0U)

#endif
