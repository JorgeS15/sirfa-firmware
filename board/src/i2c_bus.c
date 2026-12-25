#include "i2c_bus.h"

#include "clock.h"
#include "gpio.h"

#define TIMEOUT_MS 5U

/* From the 64 MHz HSI, in units of 62.5 ns: SCL low for 23 and high for 13, data
 * setup of 8 and hold of 2. With the edges this gives a little under 400 kHz. */
#define TIMING                                                                                \
    ((3U << I2C_TIMINGR_PRESC_Pos) | (7U << I2C_TIMINGR_SCLDEL_Pos) |                         \
     (2U << I2C_TIMINGR_SDADEL_Pos) | (12U << I2C_TIMINGR_SCLH_Pos) |                         \
     (22U << I2C_TIMINGR_SCLL_Pos))

static I2C_HandleTypeDef bus;

/* A device that was reset in the middle of a byte can hold SDA low. Nine clocks
 * make it let go. */
static void release_bus(void)
{
    const GPIO_InitTypeDef lines = {.Pin = GPIO_PIN_6 | GPIO_PIN_7,
                                    .Mode = GPIO_MODE_OUTPUT_OD,
                                    .Pull = GPIO_NOPULL,
                                    .Speed = GPIO_SPEED_FREQ_LOW};
    gpio_write(PINS_I2C, true);
    HAL_GPIO_Init(GPIOB, &lines);
    for (int i = 0; i < 9; i++) {
        gpio_write(PIN_I2C_SCL, false);
        clock_wait_us(5);
        gpio_write(PIN_I2C_SCL, true);
        clock_wait_us(5);
    }
    /* STOP condition */
    gpio_write(PIN_I2C_SCL, false);
    gpio_write(PIN_I2C_SDA, false);
    clock_wait_us(5);
    gpio_write(PIN_I2C_SCL, true);
    clock_wait_us(5);
    gpio_write(PIN_I2C_SDA, true);
    clock_wait_us(5);
}

void i2c_bus_init(void)
{
    release_bus();
    gpio_alternate_open_drain(PINS_I2C, GPIO_AF4_I2C1);
    __HAL_RCC_I2C1_CLK_ENABLE();
    __HAL_RCC_I2C1_FORCE_RESET();
    __HAL_RCC_I2C1_RELEASE_RESET();
    bus = (I2C_HandleTypeDef){.Instance = I2C1,
                              .Init = {.Timing = TIMING,
                                       .AddressingMode = I2C_ADDRESSINGMODE_7BIT,
                                       .DualAddressMode = I2C_DUALADDRESS_DISABLE,
                                       .GeneralCallMode = I2C_GENERALCALL_DISABLE,
                                       .NoStretchMode = I2C_NOSTRETCH_DISABLE}};
    /* If this fails, so do the transfers, and each user reports it. */
    (void)HAL_I2C_Init(&bus);
}

static bool finish(HAL_StatusTypeDef status)
{
    if (status == HAL_OK) {
        return true;
    }
    if ((HAL_I2C_GetError(&bus) & HAL_I2C_ERROR_AF) == 0U) {
        i2c_bus_init(); /* not a missing device: the bus itself is stuck */
    }
    return false;
}

bool i2c_bus_write(uint8_t address, uint16_t reg, bool wide, const uint8_t *data, size_t size)
{
    return finish(HAL_I2C_Mem_Write(&bus, (uint16_t)(address << 1), reg,
                                    wide ? I2C_MEMADD_SIZE_16BIT : I2C_MEMADD_SIZE_8BIT,
                                    (uint8_t *)data, (uint16_t)size, TIMEOUT_MS));
}

bool i2c_bus_read(uint8_t address, uint16_t reg, bool wide, uint8_t *data, size_t size)
{
    return finish(HAL_I2C_Mem_Read(&bus, (uint16_t)(address << 1), reg,
                                   wide ? I2C_MEMADD_SIZE_16BIT : I2C_MEMADD_SIZE_8BIT, data,
                                   (uint16_t)size, TIMEOUT_MS));
}
