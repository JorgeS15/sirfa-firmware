#include "expander.h"

#include "clock.h"
#include "gpio.h"
#include "i2c_bus.h"

#define REG_INPUT 0x00U
#define REG_OUTPUT 0x02U
#define REG_CONFIGURATION 0x06U
#define REG_INTERRUPT_MASK 0x4AU

#define OUTPUTS 0x03FFU     /* enable lines; the others are power-good inputs */
#define REFRESH_US 100000U  /* in case a change was missed */
#define RESET_US 10U        /* the datasheet asks for 30 ns, then 600 ns */

static uint16_t outputs;
static uint16_t inputs;
static uint32_t read_at;
static bool inputs_known;

/* The registers come in pairs, port 0 first. */
static bool write_pair(uint8_t reg, uint16_t value)
{
    const uint8_t bytes[2] = {(uint8_t)value, (uint8_t)(value >> 8)};
    return i2c_bus_write(I2C_ADDRESS_EXPANDER, reg, false, bytes, sizeof bytes);
}

bool expander_init(void)
{
    gpio_input(PIN_EXP_INT);
    gpio_output(PIN_EXP_RST, false);
    clock_wait_us(RESET_US);
    gpio_write(PIN_EXP_RST, true);
    clock_wait_us(RESET_US);

    outputs = 0;
    inputs_known = false;
    /* The levels go first: the pins are still inputs. */
    return write_pair(REG_OUTPUT, outputs) &&
           write_pair(REG_CONFIGURATION, (uint16_t)~OUTPUTS) &&
           write_pair(REG_INTERRUPT_MASK, OUTPUTS);
}

void expander_write(uint16_t lines, bool level)
{
    const uint16_t next = level ? (uint16_t)(outputs | lines) : (uint16_t)(outputs & ~lines);
    if (next == outputs) {
        return;
    }
    if (write_pair(REG_OUTPUT, next)) {
        outputs = next;
    } else {
        /* The missing power-good lines then stop the RF chain. */
        (void)expander_init();
    }
    inputs_known = false;
}

uint16_t expander_inputs(void)
{
    const bool changed = !gpio_read(PIN_EXP_INT);
    if (!inputs_known || changed || clock_us() - read_at >= REFRESH_US) {
        uint8_t bytes[2] = {0, 0};
        const bool ok = i2c_bus_read(I2C_ADDRESS_EXPANDER, REG_INPUT, false, bytes, sizeof bytes);
        inputs = ok ? (uint16_t)(bytes[0] | (bytes[1] << 8)) : 0U;
        inputs_known = true;
        read_at = clock_us();
    }
    return inputs;
}
