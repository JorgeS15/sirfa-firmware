/* The reader as the screens and the USB commands see it. */
#ifndef SIRFA_READER_H
#define SIRFA_READER_H

#include "sirfa/profile.h"
#include "sirfa/rf_chain.h"
#include "sirfa/settings.h"
#include "sirfa/store.h"
#include "sirfa/sweep.h"

typedef enum { TASK_NONE, TASK_REGISTER, TASK_VERIFY, TASK_TONE, TASK_SWEEP, TASK_IDENTIFY } reader_task_t;

typedef enum {
    RESULT_NONE,     /* nothing measured yet, or still measuring */
    RESULT_DONE,     /* Register or a manual sweep finished */
    RESULT_PASS,
    RESULT_FAIL,
    RESULT_NO_DATA,  /* too many points without a usable reading */
    RESULT_STOPPED,  /* STOP or RF OFF */
    RESULT_RF_FAULT, /* the RF chain failed during the measurement */
    RESULT_LOCK_LOST, /* the synthesizer did not lock on the tone, or lost it */
    RESULT_NOT_SAVED, /* Register measured the tag, but the memory is full or failed */
    RESULT_AMBIGUOUS,  /* Identify: the two best profiles are too alike */
    RESULT_NO_PROFILES /* Identify: no profile has the range that was measured */
} reader_result_t;

typedef struct {
    settings_t settings;
    uint8_t id[PROFILE_READER_SIZE];
    rf_chain_t chain;
    sweep_t sweep;
    sirfa_store_t *store;

    reader_task_t task;
    reader_result_t result;
    uint32_t points_done; /* in the current sweep */
    uint8_t sweep_number; /* from 1 to sweeps */
    uint8_t sweeps;
    sweep_point_t last_point;

    profile_t measured;       /* Register and Verify */
    int32_t sum_cdb[SIRFA_MAX_POINTS]; /* sum of the sweeps */
    uint8_t valid[SIRFA_MAX_POINTS];   /* and number of readings in it */
    int saved_slot;           /* Register: slot of the new profile, or -1 */
    const profile_t *profile; /* Verify: profile chosen by the user */
    float score;              /* Verify: NCC */
    size_t compared;          /* Verify: points compared */

    /* Identify. `score` is the NCC of the best profile. */
    bool comparing;         /* the measurement ended and the RF is silent */
    uint32_t next_slot;     /* next slot to compare */
    int best_slot;          /* -1 = none */
    int second_slot;        /* -1 = none */
    float second_score;
    uint32_t profiles;      /* compared */
    uint32_t skipped;       /* other range or step, damaged, or few points */
    profile_t candidate;

    sweep_point_fn on_point; /* optional: graph and CSV */
    void *on_point_user;
} reader_t;

void reader_init(reader_t *r, const sirfa_hal_t *hal, sirfa_store_t *store,
                 const settings_t *settings, const uint8_t id[PROFILE_READER_SIZE]);

/* Refused with SIRFA_ERR_STATE while a measurement is running. */
sirfa_status_t reader_apply_settings(reader_t *r, const settings_t *settings);

sirfa_status_t reader_rf_on(reader_t *r);
void reader_rf_off(reader_t *r);

/* Register saves the profile by itself.
 * These need the RF chain ready, and return SIRFA_ERR_STATE if it is not. */
sirfa_status_t reader_register(reader_t *r, const char *name);
/* `profile` must stay in memory until the result, and not be `measured`. */
sirfa_status_t reader_verify(reader_t *r, const profile_t *profile);
/* Measures the tag once, with the range of Register, and looks for it in all the
 * profiles with that range. */
sirfa_status_t reader_identify(reader_t *r);
sirfa_status_t reader_tone(reader_t *r, sirfa_output_t output, uint64_t freq_hz);
sirfa_status_t reader_sweep(reader_t *r, sirfa_output_t output, const sirfa_range_t *range,
                            uint32_t dwell_us);

/* Expected times, for the screens. `settings` can be a set that is being edited. */
uint64_t reader_register_time_us(const reader_t *r, const settings_t *settings);
uint64_t reader_verify_time_us(const reader_t *r, const settings_t *settings,
                               const sirfa_range_t *range);

/* STOP button. */
void reader_stop(reader_t *r);

/* Call it in the main loop. Returns true while a task is running. */
bool reader_poll(reader_t *r);

/* True if the profile was made by another reader: the calibration differs. */
bool reader_profile_is_foreign(const reader_t *r, const profile_t *profile);

#endif
