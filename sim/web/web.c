/* The firmware and the simulated reader as functions for the web page.
 * Frequencies are double, which JavaScript reads without BigInt. */
#include <math.h>
#include <string.h>

#include "sim_reader.h"
#include "sim_store.h"
#include "sirfa/reader.h"

#define API(name) __attribute__((export_name(#name))) name

static sim_reader_t sim;
static sirfa_hal_t hal;
static sim_store_t memory;
static sirfa_store_t store;
static reader_t reader;
static settings_t draft; /* settings being edited */
static profile_t profile;
static float live[SIRFA_MAX_POINTS]; /* response of the current sweep */
static char text[PROFILE_NAME_SIZE + 1U];

static void take_point(void *user, uint32_t index, const sweep_point_t *p)
{
    (void)user;
    if (index == 0U) {
        for (size_t i = 0; i < SIRFA_MAX_POINTS; i++) {
            live[i] = NAN;
        }
    }
    live[index] = sweep_point_usable(p) ? p->response_db : NAN;
}

void API(web_init)(void)
{
    static const uint8_t id[PROFILE_READER_SIZE] = {1};
    sim_init(&sim, &hal);
    sim_store_init(&memory, &store);
    store.slots = 60; /* the page has little memory */
    draft = settings_default();
    reader_init(&reader, &hal, &store, &draft, id);
    reader.on_point = take_point;
}

/* Runs the main loop for a time of the simulated clock. */
void API(web_run)(double us)
{
    while (us > 0.0) {
        const uint32_t before = sim.time_us;
        (void)reader_poll(&reader);
        sim.time_us += 20U; /* the rest of the main loop */
        us -= (double)(sim.time_us - before);
    }
}

/* ---- Buttons ---- */

int API(web_rf)(int on)
{
    if (on) {
        return (int)reader_rf_on(&reader);
    }
    reader_rf_off(&reader);
    return 0;
}

void API(web_confirm)(void) { rf_chain_confirm_fault(&reader.chain); }
void API(web_stop)(void) { reader_stop(&reader); }
void API(web_touch)(void) { rf_chain_activity(&reader.chain); }

char *API(web_text)(void) { return text; }
int API(web_register)(void) { return (int)reader_register(&reader, text); }

int API(web_verify)(uint32_t slot)
{
    if (reader.task != TASK_NONE) {
        return (int)SIRFA_ERR_STATE;
    }
    const sirfa_status_t status = store_load(&store, slot, &profile);
    return (int)(status == SIRFA_OK ? reader_verify(&reader, &profile) : status);
}

int API(web_identify)(void) { return (int)reader_identify(&reader); }

int API(web_tone)(int output, double hz)
{
    return (int)reader_tone(&reader, (sirfa_output_t)output, (uint64_t)hz);
}

static sirfa_range_t range_of(double start, double stop, double step)
{
    return (sirfa_range_t){(uint64_t)start, (uint64_t)stop, (uint64_t)step};
}

int API(web_sweep)(int output, double start, double stop, double step, uint32_t dwell_us)
{
    const sirfa_range_t range = range_of(start, stop, step);
    return (int)reader_sweep(&reader, (sirfa_output_t)output, &range, dwell_us);
}

/* ---- State ---- */

double API(web_get)(int what)
{
    const sweep_config_t *cfg = &reader.sweep.cfg;
    switch (what) {
    case 0: return reader.chain.state;
    case 1: return reader.chain.fault;
    case 2: return reader.task;
    case 3: return reader.result;
    case 4: return reader.points_done;
    case 5: return reader.sweep.count;
    case 6: return reader.sweep_number;
    case 7: return reader.sweeps;
    case 8: return (double)cfg->range.start_hz;
    case 9: return (double)cfg->range.step_hz;
    case 10: return (double)reader.score;
    case 11: return reader.compared;
    case 12: return reader.saved_slot;
    case 13: return (double)reader.last_point.tx_dbm;
    case 14: return reader.last_point.flags;
    case 15: return reader.chain.fault_rail;
    case 16: return reader.best_slot;
    case 17: return reader.second_slot;
    case 18: return (double)reader.second_score;
    case 19: return reader.profiles;
    case 20: return reader.skipped;
    case 21: return reader.comparing;
    default: return 0.0;
    }
}

float *API(web_live)(void) { return live; }
int16_t *API(web_measured)(void) { return reader.measured.response_cdb; }

/* ---- Profiles ---- */

/* Loads a slot, and its name into the text. Returns the number of points. */
int API(web_profile)(uint32_t slot)
{
    static profile_t p;
    if (!store_used(&store, slot) || store_load(&store, slot, &p) != SIRFA_OK) {
        return 0;
    }
    if (reader.task == TASK_NONE) {
        profile = p;
    }
    memcpy(text, p.name, PROFILE_NAME_SIZE);
    return p.count;
}

int16_t *API(web_profile_data)(void) { return profile.response_cdb; }
double API(web_profile_start)(void) { return (double)profile.range.start_hz; }
double API(web_profile_step)(void) { return (double)profile.range.step_hz; }
int API(web_delete)(uint32_t slot) { return (int)store_delete(&store, slot); }

/* ---- Settings ---- */

double API(web_setting)(int which)
{
    switch (which) {
    case 0: return (double)draft.register_range.start_hz;
    case 1: return (double)draft.register_range.stop_hz;
    case 2: return (double)draft.register_range.step_hz;
    case 3: return draft.register_samples;
    case 4: return draft.register_sweeps;
    case 5: return (double)draft.verify_threshold;
    case 6: return draft.verify_samples;
    case 7: return draft.verify_sweeps;
    case 8: return draft.min_usable_pct;
    case 9: return (double)draft.tx_target_dbm;
    case 10: return (double)draft.rx_target_dbm;
    case 11: return draft.rf_idle_minutes;
    case 12: return draft.brightness_pct;
    case 13: return draft.tx_agc;
    case 14: return (double)draft.tx_att_db;
    case 15: return draft.rx_agc;
    case 16: return (double)draft.rx_att_db;
    case 17: return draft.language;
    case 18: return (double)draft.identify_margin;
    case 19: return draft.privacy;
    default: return 0.0;
    }
}

/* Changes one setting, if the whole set stays valid. */
int API(web_set)(int which, double value)
{
    const settings_t before = draft;
    const uint32_t n = (value > 0.0 && value < 65535.0) ? (uint32_t)value : 0U;
    const uint8_t byte = (n < 255U) ? (uint8_t)n : 255U;
    const uint64_t hz = (value > 0.0 && value < 1e11) ? (uint64_t)value : 0U;
    switch (which) {
    case 0: draft.register_range.start_hz = hz; break;
    case 1: draft.register_range.stop_hz = hz; break;
    case 2: draft.register_range.step_hz = hz; break;
    case 3: draft.register_samples = (uint16_t)n; break;
    case 4: draft.register_sweeps = byte; break;
    case 5: draft.verify_threshold = (float)value; break;
    case 6: draft.verify_samples = (uint16_t)n; break;
    case 7: draft.verify_sweeps = byte; break;
    case 8: draft.min_usable_pct = byte; break;
    case 9: draft.tx_target_dbm = (float)value; break;
    case 10: draft.rx_target_dbm = (float)value; break;
    case 11: draft.rf_idle_minutes = (uint16_t)n; break;
    case 12: draft.brightness_pct = byte; break;
    case 13: draft.tx_agc = value != 0.0; break;
    case 14: draft.tx_att_db = (float)value; break;
    case 15: draft.rx_agc = value != 0.0; break;
    case 16: draft.rx_att_db = (float)value; break;
    case 17: draft.language = byte; break;
    case 18: draft.identify_margin = (float)value; break;
    default: draft.privacy = value != 0.0; break;
    }
    const sirfa_status_t status = reader_apply_settings(&reader, &draft);
    if (status != SIRFA_OK) {
        draft = before;
    }
    return (int)status;
}

/* ---- Expected time, in microseconds ---- */

double API(web_register_time)(void) { return (double)reader_register_time_us(&reader, &draft); }

double API(web_identify_time)(void)
{
    return (double)reader_verify_time_us(&reader, &draft, &draft.register_range);
}

/* For the profile loaded by web_profile(). */
double API(web_verify_time)(void)
{
    return (double)reader_verify_time_us(&reader, &draft, &profile.range);
}

double API(web_sweep_time)(int output, double start, double stop, double step, uint32_t dwell_us)
{
    const sweep_config_t cfg = {
        .output = (sirfa_output_t)output,
        .range = range_of(start, stop, step),
        .samples = draft.register_samples,
        .dwell_us = dwell_us,
    };
    return (double)sweep_time_us(&hal, &cfg, 1);
}

/* ---- What is outside the screen ---- */

/* 0 = nothing between the antennas. */
void API(web_tag)(uint32_t tag)
{
    sim.tag = sim_make_tag(tag);
    if (tag == 0U) {
        memset(sim.tag.depth_db, 0, sizeof sim.tag.depth_db);
    }
}

void API(web_supply)(int on) { sim.supply = on != 0; }
void API(web_break_lock)(int on) { sim.never_lock = on != 0; }
unsigned API(web_violations)(void) { return sim.violations; }
