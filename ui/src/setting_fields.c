#include "setting_fields.h"

const text_t setting_groups[GROUP_COUNT] = {
    [GROUP_REGISTER] = T_GROUP_REGISTER, [GROUP_VERIFY] = T_GROUP_VERIFY,
    [GROUP_LEVELS] = T_GROUP_LEVELS,     [GROUP_SCREEN] = T_GROUP_SCREEN,
    [GROUP_POWER] = T_GROUP_POWER,
};

const setting_field_t setting_fields[SETTING_COUNT] = {
    [SET_START] = {GROUP_REGISTER, T_FROM, "MHz", 3, T_HINT_RANGE},
    [SET_STOP] = {GROUP_REGISTER, T_TO, "MHz", 3, T_HINT_RANGE},
    [SET_STEP] = {GROUP_REGISTER, T_STEP, "MHz", 3, T_HINT_STEP},
    [SET_REGISTER_READINGS] = {GROUP_REGISTER, T_READINGS, "", 0, T_HINT_READINGS},
    [SET_REGISTER_SWEEPS] = {GROUP_REGISTER, T_SWEEPS, "", 0, T_HINT_SWEEPS},
    [SET_THRESHOLD] = {GROUP_VERIFY, T_THRESHOLD, "", 3, T_HINT_THRESHOLD},
    [SET_VERIFY_READINGS] = {GROUP_VERIFY, T_READINGS, "", 0, T_HINT_READINGS},
    [SET_VERIFY_SWEEPS] = {GROUP_VERIFY, T_SWEEPS, "", 0, T_HINT_SWEEPS},
    [SET_MARGIN] = {GROUP_VERIFY, T_MARGIN, "", 3, T_HINT_MARGIN},
    [SET_USABLE] = {GROUP_VERIFY, T_USABLE, "%", 0, T_HINT_USABLE},
    [SET_TX_AGC] = {GROUP_LEVELS, T_TX_AGC, NULL, 0, T_NONE},
    [SET_TX_POWER] = {GROUP_LEVELS, T_TX_POWER, "dBm", 1, T_HINT_TX_POWER},
    [SET_TX_ATT] = {GROUP_LEVELS, T_TX_ATT, "dB", 1, T_HINT_TX_ATT},
    [SET_RX_AGC] = {GROUP_LEVELS, T_RX_AGC, NULL, 0, T_NONE},
    [SET_RX_TARGET] = {GROUP_LEVELS, T_RX_TARGET, "dBm", 1, T_HINT_RX_TARGET},
    [SET_RX_ATT] = {GROUP_LEVELS, T_RX_ATT, "dB", 0, T_HINT_RX_ATT},
    [SET_PRIVACY] = {GROUP_SCREEN, T_PRIVACY, NULL, 0, T_NONE},
    [SET_LANGUAGE] = {GROUP_SCREEN, T_LANGUAGE, NULL, 0, T_NONE},
    [SET_BRIGHTNESS] = {GROUP_SCREEN, T_BRIGHTNESS, "%", 0, T_HINT_BRIGHTNESS},
    [SET_AUTO_OFF] = {GROUP_POWER, T_RF_AUTO_OFF, "min", 0, T_HINT_AUTO_OFF},
};

#define MHZ 1e6

double setting_get(const settings_t *s, setting_key_t key)
{
    switch (key) {
    case SET_START: return (double)s->register_range.start_hz / MHZ;
    case SET_STOP: return (double)s->register_range.stop_hz / MHZ;
    case SET_STEP: return (double)s->register_range.step_hz / MHZ;
    case SET_REGISTER_READINGS: return s->register_samples;
    case SET_REGISTER_SWEEPS: return s->register_sweeps;
    case SET_THRESHOLD: return (double)s->verify_threshold;
    case SET_VERIFY_READINGS: return s->verify_samples;
    case SET_VERIFY_SWEEPS: return s->verify_sweeps;
    case SET_MARGIN: return (double)s->identify_margin;
    case SET_USABLE: return s->min_usable_pct;
    case SET_TX_AGC: return s->tx_agc;
    case SET_TX_POWER: return (double)s->tx_target_dbm;
    case SET_TX_ATT: return (double)s->tx_att_db;
    case SET_RX_AGC: return s->rx_agc;
    case SET_RX_TARGET: return (double)s->rx_target_dbm;
    case SET_RX_ATT: return (double)s->rx_att_db;
    case SET_PRIVACY: return s->privacy;
    case SET_LANGUAGE: return s->language;
    case SET_BRIGHTNESS: return s->brightness_pct;
    case SET_AUTO_OFF: return s->rf_idle_minutes;
    default: return 0.0;
    }
}

static uint64_t hertz(double mhz)
{
    return (uint64_t)(mhz * MHZ + 0.5);
}

bool setting_set(settings_t *s, setting_key_t key, double value)
{
    const bool whole = setting_fields[key].decimals == 0U && key != SET_RX_ATT;
    /* 255 also covers the integers of 8 bits. Readings are the only larger ones. */
    const double limit = (key == SET_REGISTER_READINGS || key == SET_VERIFY_READINGS) ? 65535.0
                                                                                      : 255.0;
    if (whole && (value < 0.0 || value > limit || value != (double)(uint32_t)value)) {
        return false;
    }
    if (key <= SET_STEP && (value < 0.0 || value > 1e5)) {
        return false;
    }
    switch (key) {
    case SET_START: s->register_range.start_hz = hertz(value); break;
    case SET_STOP: s->register_range.stop_hz = hertz(value); break;
    case SET_STEP: s->register_range.step_hz = hertz(value); break;
    case SET_REGISTER_READINGS: s->register_samples = (uint16_t)value; break;
    case SET_REGISTER_SWEEPS: s->register_sweeps = (uint8_t)value; break;
    case SET_THRESHOLD: s->verify_threshold = (float)value; break;
    case SET_VERIFY_READINGS: s->verify_samples = (uint16_t)value; break;
    case SET_VERIFY_SWEEPS: s->verify_sweeps = (uint8_t)value; break;
    case SET_MARGIN: s->identify_margin = (float)value; break;
    case SET_USABLE: s->min_usable_pct = (uint8_t)value; break;
    case SET_TX_AGC: s->tx_agc = value != 0.0; break;
    case SET_TX_POWER: s->tx_target_dbm = (float)value; break;
    case SET_TX_ATT: s->tx_att_db = (float)value; break;
    case SET_RX_AGC: s->rx_agc = value != 0.0; break;
    case SET_RX_TARGET: s->rx_target_dbm = (float)value; break;
    case SET_RX_ATT: s->rx_att_db = (float)value; break;
    case SET_PRIVACY: s->privacy = value != 0.0; break;
    case SET_LANGUAGE: s->language = (uint8_t)value; break;
    case SET_BRIGHTNESS: s->brightness_pct = (uint8_t)value; break;
    case SET_AUTO_OFF: s->rf_idle_minutes = (uint16_t)value; break;
    default: return false;
    }
    return true;
}

bool setting_in_use(const settings_t *s, setting_key_t key)
{
    switch (key) {
    case SET_TX_POWER: return s->tx_agc;
    case SET_TX_ATT: return !s->tx_agc;
    case SET_RX_TARGET: return s->rx_agc;
    case SET_RX_ATT: return !s->rx_agc;
    default: return true;
    }
}
