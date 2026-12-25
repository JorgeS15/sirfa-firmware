/* The lines are moved by software. A transfer has only 24 bits and tuning needs
 * about ten of them, against the 3 ms of the calibration, and the data line has to
 * change direction in the middle of a read.
 *
 * A transfer: read bit, 15 address bits and 8 data bits, the highest bit first. The
 * chip samples SDIO on the rising edge of SCLK, and a read changes SDIO after the
 * falling edge (datasheet, figures 2 to 5). */
#include "synth_bus.h"

#include "clock.h"
#include "gpio.h"

#define READ_FLAG 0x8000U
#define ENABLE_US 1000U /* margin for the chip to start; the datasheet gives no limit */

/* About 0.1 us at 280 MHz, for the 33 ohm resistors and the connector. */
static void half_bit(void)
{
    for (int i = 0; i < 28; i++) {
        __NOP();
    }
}

static void line(uint32_t pin, bool level)
{
    gpio_write(SYN_BUS_PORT, pin, level);
}

static void send(uint32_t bits, int count)
{
    for (int i = count - 1; i >= 0; i--) {
        line(SYN_SCLK_PIN, false);
        line(SYN_SDIO_PIN, ((bits >> i) & 1U) != 0U);
        half_bit();
        line(SYN_SCLK_PIN, true);
        half_bit();
    }
}

static void begin(void)
{
    line(SYN_CS_PIN, false);
    half_bit();
}

static void end(void)
{
    line(SYN_SCLK_PIN, false);
    half_bit();
    line(SYN_CS_PIN, true);
    half_bit();
}

void synth_bus_init(void)
{
    gpio_output(PIN_SYN_CE, false);
    gpio_output(SYN_BUS_PORT, SYN_CS_PIN | SYN_SCLK_PIN | SYN_SDIO_PIN, false);
    gpio_input(PIN_SYN_MUXOUT);
}

void synth_enable(bool on)
{
    if (on) {
        line(SYN_CS_PIN, true);
        gpio_write(PIN_SYN_CE, true);
        clock_wait_us(ENABLE_US);
    } else {
        gpio_write(PIN_SYN_CE, false);
        line(SYN_CS_PIN | SYN_SCLK_PIN | SYN_SDIO_PIN, false);
    }
}

void synth_write(uint16_t reg, uint8_t value)
{
    begin();
    send(((uint32_t)reg << 8) | value, 24);
    end();
}

uint8_t synth_read(uint16_t reg)
{
    uint8_t value = 0;
    begin();
    send(READ_FLAG | reg, 16);
    gpio_input(SYN_BUS_PORT, SYN_SDIO_PIN);
    for (int i = 0; i < 8; i++) {
        line(SYN_SCLK_PIN, false);
        half_bit();
        value = (uint8_t)((value << 1) | (gpio_read(SYN_BUS_PORT, SYN_SDIO_PIN) ? 1U : 0U));
        line(SYN_SCLK_PIN, true);
        half_bit();
    }
    end();
    gpio_output(SYN_BUS_PORT, SYN_SDIO_PIN, false);
    return value;
}

bool synth_locked(void)
{
    return gpio_read(PIN_SYN_MUXOUT);
}
