/* Control bus I2C1, at 400 kHz. */
#ifndef I2C_BUS_H
#define I2C_BUS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define I2C_ADDRESS_EXPANDER 0x21U /* PCAL6416A, ADDR high */

void i2c_bus_init(void);

/* `address` has 7 bits. False if the device does not answer. The register
 * address has one byte, or two if `wide`. */
bool i2c_bus_write(uint8_t address, uint16_t reg, bool wide, const uint8_t *data, size_t size);
bool i2c_bus_read(uint8_t address, uint16_t reg, bool wide, uint8_t *data, size_t size);

#endif
