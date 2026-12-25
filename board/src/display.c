/* The LTDC reads the image from the memory all the time and sends it to the panel.
 *
 * The documents of the module do not name the controller of its panel. The times below
 * are the typical ones of the ST7262 (datasheet V0.3, section 7.3.4), which Waveshare
 * lists for another 4.3 inch display of 800 x 480. Confirm them with the real module. */
#include "display.h"

#include <string.h>

#include "fatal.h"
#include "gpio.h"

#define WIDTH 800U
#define HEIGHT 480U

/* In pixels and in lines, the same for both. With the 25.3 MHz pixel clock of clock.c,
 * 820 x 500 gives 61.6 images per second. */
#define SYNC 4U
#define BACK_PORCH 8U
#define FRONT_PORCH 8U

/* The module filters the PWM with 10 kohm and 1 uF. */
#define BACKLIGHT_HZ 20000U
#define BACKLIGHT_STEPS 100U

/* The linker script keeps the section .image for it. */
static uint16_t image[HEIGHT][WIDTH] __attribute__((section(".image"), aligned(32)));

static LTDC_HandleTypeDef ltdc;

static void pins_init(void)
{
    const uint32_t fast = GPIO_SPEED_FREQ_HIGH;
    gpio_alternate(PINS_LCD_A_AF14, GPIO_AF14_LTDC, fast);
    gpio_alternate(PINS_LCD_B_AF14, GPIO_AF14_LTDC, fast);
    gpio_alternate(PINS_LCD_C_AF14, GPIO_AF14_LTDC, fast);
    gpio_alternate(PINS_LCD_D_AF14, GPIO_AF14_LTDC, fast);
    gpio_alternate(PINS_LCD_E_AF14, GPIO_AF14_LTDC, fast);
    gpio_alternate(PIN_LCD_R3, GPIO_AF9_LTDC, fast);
    gpio_alternate(PIN_LCD_B3, GPIO_AF13_LTDC, fast);
    gpio_alternate(PIN_LCD_B5, GPIO_AF11_LTDC, fast);
    gpio_alternate(PIN_LCD_B7, GPIO_AF9_LTDC, fast);
}

static void ltdc_init(void)
{
    __HAL_RCC_LTDC_CLK_ENABLE();
    ltdc = (LTDC_HandleTypeDef){
        .Instance = LTDC,
        .Init = {.HSPolarity = LTDC_HSPOLARITY_AL,
                 .VSPolarity = LTDC_VSPOLARITY_AL,
                 /* The bit is about "not data enable": DE itself is high with data. */
                 .DEPolarity = LTDC_DEPOLARITY_AL,
                 /* Data changes at the falling edge and the panel reads it at the rising
                  * one, as in the examples of Waveshare. */
                 .PCPolarity = LTDC_PCPOLARITY_IIPC,
                 .HorizontalSync = SYNC - 1U,
                 .VerticalSync = SYNC - 1U,
                 .AccumulatedHBP = SYNC + BACK_PORCH - 1U,
                 .AccumulatedVBP = SYNC + BACK_PORCH - 1U,
                 .AccumulatedActiveW = SYNC + BACK_PORCH + WIDTH - 1U,
                 .AccumulatedActiveH = SYNC + BACK_PORCH + HEIGHT - 1U,
                 .TotalWidth = SYNC + BACK_PORCH + WIDTH + FRONT_PORCH - 1U,
                 .TotalHeigh = SYNC + BACK_PORCH + HEIGHT + FRONT_PORCH - 1U}};
    check(HAL_LTDC_Init(&ltdc));

    LTDC_LayerCfgTypeDef layer = {.WindowX0 = 0,
                                  .WindowX1 = WIDTH,
                                  .WindowY0 = 0,
                                  .WindowY1 = HEIGHT,
                                  .PixelFormat = LTDC_PIXEL_FORMAT_RGB565,
                                  .Alpha = 255,
                                  .BlendingFactor1 = LTDC_BLENDING_FACTOR1_CA,
                                  .BlendingFactor2 = LTDC_BLENDING_FACTOR2_CA,
                                  .FBStartAdress = (uint32_t)image,
                                  .ImageWidth = WIDTH,
                                  .ImageHeight = HEIGHT};
    check(HAL_LTDC_ConfigLayer(&ltdc, &layer, LTDC_LAYER_1));
}

/* TIM15 channel 1. More time high gives less light. */
static void backlight_init(void)
{
    __HAL_RCC_TIM15_CLK_ENABLE();
    TIM15->PSC = 2U * HAL_RCC_GetPCLK2Freq() / (BACKLIGHT_HZ * BACKLIGHT_STEPS) - 1U;
    TIM15->ARR = BACKLIGHT_STEPS - 1U;
    TIM15->CCR1 = BACKLIGHT_STEPS;
    TIM15->CCMR1 = (6U << TIM_CCMR1_OC1M_Pos) | TIM_CCMR1_OC1PE; /* PWM mode 1 */
    TIM15->CCER = TIM_CCER_CC1E;
    TIM15->BDTR = TIM_BDTR_MOE;
    TIM15->EGR = TIM_EGR_UG;
    TIM15->CR1 = TIM_CR1_ARPE | TIM_CR1_CEN;
    gpio_alternate(PIN_LCD_BL, GPIO_AF4_TIM15, GPIO_SPEED_FREQ_LOW);
}

void display_init(void)
{
    gpio_output(PIN_LCD_DISP, false); /* the module has a pull-up that turns it on */
    memset(image, 0xFF, sizeof image);
    SCB_CleanDCache_by_Addr(image, (int32_t)sizeof image);
    backlight_init();
    pins_init();
    ltdc_init();
}

void display_copy(uint32_t left, uint32_t top, uint32_t right, uint32_t bottom,
                  const uint16_t *pixels)
{
    const uint32_t width = right - left + 1U;
    for (uint32_t y = top; y <= bottom; y++) {
        uint16_t *row = &image[y][left];
        memcpy(row, pixels, width * sizeof *row);
        SCB_CleanDCache_by_Addr(row, (int32_t)(width * sizeof *row)); /* the LTDC reads the RAM */
        pixels += width;
    }
}

void display_set_brightness(uint8_t percent)
{
    TIM15->CCR1 = BACKLIGHT_STEPS - percent;
    gpio_write(PIN_LCD_DISP, true);
}
