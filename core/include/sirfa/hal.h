/* Everything the measurement code needs from the hardware.
 * The motherboard and the simulated reader each provide one of these. */
#ifndef SIRFA_HAL_H
#define SIRFA_HAL_H

#include "sirfa/types.h"

/* Enable lines, named after the nets of the SIRFA_MB schematic. */
typedef enum {
    SIRFA_RAIL_BUCK = 0, /* BUCK_EN, 3.9 V */
    SIRFA_RAIL_BOOST,    /* BOOST_EN, 6.6 V; it has no power-good line */
    SIRFA_RAIL_LDO1,     /* 3V3_SYN */
    SIRFA_RAIL_LDO2,     /* 3V3_CTRL */
    SIRFA_RAIL_LDO3,     /* -2V5 */
    SIRFA_RAIL_LDO4,     /* 5V_VCO */
    SIRFA_RAIL_LDO5,     /* 5V_DET */
    SIRFA_RAIL_LDO6,     /* 6V_AMP */
    SIRFA_RAIL_CPI,      /* CPI_EN, charge pump; no power-good line */
    SIRFA_RAIL_COUNT
} sirfa_rail_t;

/* Detector outputs in volts. rx and txc are sampled at the same instant. */
typedef struct {
    float rx_v;
    float txc_v; /* coupled port: forward wave */
    float txi_v; /* isolated port: reflected wave */
} sirfa_detectors_t;

typedef struct {
    void *ctx;

    uint32_t (*now_us)(void *ctx); /* free-running, wraps around */

    /* Power. rail_good() is never called for BOOST or CPI, and it only means
     * something while the supply is on. */
    bool (*supply_ok)(void *ctx); /* jack present, or a USB-C source of 3 A */
    void (*rail_enable)(void *ctx, sirfa_rail_t rail, bool on);
    bool (*rail_good)(void *ctx, sirfa_rail_t rail);
    void (*detectors_enable)(void *ctx, bool on);

    /* Synthesizer: SPI registers, chip enable and lock detect (MUXOUT). */
    void (*synth_enable)(void *ctx, bool on);
    void (*synth_write)(void *ctx, uint16_t reg, uint8_t value);
    uint8_t (*synth_read)(void *ctx, uint16_t reg);
    bool (*synth_locked)(void *ctx);

    /* Levels on the control lines: bit 0 is TX_ATT1 / RX_ATT1. */
    void (*tx_att_lines)(void *ctx, uint8_t lines);
    void (*rx_att_lines)(void *ctx, uint8_t lines);
    void (*filter_line)(void *ctx, bool level); /* FILT_SEL */

    /* Average of `samples` conversions, which take sample_ns each. */
    uint32_t sample_ns;
    sirfa_detectors_t (*read_detectors)(void *ctx, uint16_t samples);
} sirfa_hal_t;

#endif
