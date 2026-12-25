/* I/O expander PCAL6416A: enable lines of the regulators and detectors, and the
 * power-good lines. Register map: datasheet, section 7.4. */
#ifndef EXPANDER_H
#define EXPANDER_H

#include <stdbool.h>
#include <stdint.h>

/* Bit n is P0_n and bit 8 + n is P1_n. */
enum {
    EXP_LDO1_EN = 1U << 0,
    EXP_LDO2_EN = 1U << 1,
    EXP_LDO3_EN = 1U << 2,
    EXP_LDO4_EN = 1U << 3,
    EXP_LDO5_EN = 1U << 4,
    EXP_LDO6_EN = 1U << 5,
    EXP_CPI_EN = 1U << 6,
    EXP_DET_TXC_EN = 1U << 7,
    EXP_DET_TXI_EN = 1U << 8,
    EXP_DET_RX_EN = 1U << 9,
    EXP_LDO1_PG = 1U << 10, /* LDO2_PG to LDO6_PG follow */
    EXP_LDO6_PG = 1U << 15
};

/* Resets the expander, which turns every regulator behind it off, and sets it up.
 * False if it does not answer. */
bool expander_init(void);

/* If the write fails, the expander is reset: every output goes off. */
void expander_write(uint16_t lines, bool level);

/* Last known inputs. It only reads them again when the expander reports a change,
 * or after a while. All low if it does not answer. */
uint16_t expander_inputs(void);

#endif
