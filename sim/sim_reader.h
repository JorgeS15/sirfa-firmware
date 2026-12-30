/* Simulated reader: the hardware behind sirfa_hal_t, with a virtual clock.
 *
 * The path between the antennas and the tags is invented, only to exercise the
 * code. It says nothing about the performance of the real reader. */
#ifndef SIM_READER_H
#define SIM_READER_H

#include "sirfa/hal.h"

#define SIM_NOTCHES 6

typedef struct {
    double freq_ghz[SIM_NOTCHES];
    double depth_db[SIM_NOTCHES];
    double width_ghz[SIM_NOTCHES];
} sim_tag_t;

typedef struct {
    uint32_t time_us;
    uint32_t rng;

    /* Faults and conditions the tests can set. */
    bool supply;
    bool rail_broken[SIRFA_RAIL_COUNT];
    bool never_lock;
    double no_lock_from_ghz; /* VCO range where it does not lock */
    double no_lock_to_ghz;
    double tx_loss_db; /* extra loss before the TX detector */
    double path_loss_db;
    double noise_v; /* standard deviation of one conversion */
    sim_tag_t tag;

    /* State of the hardware. */
    bool rail[SIRFA_RAIL_COUNT];
    bool rail_risen[SIRFA_RAIL_COUNT];
    uint32_t rail_on_at[SIRFA_RAIL_COUNT];
    bool vco_charged; /* 5V_VCO has been on */
    uint32_t vco_off_at;
    bool detectors;
    bool synth_on;
    uint8_t reg[0x80];
    uint32_t tuned_at;
    double vco_ghz; /* decoded from the registers */
    uint8_t tx_lines;
    uint8_t rx_lines;
    bool filter;

    /* Rules of the hardware broken by the firmware, with the last one. */
    unsigned violations;
    const char *violation;
    unsigned tunes;
} sim_reader_t;

void sim_init(sim_reader_t *s, sirfa_hal_t *hal);
sim_tag_t sim_make_tag(uint32_t seed);

/* What would be seen with instruments. */
double sim_output_ghz(const sim_reader_t *s, sirfa_output_t output); /* 0 = no signal */
double sim_tx_dbm(const sim_reader_t *s);                            /* TX antenna */
double sim_path_db(const sim_reader_t *s, double freq_ghz); /* TX antenna to RX detector input,
                                                               attenuators at 0 dB */

#endif
