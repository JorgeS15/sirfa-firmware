/* The settings as numbers, so that one page and one keypad serve all of them. */
#ifndef UI_SETTING_FIELDS_H
#define UI_SETTING_FIELDS_H

#include "sirfa/settings.h"
#include "strings.h"

typedef enum {
    SET_START, SET_STOP, SET_STEP, SET_REGISTER_READINGS, SET_REGISTER_SWEEPS,
    SET_THRESHOLD, SET_VERIFY_READINGS, SET_VERIFY_SWEEPS, SET_MARGIN, SET_USABLE,
    SET_TX_AGC, SET_TX_POWER, SET_TX_ATT, SET_RX_AGC, SET_RX_TARGET, SET_RX_ATT,
    SET_PRIVACY, SET_LANGUAGE, SET_BRIGHTNESS, SET_AUTO_OFF,
    SETTING_COUNT
} setting_key_t;

typedef enum {
    GROUP_REGISTER, GROUP_VERIFY, GROUP_LEVELS, /* first page */
    GROUP_SCREEN, GROUP_POWER,                  /* second page */
    GROUP_COUNT
} setting_group_t;

typedef struct {
    setting_group_t group;
    text_t name;
    const char *unit; /* NULL = on or off */
    uint8_t decimals;
    text_t hint;
} setting_field_t;

extern const setting_field_t setting_fields[SETTING_COUNT];
extern const text_t setting_groups[GROUP_COUNT];

/* In the units of the screen: MHz, dB, %, minutes. */
double setting_get(const settings_t *s, setting_key_t key);
/* False if the number does not fit. settings_valid() checks the rest. */
bool setting_set(settings_t *s, setting_key_t key, double value);

/* The target counts with the AGC, and the attenuation without it. */
bool setting_in_use(const settings_t *s, setting_key_t key);

#endif
