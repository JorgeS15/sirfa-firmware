#include "sirfa/settings.h"

#include "sirfa/sweep.h"

settings_t settings_default(void)
{
    return (settings_t){
        .register_range = {4000U * SIRFA_MHZ, 8000U * SIRFA_MHZ, 10U * SIRFA_MHZ},
        .register_samples = 16,
        .register_sweeps = 3,
        /* Placeholder: the real value comes from the measurements of the tags. */
        .verify_threshold = 0.95f,
        .verify_samples = 16,
        .verify_sweeps = 1,
        .min_usable_pct = 90,
        .tx_target_dbm = 13.0f,
        /* The report uses -54.5 dBm, only 0.5 dB above the range of the AD8318 at
         * 8 GHz (-55 dBm). Weaker signals are read without attenuation. */
        .rx_target_dbm = -50.0f,
        .rf_idle_minutes = 5,
        .brightness_pct = 80,
    };
}

bool settings_valid(const settings_t *s)
{
    return sweep_point_count(SIRFA_OUT_TX, &s->register_range) >= 2U &&
           s->register_samples >= 1U && s->register_samples <= 1024U &&
           s->register_sweeps >= 1U && s->register_sweeps <= SETTINGS_MAX_SWEEPS &&
           s->verify_samples >= 1U && s->verify_samples <= 1024U &&
           s->verify_sweeps >= 1U && s->verify_sweeps <= SETTINGS_MAX_SWEEPS &&
           s->min_usable_pct >= 50U && s->min_usable_pct <= 100U &&
           s->verify_threshold >= 0.0f && s->verify_threshold <= 1.0f &&
           s->tx_target_dbm >= -20.0f && s->tx_target_dbm <= 13.0f &&
           s->rx_target_dbm >= -55.0f && s->rx_target_dbm <= -5.0f &&
           s->rf_idle_minutes <= 60U && s->brightness_pct >= 5U && s->brightness_pct <= 100U;
}
