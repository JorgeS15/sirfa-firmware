/* AD8318 logarithmic detector: voltage to power with the typical values of the
 * datasheet (Table 1) at 3.6, 5.8 and 8 GHz, interpolated in between. */
#ifndef SIRFA_AD8318_H
#define SIRFA_AD8318_H

#include "sirfa/types.h"

typedef struct {
    float slope_v_per_db;
    float intercept_dbm;
    float min_dbm; /* specified input range */
    float max_dbm;
} ad8318_law_t;

ad8318_law_t ad8318_law(uint64_t freq_hz);
float ad8318_power_dbm(const ad8318_law_t *law, float volts);
float ad8318_voltage(const ad8318_law_t *law, float dbm);

#endif
