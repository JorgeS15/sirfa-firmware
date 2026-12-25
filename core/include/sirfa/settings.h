/* Global settings of the reader. */
#ifndef SIRFA_SETTINGS_H
#define SIRFA_SETTINGS_H

#include "sirfa/types.h"

#define SETTINGS_MAX_SWEEPS 10U

/* Smallest fixed attenuation of TX. In the RF budget tool, with the highest gain
 * of each part, it keeps the amplifier below 19.8 dBm, its typical P1dB at 8 GHz. */
#define SETTINGS_MIN_TX_ATT_DB 6.5f

typedef struct {
    /* Register tag. The profile keeps these, and Verify tag uses them. */
    sirfa_range_t register_range;
    uint16_t register_samples; /* conversions averaged at each point */
    uint8_t register_sweeps;   /* sweeps averaged */

    /* Verify tag */
    float verify_threshold; /* PASS if the NCC is at or above it */
    uint16_t verify_samples;
    uint8_t verify_sweeps;

    /* Identify: the best profile must be this much above the second one, or the
     * result is ambiguous. 0 turns this check off. */
    float identify_margin;

    /* Register and Verify need at least this share of usable points. */
    uint8_t min_usable_pct;

    /* Levels. With the AGC, the attenuators follow the detectors to reach the
     * target at each point. Without it, they stay at a fixed attenuation. */
    bool tx_agc;
    float tx_target_dbm; /* at the TX antenna */
    float tx_att_db;     /* SETTINGS_MIN_TX_ATT_DB to 31.5, in steps of 0.5 */
    bool rx_agc;
    float rx_target_dbm; /* at the RX detector */
    float rx_att_db;     /* 0 to 63, in steps of 1 */

    /* General */
    uint16_t rf_idle_minutes; /* the RF chain turns off; 0 = never */
    uint8_t brightness_pct;
    bool privacy;     /* the screen does not show the responses */
    uint8_t language; /* of the screen: 0 = English, 1 = Portuguese */
} settings_t;

settings_t settings_default(void);
bool settings_valid(const settings_t *s);

/* Settings as they are kept in the flash: little-endian bytes with a version and a
 * CRC-32. `sequence` tells which of two copies is the newest. */
#define SETTINGS_PACKED_SIZE 80U
void settings_pack(const settings_t *s, uint32_t sequence, uint8_t bytes[SETTINGS_PACKED_SIZE]);
/* False if the copy is damaged, or of another version. Nothing changes then. */
bool settings_unpack(settings_t *s, uint32_t *sequence, const uint8_t bytes[SETTINGS_PACKED_SIZE]);

#endif
