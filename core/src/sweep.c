#include "sirfa/sweep.h"

#include <math.h>

#include "sirfa/ad8318.h"
#include "sirfa/attenuator.h"

/* The LFCN-6000D+ filter is used up to 6 GHz, the end of its passband. */
#define FILTER_6G_MAX_HZ 6000000000ULL

#define COUPLING_DB 21.0f /* FPC06076: 20 to 22 dB */
#define TX_STEP_DB ATT_STEP_DB
#define RX_STEP_DB (2.0f * ATT_STEP_DB) /* two attenuators with the same code */
#define WINDOW_MARGIN_DB 0.1f

#define LOCK_TIMEOUT_US 10000U
/* Attenuators and switches need less than 0.5 us and the filter of the ADC
 * inputs 1.1 us. */
#define SETTLE_US 2U
#define MAX_CORRECTIONS 3U

enum { PHASE_TUNE, PHASE_LOCK, PHASE_SETTLE, PHASE_DWELL };

static void set_tx(sweep_t *s, uint8_t code)
{
    s->hal->tx_att_lines(s->hal->ctx, att_code_to_lines(code));
}

static void set_rx(sweep_t *s, uint8_t code)
{
    s->hal->rx_att_lines(s->hal->ctx, att_code_to_lines(code));
}

static uint32_t elapsed(const sweep_t *s)
{
    return s->hal->now_us(s->hal->ctx) - s->t0;
}

static void enter(sweep_t *s, int phase)
{
    s->phase = phase;
    s->t0 = s->hal->now_us(s->hal->ctx);
}

uint32_t sweep_point_count(sirfa_output_t output, const sirfa_range_t *range)
{
    const sirfa_range_t limits = adf4371_output_range(output);
    if (limits.stop_hz == 0U || range->step_hz == 0U || range->start_hz < limits.start_hz ||
        range->stop_hz > limits.stop_hz || range->start_hz > range->stop_hz) {
        return 0;
    }
    /* limits.step_hz is the grid of the output. Below 4 GHz the divider makes
     * the grid finer, so this check is on the safe side. */
    if (range->step_hz % limits.step_hz != 0U || range->start_hz % limits.step_hz != 0U) {
        return 0;
    }
    const uint64_t count = (range->stop_hz - range->start_hz) / range->step_hz + 1U;
    return (count <= SIRFA_MAX_POINTS) ? (uint32_t)count : 0U;
}

uint64_t sweep_time_us(const sirfa_hal_t *hal, const sweep_config_t *cfg, uint32_t sweeps)
{
    /* The outputs without detector wait the dwell time instead of reading. */
    const uint64_t rest_us = (cfg->output == SIRFA_OUT_TX)
                                 ? (uint64_t)cfg->samples * hal->sample_ns / 1000U
                                 : cfg->dwell_us;
    return (uint64_t)sweeps * sweep_point_count(cfg->output, &cfg->range) *
           (SWEEP_POINT_US + rest_us);
}

void sweep_init(sweep_t *s, const sirfa_hal_t *hal)
{
    *s = (sweep_t){.hal = hal, .status = SWEEP_IDLE};
}

sirfa_status_t sweep_start(sweep_t *s, const sweep_config_t *cfg, sweep_point_fn on_point,
                           void *user)
{
    if (s->status == SWEEP_RUNNING) {
        return SIRFA_ERR_STATE;
    }
    const uint32_t count = sweep_point_count(cfg->output, &cfg->range);
    if (count == 0U || cfg->samples == 0U) {
        return SIRFA_ERR_ARG;
    }
    sweep_stop(s); /* also ends a tone that was being held */
    s->cfg = *cfg;
    s->on_point = on_point;
    s->user = user;
    s->index = 0;
    s->count = count;
    s->attempts = 0;
    s->tx_code = cfg->tx_agc ? ATT_CODE_MAX : cfg->tx_code;
    s->rx_code = cfg->rx_agc ? ATT_CODE_MAX : cfg->rx_code;
    s->status = SWEEP_RUNNING;
    s->output_on = false;
    enter(s, PHASE_TUNE);
    return SIRFA_OK;
}

void sweep_stop(sweep_t *s)
{
    set_tx(s, ATT_CODE_MAX);
    set_rx(s, ATT_CODE_MAX);
    adf4371_outputs_off(s->hal);
    s->status = SWEEP_IDLE;
}

static uint64_t point_freq(const sweep_t *s)
{
    return s->cfg.range.start_hz + (uint64_t)s->index * s->cfg.range.step_hz;
}

static void finish_point(sweep_t *s, const sweep_point_t *point)
{
    if (s->on_point != NULL) {
        s->on_point(s->user, s->index, point);
    }
    s->attempts = 0;
    s->index++;
    if (s->index < s->count) {
        enter(s, PHASE_TUNE);
        return;
    }
    if (!s->cfg.hold || (point->flags & POINT_VALID) == 0U) {
        sweep_stop(s);
    }
    s->status = SWEEP_DONE;
}

static void tune(sweep_t *s)
{
    const uint64_t freq = point_freq(s);
    adf4371_plan_t plan;

    /* Little power leaves the antenna while the frequency changes. */
    set_tx(s, ATT_CODE_MAX);
    if (s->cfg.output == SIRFA_OUT_TX) {
        s->hal->filter_line(s->hal->ctx, freq <= FILTER_6G_MAX_HZ);
    }
    if (adf4371_plan(s->cfg.output, freq, &plan) != SIRFA_OK) {
        /* Ruled out by sweep_point_count(). */
        finish_point(s, &(sweep_point_t){.freq_hz = freq, .flags = POINT_NO_LOCK});
        return;
    }
    adf4371_tune(s->hal, &plan);
    s->attempts++;
    enter(s, PHASE_LOCK);
}

static void wait_lock(sweep_t *s)
{
    /* The lock line may still show the previous frequency, so it only counts
     * after the time of the automatic calibration. */
    if (elapsed(s) < ADF4371_AUTOCAL_US) {
        return;
    }
    if (s->hal->synth_locked(s->hal->ctx)) {
        if (!s->output_on) {
            /* Only after the first lock, so that the old frequency never comes out. */
            adf4371_output_on(s->hal, s->cfg.output);
            s->output_on = true;
        }
        if (s->cfg.output != SIRFA_OUT_TX) {
            enter(s, PHASE_DWELL);
            return;
        }
        set_tx(s, s->tx_code);
        set_rx(s, s->rx_code);
        s->tx_tries = 0;
        s->rx_tries = 0;
        enter(s, PHASE_SETTLE);
    } else if (elapsed(s) >= LOCK_TIMEOUT_US) {
        if (s->attempts < 2U) {
            enter(s, PHASE_TUNE);
        } else {
            finish_point(
                s, &(sweep_point_t){.freq_hz = point_freq(s), .flags = POINT_NO_LOCK});
        }
    }
}

/* New code of the RX attenuators, from the level at the detector. */
static uint8_t correct_rx(const sweep_t *s, const ad8318_law_t *law, float det_dbm)
{
    if (det_dbm < law->min_dbm) {
        return 0; /* the reading says nothing below the range: open and read again */
    }
    if (det_dbm > law->max_dbm) {
        return ATT_CODE_MAX;
    }
    return att_adjust(s->rx_code, det_dbm - s->cfg.rx_target_dbm, RX_STEP_DB);
}

static bool in_range(const ad8318_law_t *law, float dbm)
{
    return dbm >= law->min_dbm && dbm <= law->max_dbm;
}

static void measure(sweep_t *s)
{
    const uint64_t freq = point_freq(s);
    const ad8318_law_t law = ad8318_law(freq);
    const sirfa_detectors_t v = s->hal->read_detectors(s->hal->ctx, s->cfg.samples);

    const float tx_dbm = ad8318_power_dbm(&law, v.txc_v) + COUPLING_DB;
    const float tx_error = tx_dbm - s->cfg.tx_target_dbm;
    const bool tx_ok =
        !s->cfg.tx_agc || fabsf(tx_error) <= TX_STEP_DB / 2.0f + WINDOW_MARGIN_DB;
    if (!tx_ok && s->tx_tries < MAX_CORRECTIONS) {
        const uint8_t code = att_adjust(s->tx_code, tx_error, TX_STEP_DB);
        if (code != s->tx_code) {
            s->tx_code = code;
            s->tx_tries++;
            set_tx(s, code);
            enter(s, PHASE_SETTLE);
            return;
        }
    }

    const float det_dbm = ad8318_power_dbm(&law, v.rx_v);
    const bool rx_ok =
        !s->cfg.rx_agc ||
        fabsf(det_dbm - s->cfg.rx_target_dbm) <= RX_STEP_DB / 2.0f + WINDOW_MARGIN_DB;
    if (!rx_ok && s->rx_tries < MAX_CORRECTIONS) {
        const uint8_t code = correct_rx(s, &law, det_dbm);
        if (code != s->rx_code) {
            s->rx_code = code;
            s->rx_tries++;
            set_rx(s, code);
            enter(s, PHASE_SETTLE);
            return;
        }
    }

    sweep_point_t p = {
        .freq_hz = freq,
        .tx_dbm = tx_dbm,
        .reflected_dbm = ad8318_power_dbm(&law, v.txi_v) + COUPLING_DB,
        .rx_dbm = det_dbm + (float)s->rx_code * RX_STEP_DB,
        .tx_code = s->tx_code,
        .rx_code = s->rx_code,
        .flags = POINT_VALID,
    };
    p.response_db = p.rx_dbm - p.tx_dbm;
    if (!tx_ok) {
        p.flags |= POINT_TX_LEVEL;
    }
    if (!rx_ok) {
        p.flags |= POINT_RX_LEVEL;
    }
    if (!in_range(&law, det_dbm) || !in_range(&law, tx_dbm - COUPLING_DB)) {
        p.flags |= POINT_RANGE;
    }
    finish_point(s, &p);
}

sweep_status_t sweep_poll(sweep_t *s)
{
    if (s->status != SWEEP_RUNNING) {
        return s->status;
    }
    switch (s->phase) {
    case PHASE_TUNE:
        tune(s);
        break;
    case PHASE_LOCK:
        wait_lock(s);
        break;
    case PHASE_SETTLE:
        if (elapsed(s) >= SETTLE_US) {
            measure(s);
        }
        break;
    case PHASE_DWELL:
    default:
        if (elapsed(s) >= s->cfg.dwell_us) {
            finish_point(s, &(sweep_point_t){.freq_hz = point_freq(s), .flags = POINT_VALID});
        }
        break;
    }
    return s->status;
}
