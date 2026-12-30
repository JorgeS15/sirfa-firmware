/* Pins of the STM32H7B3ZIT6Q, from the schematic SIRFA_MB. The names are the
 * nets of the schematic. JACK_DET_N, PWR_HOLD and PWR_OFF come after rev 0.8. Alternate functions: datasheet DS13139, tables 8 to 14. */
#ifndef PINS_H
#define PINS_H

#include "stm32h7xx_hal.h"

/* PINS_x groups lines that belong to one port. */

/* ---- Synthesizer ADF4371 ---- */
#define PIN_SYN_CE GPIOE, GPIO_PIN_2
#define PIN_SYN_MUXOUT GPIOE, GPIO_PIN_3
#define SYN_BUS_PORT GPIOB
#define SYN_CS_PIN GPIO_PIN_12
#define SYN_SCLK_PIN GPIO_PIN_13
#define SYN_SDIO_PIN GPIO_PIN_15

/* ---- RF control lines ---- */
#define TX_ATT_PORT GPIOD /* TX_ATT1 to TX_ATT6: PD8 to PD13 */
#define TX_ATT_SHIFT 8U
#define RX_ATT_PORT GPIOG /* RX_ATT1 to RX_ATT6: PG9 to PG14 */
#define RX_ATT_SHIFT 9U
#define PIN_FILT_SEL GPIOD, GPIO_PIN_14

/* ---- Supplies ---- */
#define PIN_BUCK_EN GPIOC, GPIO_PIN_11
#define PIN_BUCK_PG GPIOD, GPIO_PIN_15
#define PIN_BOOST_EN GPIOC, GPIO_PIN_10
#define PIN_BOOST_SYNC GPIOC, GPIO_PIN_8 /* TIM3_CH3, AF2 */
#define PIN_JACK_DET_N GPIOD, GPIO_PIN_7 /* low with the jack */
#define PIN_PWR_HOLD GPIOC, GPIO_PIN_9   /* high keeps +3V3_D on with the switch off */
#define PIN_PWR_OFF GPIOA, GPIO_PIN_10   /* high with the switch off */
#define PIN_ILIM_1A5 GPIOG, GPIO_PIN_7
#define PIN_ILIM_3A GPIOG, GPIO_PIN_8
#define PIN_CHG_INOK GPIOD, GPIO_PIN_0
#define PIN_CHG_STAT GPIOD, GPIO_PIN_1

/* ---- Control bus: I/O expander, secure element and touch ---- */
#define PINS_I2C GPIOB, (GPIO_PIN_6 | GPIO_PIN_7) /* I2C1 SCL and SDA, AF4 */
#define PIN_I2C_SCL GPIOB, GPIO_PIN_6
#define PIN_I2C_SDA GPIOB, GPIO_PIN_7
#define PIN_EXP_INT GPIOE, GPIO_PIN_4
#define PIN_EXP_RST GPIOE, GPIO_PIN_6
#define PIN_SE_RST GPIOE, GPIO_PIN_0

/* ---- Analog inputs ----
 * PC2_C and PC3_C have no digital function and need no setup.
 *   DET_TXC_VOUT  PA0    ADC1_INP16
 *   DET_RX_VOUT   PC2_C  ADC2_INP0
 *   DET_TXI_VOUT  PC3_C  ADC2_INP1
 *   USB_CC1       PC1    ADC12_INP11
 *   USB_CC2       PC4    ADC12_INP4
 *   DET_RX_TEMP   PA2    ADC1_INP14   not used yet
 *   DET_TXC_TEMP  PA3    ADC1_INP15   not used yet
 *   DET_TXI_TEMP  PF11   ADC1_INP2    not used yet */
#define PINS_ANALOG_A GPIOA, (GPIO_PIN_0 | GPIO_PIN_2 | GPIO_PIN_3)
#define PINS_ANALOG_C GPIOC, (GPIO_PIN_1 | GPIO_PIN_4)
#define PINS_ANALOG_F GPIOF, GPIO_PIN_11

/* ---- Flash MX25LM51245G on OCTOSPIM port 1 ---- */
#define PIN_OSPI_CLK GPIOB, GPIO_PIN_2                                         /* AF9 */
#define PIN_OSPI_NCS GPIOG, GPIO_PIN_6                                         /* AF10 */
#define PINS_OSPI_IO_LOW GPIOF, (GPIO_PIN_6 | GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_9) /* AF10 */

/* ---- USB ---- */
#define PINS_USB GPIOA, (GPIO_PIN_11 | GPIO_PIN_12)
#define PIN_USB_SEL GPIOC, GPIO_PIN_12

/* ---- Display ----
 * RGB565: R3 to R7, G2 to G7 and B3 to B7. The alternate function is 14, except:
 *   R3 PA15 (9), B3 PA8 (13), B5 PB5 (11), B7 PD2 (9) */
#define PINS_LCD_A_AF14 GPIOA, (GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7)    /* R4, G2, VSYNC */
#define PINS_LCD_B_AF14 GPIOB, (GPIO_PIN_8 | GPIO_PIN_10 | GPIO_PIN_11)  /* B6, G4, G5 */
#define PINS_LCD_C_AF14 GPIOC, (GPIO_PIN_0 | GPIO_PIN_6 | GPIO_PIN_7)    /* R5, HSYNC, G6 */
#define PINS_LCD_D_AF14 GPIOD, GPIO_PIN_3                                /* G7 */
#define PINS_LCD_E_AF14                                                                   \
    GPIOE, (GPIO_PIN_1 | GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 |          \
            GPIO_PIN_15) /* R6, G3, B4, DE, CLK, R7 */
#define PIN_LCD_R3 GPIOA, GPIO_PIN_15
#define PIN_LCD_B3 GPIOA, GPIO_PIN_8
#define PIN_LCD_B5 GPIOB, GPIO_PIN_5
#define PIN_LCD_B7 GPIOD, GPIO_PIN_2
#define PIN_LCD_BL GPIOE, GPIO_PIN_5 /* TIM15_CH1, AF4; more time high, less light */
#define PIN_LCD_DISP GPIOD, GPIO_PIN_4 /* high turns the backlight on */

/* ---- Touch ---- */
#define PIN_TP_RST GPIOD, GPIO_PIN_5
#define PIN_TP_INT GPIOD, GPIO_PIN_6

#endif
