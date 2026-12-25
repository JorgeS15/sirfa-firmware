/* ADF4371 synthesizer with a 100 MHz PFD (CCHD-575 reference, R = 1).
 * Section, table and register numbers refer to the datasheet, Rev. A. */
#ifndef SIRFA_ADF4371_H
#define SIRFA_ADF4371_H

#include "sirfa/hal.h"

#define ADF4371_PFD_HZ 100000000ULL
#define ADF4371_VCO_MIN_HZ 4000000000ULL
#define ADF4371_VCO_MAX_HZ 8000000000ULL

/* The VCO frequency must be a multiple of this, so that MOD2 fits in 14 bits
 * and the output has no frequency error. */
#define ADF4371_VCO_GRID_HZ 10000ULL

/* Duration of the automatic VCO calibration with the timeouts used here. */
#define ADF4371_AUTOCAL_US 3254U

typedef struct {
    uint16_t integer; /* INT */
    uint32_t frac1;   /* 25 bits */
    uint16_t frac2;   /* 14 bits */
    uint16_t mod2;    /* 14 bits */
    uint8_t div_sel;  /* RF8 divider: 0 = /1 ... 6 = /64 */
    uint8_t x4_filter;
    uint8_t x4_bias;
} adf4371_plan_t;

/* Divider values for a frequency on an output. Fails if it is out of range
 * or not on the frequency grid. */
sirfa_status_t adf4371_plan(sirfa_output_t output, uint64_t freq_hz, adf4371_plan_t *plan);

/* Writes the whole register map with every output off. */
void adf4371_init(const sirfa_hal_t *hal);

/* Changes frequency. The change starts with the last write (REG0010). */
void adf4371_tune(const sirfa_hal_t *hal, const adf4371_plan_t *plan);

/* Turns on one output and turns the others off. */
void adf4371_output_on(const sirfa_hal_t *hal, sirfa_output_t output);
void adf4371_outputs_off(const sirfa_hal_t *hal);

/* Limits of an output. */
sirfa_range_t adf4371_output_range(sirfa_output_t output);

#endif
