#include "sirfa/settings.h"

#include "sirfa/attenuator.h"
#include "sirfa/sweep.h"

/* A whole number of steps that the attenuators can do. */
static bool attenuation_valid(float db, float step_db)
{
    const float steps = db / step_db;
    return steps >= 0.0f && steps <= (float)ATT_CODE_MAX && steps == (float)(uint32_t)steps;
}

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
        /* Placeholder, like the threshold. */
        .identify_margin = 0.02f,
        .min_usable_pct = 90,
        .tx_agc = true,
        .tx_target_dbm = 13.0f,
        .tx_att_db = 10.0f,
        .rx_agc = true,
        /* From the RF budget tool: every signal from -60 to -20 dBm at the antenna
         * reaches it. The range of the AD8318 at 8 GHz starts at -55 dBm, with an
         * error of 3 dB, so it has to be checked with measurements. */
        .rx_target_dbm = -54.5f,
        .rx_att_db = 10.0f,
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
           s->identify_margin >= 0.0f && s->identify_margin <= 1.0f &&
           attenuation_valid(s->tx_att_db, ATT_STEP_DB) &&
           s->tx_att_db >= SETTINGS_MIN_TX_ATT_DB &&
           attenuation_valid(s->rx_att_db, 2.0f * ATT_STEP_DB) && s->language <= 1U &&
           s->rf_idle_minutes <= 60U && s->brightness_pct >= 5U && s->brightness_pct <= 100U;
}
