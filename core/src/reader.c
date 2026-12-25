#include "sirfa/reader.h"

#include <string.h>

#include "sirfa/attenuator.h"

static bool enough_points(const reader_t *r, size_t usable)
{
    return usable >= 2U &&
           usable * 100U >= (size_t)r->measured.count * r->settings.min_usable_pct;
}

static void handle_point(void *user, uint32_t index, const sweep_point_t *point)
{
    reader_t *r = user;
    r->last_point = *point;
    r->points_done = index + 1U;
    const int16_t cdb =
        sweep_point_usable(point) ? profile_encode_db(point->response_db) : PROFILE_NO_DATA;
    if ((r->task == TASK_REGISTER || r->task == TASK_VERIFY || r->task == TASK_IDENTIFY) &&
        cdb != PROFILE_NO_DATA) {
        r->sum_cdb[index] += cdb;
        r->valid[index]++;
    }
    if (r->on_point != NULL) {
        r->on_point(r->on_point_user, index, point);
    }
}

void reader_init(reader_t *r, const sirfa_hal_t *hal, sirfa_store_t *store,
                 const settings_t *settings, const uint8_t id[PROFILE_READER_SIZE])
{
    memset(r, 0, sizeof *r);
    r->settings = settings_valid(settings) ? *settings : settings_default();
    r->store = store;
    r->saved_slot = -1;
    memcpy(r->id, id, PROFILE_READER_SIZE);
    rf_chain_init(&r->chain, hal, r->settings.rf_idle_minutes * 60000U);
    sweep_init(&r->sweep, hal);
}

sirfa_status_t reader_apply_settings(reader_t *r, const settings_t *settings)
{
    if (r->task != TASK_NONE) {
        return SIRFA_ERR_STATE;
    }
    if (!settings_valid(settings)) {
        return SIRFA_ERR_ARG;
    }
    r->settings = *settings;
    r->chain.idle_limit_ms = settings->rf_idle_minutes * 60000U;
    return SIRFA_OK;
}

static void finish(reader_t *r, reader_result_t result)
{
    r->task = TASK_NONE;
    r->comparing = false;
    r->result = result;
    rf_chain_end(&r->chain);
}

sirfa_status_t reader_rf_on(reader_t *r)
{
    return rf_chain_on(&r->chain);
}

void reader_rf_off(reader_t *r)
{
    reader_stop(r);
    rf_chain_off(&r->chain);
}

void reader_stop(reader_t *r)
{
    if (r->task != TASK_NONE) {
        if (!r->comparing) {
            sweep_stop(&r->sweep);
        }
        finish(r, RESULT_STOPPED);
    }
}

static sirfa_status_t start(reader_t *r, reader_task_t task, const sweep_config_t *cfg)
{
    if (sweep_point_count(cfg->output, &cfg->range) == 0U) {
        return SIRFA_ERR_ARG;
    }
    if (r->task != TASK_NONE) {
        return SIRFA_ERR_STATE;
    }
    sirfa_status_t status = rf_chain_begin(&r->chain);
    if (status != SIRFA_OK) {
        return status;
    }
    status = sweep_start(&r->sweep, cfg, handle_point, r);
    if (status != SIRFA_OK) {
        rf_chain_end(&r->chain);
        return status;
    }
    r->task = task;
    r->sweep_number = 1;
    r->sweeps = 1;
    r->result = RESULT_NONE;
    r->points_done = 0;
    r->saved_slot = -1;
    r->last_point = (sweep_point_t){0};
    return SIRFA_OK;
}

static sweep_config_t base_config(const reader_t *r)
{
    return (sweep_config_t){
        .output = SIRFA_OUT_TX,
        .range = r->settings.register_range,
        .tx_agc = r->settings.tx_agc,
        .rx_agc = r->settings.rx_agc,
        .tx_target_dbm = r->settings.tx_target_dbm,
        .rx_target_dbm = r->settings.rx_target_dbm,
        .tx_code = (uint8_t)(r->settings.tx_att_db / ATT_STEP_DB),
        .rx_code = (uint8_t)(r->settings.rx_att_db / (2.0f * ATT_STEP_DB)),
        .samples = r->settings.register_samples,
    };
}

static void prepare_measured(reader_t *r, const sweep_config_t *cfg, const char *name)
{
    profile_t *m = &r->measured;
    memset(m, 0, sizeof *m);
    memset(r->sum_cdb, 0, sizeof r->sum_cdb);
    memset(r->valid, 0, sizeof r->valid);
    strncpy(m->name, name, PROFILE_NAME_SIZE - 1U);
    memcpy(m->reader, r->id, PROFILE_READER_SIZE);
    m->range = cfg->range;
    m->count = (uint16_t)r->sweep.count;
    /* The last point, which may be below the stop frequency. */
    m->range.stop_hz = m->range.start_hz + (m->count - 1U) * m->range.step_hz;
    m->tx_target_cdbm = cfg->tx_agc ? profile_encode_db(cfg->tx_target_dbm) : PROFILE_NO_DATA;
    m->samples = cfg->samples;
    m->sweeps = r->sweeps;
    for (size_t i = 0; i < m->count; i++) {
        m->response_cdb[i] = PROFILE_NO_DATA;
    }
}

sirfa_status_t reader_register(reader_t *r, const char *name)
{
    if (!profile_name_ok(name)) {
        return SIRFA_ERR_ARG;
    }
    const sweep_config_t cfg = base_config(r);
    const sirfa_status_t status = start(r, TASK_REGISTER, &cfg);
    if (status == SIRFA_OK) {
        r->sweeps = r->settings.register_sweeps;
        prepare_measured(r, &cfg, name);
    }
    return status;
}

sirfa_status_t reader_verify(reader_t *r, const profile_t *profile)
{
    if (profile == &r->measured ||
        sweep_point_count(SIRFA_OUT_TX, &profile->range) != profile->count) {
        return SIRFA_ERR_ARG;
    }
    sweep_config_t cfg = base_config(r);
    cfg.range = profile->range;
    if (profile->tx_target_cdbm != PROFILE_NO_DATA) {
        cfg.tx_target_dbm = (float)profile->tx_target_cdbm / 100.0f;
    }
    cfg.samples = r->settings.verify_samples;
    const sirfa_status_t status = start(r, TASK_VERIFY, &cfg);
    if (status == SIRFA_OK) {
        r->sweeps = r->settings.verify_sweeps;
        prepare_measured(r, &cfg, profile->name);
        r->profile = profile;
        r->score = 0.0f;
        r->compared = 0;
    }
    return status;
}

sirfa_status_t reader_identify(reader_t *r)
{
    sweep_config_t cfg = base_config(r);
    cfg.samples = r->settings.verify_samples;
    const sirfa_status_t status = start(r, TASK_IDENTIFY, &cfg);
    if (status == SIRFA_OK) {
        r->sweeps = r->settings.verify_sweeps;
        prepare_measured(r, &cfg, "");
        r->next_slot = 0;
        r->best_slot = -1;
        r->second_slot = -1;
        r->score = 0.0f;
        r->second_score = 0.0f;
        r->profiles = 0;
        r->skipped = 0;
    }
    return status;
}

sirfa_status_t reader_tone(reader_t *r, sirfa_output_t output, uint64_t freq_hz)
{
    sweep_config_t cfg = base_config(r);
    cfg.output = output;
    cfg.range = (sirfa_range_t){freq_hz, freq_hz, adf4371_output_range(output).step_hz};
    cfg.hold = true;
    return start(r, TASK_TONE, &cfg);
}

sirfa_status_t reader_sweep(reader_t *r, sirfa_output_t output, const sirfa_range_t *range,
                            uint32_t dwell_us)
{
    sweep_config_t cfg = base_config(r);
    cfg.output = output;
    cfg.range = *range;
    cfg.dwell_us = dwell_us;
    return start(r, TASK_SWEEP, &cfg);
}

uint64_t reader_register_time_us(const reader_t *r, const settings_t *settings)
{
    const sweep_config_t cfg = {
        .output = SIRFA_OUT_TX,
        .range = settings->register_range,
        .samples = settings->register_samples,
    };
    return sweep_time_us(r->sweep.hal, &cfg, settings->register_sweeps);
}

uint64_t reader_verify_time_us(const reader_t *r, const settings_t *settings,
                               const sirfa_range_t *range)
{
    const sweep_config_t cfg = {
        .output = SIRFA_OUT_TX,
        .range = *range,
        .samples = settings->verify_samples,
    };
    return sweep_time_us(r->sweep.hal, &cfg, settings->verify_sweeps);
}

static bool tone_ok(const reader_t *r)
{
    const sirfa_hal_t *hal = r->sweep.hal;
    return (r->last_point.flags & POINT_VALID) != 0U && hal->synth_locked(hal->ctx);
}

/* Mean in dB. A point needs a reading in more than half of the sweeps. */
static void average_sweeps(reader_t *r)
{
    for (size_t i = 0; i < r->measured.count; i++) {
        const int32_t n = r->valid[i];
        if (2 * n > r->sweeps) {
            const int32_t half = (r->sum_cdb[i] < 0) ? -n / 2 : n / 2;
            r->measured.response_cdb[i] = (int16_t)((r->sum_cdb[i] + half) / n);
        }
    }
}

/* Starts the next sweep of a measurement, if there is one. */
static bool next_sweep(reader_t *r)
{
    if (r->sweep_number >= r->sweeps) {
        return false;
    }
    const sweep_config_t cfg = r->sweep.cfg;
    if (sweep_start(&r->sweep, &cfg, handle_point, r) != SIRFA_OK) {
        return false;
    }
    r->sweep_number++;
    r->points_done = 0;
    return true;
}

static void identify_result(reader_t *r)
{
    if (r->best_slot < 0) {
        finish(r, RESULT_NO_PROFILES);
    } else if (r->score < r->settings.verify_threshold) {
        finish(r, RESULT_FAIL);
    } else if (r->second_slot >= 0 && r->settings.identify_margin > 0.0f &&
               r->score - r->second_score < r->settings.identify_margin) {
        finish(r, RESULT_AMBIGUOUS);
    } else {
        finish(r, RESULT_PASS);
    }
}

static void compare_profile(reader_t *r, uint32_t slot)
{
    const profile_t *p = &r->candidate;
    const profile_t *m = &r->measured;
    size_t used = 0;
    float score = 0.0f;
    bool valid = store_load(r->store, slot, &r->candidate) == SIRFA_OK &&
                 p->range.start_hz == m->range.start_hz &&
                 p->range.step_hz == m->range.step_hz && p->count == m->count;
    if (valid) {
        score = ncc(p->response_cdb, m->response_cdb, m->count, &used);
        valid = enough_points(r, used);
    }
    if (!valid) {
        r->skipped++;
        return;
    }
    r->profiles++;
    if (r->best_slot < 0 || score > r->score) {
        r->second_slot = r->best_slot;
        r->second_score = r->score;
        r->best_slot = (int)slot;
        r->score = score;
    } else if (r->second_slot < 0 || score > r->second_score) {
        r->second_slot = (int)slot;
        r->second_score = score;
    }
}

/* One profile in each call, or this many free slots, so that the main loop keeps
 * running. */
#define SLOTS_PER_POLL 64U

static void compare_next(reader_t *r)
{
    for (uint32_t i = 0; i < SLOTS_PER_POLL && r->next_slot < r->store->slots; i++) {
        const uint32_t slot = r->next_slot++;
        if (store_used(r->store, slot)) {
            compare_profile(r, slot);
            break;
        }
    }
    if (r->next_slot >= r->store->slots) {
        identify_result(r);
    }
}

static void sweep_finished(reader_t *r)
{
    switch (r->task) {
    case TASK_REGISTER:
        if (next_sweep(r)) {
            break;
        }
        average_sweeps(r);
        if (!enough_points(r, profile_valid_points(&r->measured))) {
            finish(r, RESULT_NO_DATA);
        } else {
            r->saved_slot = store_save(r->store, &r->measured);
            finish(r, r->saved_slot >= 0 ? RESULT_DONE : RESULT_NOT_SAVED);
        }
        break;
    case TASK_VERIFY:
        if (next_sweep(r)) {
            break;
        }
        average_sweeps(r);
        r->score = ncc(r->profile->response_cdb, r->measured.response_cdb, r->measured.count,
                       &r->compared);
        if (!enough_points(r, r->compared)) {
            finish(r, RESULT_NO_DATA);
        } else {
            finish(r, r->score >= r->settings.verify_threshold ? RESULT_PASS : RESULT_FAIL);
        }
        break;
    case TASK_IDENTIFY:
        if (next_sweep(r)) {
            break;
        }
        average_sweeps(r);
        if (!enough_points(r, profile_valid_points(&r->measured))) {
            finish(r, RESULT_NO_DATA);
        } else {
            r->comparing = true;
            rf_chain_end(&r->chain);
        }
        break;
    case TASK_TONE:
        /* The tone stays on until STOP, while the synthesizer is locked. */
        if (!tone_ok(r)) {
            sweep_stop(&r->sweep);
            finish(r, RESULT_LOCK_LOST);
        }
        break;
    default:
        finish(r, RESULT_DONE);
        break;
    }
}

bool reader_poll(reader_t *r)
{
    const rf_state_t state = rf_chain_poll(&r->chain);
    if (r->task == TASK_NONE) {
        return false;
    }
    if (r->comparing) {
        /* The RF chain is not needed any more, even if it fails now. */
        compare_next(r);
        return r->task != TASK_NONE;
    }
    if (state != RF_EMITTING) {
        /* The chain has already cut the supplies. */
        r->sweep.status = SWEEP_IDLE;
        finish(r, RESULT_RF_FAULT);
        return false;
    }
    if (sweep_poll(&r->sweep) == SWEEP_DONE) {
        sweep_finished(r);
    }
    return r->task != TASK_NONE;
}

bool reader_profile_is_foreign(const reader_t *r, const profile_t *profile)
{
    return memcmp(r->id, profile->reader, PROFILE_READER_SIZE) != 0;
}
