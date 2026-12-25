/* 3-wire serial port of the ADF4371, and its enable and lock lines. */
#ifndef SYNTH_BUS_H
#define SYNTH_BUS_H

#include <stdbool.h>
#include <stdint.h>

void synth_bus_init(void);

/* CE pin. The bus lines go low with it, because the chip loses its supply next. */
void synth_enable(bool on);

void synth_write(uint16_t reg, uint8_t value);
uint8_t synth_read(uint16_t reg);

/* MUXOUT, set up as digital lock detect by adf4371_init(). */
bool synth_locked(void);

#endif
