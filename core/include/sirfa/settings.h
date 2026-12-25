/* Global settings of the reader. */
#ifndef SIRFA_SETTINGS_H
#define SIRFA_SETTINGS_H

#include "sirfa/types.h"

#define SETTINGS_MAX_SWEEPS 10U

typedef struct {
    /* Register tag. The profile keeps these, and Verify tag uses them. */
    sirfa_range_t register_range;
    uint16_t register_samples; /* conversions averaged at each point */
    uint8_t register_sweeps;   /* sweeps averaged */

    /* Verify tag */
    float verify_threshold; /* PASS if the NCC is at or above it */
    uint16_t verify_samples;
    uint8_t verify_sweeps;

    /* Register and Verify need at least this share of usable points. */
    uint8_t min_usable_pct;

    /* Levels */
    float tx_target_dbm; /* at the TX antenna */
    float rx_target_dbm; /* at the RX detector */

    /* General */
    uint16_t rf_idle_minutes; /* the RF chain turns off; 0 = never */
    uint8_t brightness_pct;
} settings_t;

settings_t settings_default(void);
bool settings_valid(const settings_t *s);

#endif
