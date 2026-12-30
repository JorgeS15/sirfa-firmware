#include "sim_reader.h"

#include <math.h>
#include <string.h>

#include "sirfa/ad8318.h"

#define LOCK_US 3254U
#define ADC_VREF 2.5
/* Power-good of a regulator: it rises with the enable line, and then stays low until
 * the output is there. */
#define PG_STALE_US 50U
#define PG_RISE_US 1500U
#define VCO_FALL_US 1000000U /* 5V_VCO without a load, to 2.8 V */
#define NO_SIGNAL_DBM (-100.0)

static double uniform(uint32_t *state)
{
    /* xorshift32: the same sequence on every computer. */
    *state ^= *state << 13;
    *state ^= *state >> 17;
    *state ^= *state << 5;
    return (double)*state / 4294967296.0;
}

static double gaussian(uint32_t *state)
{
    double sum = 0.0;
    for (int i = 0; i < 12; i++) {
        sum += uniform(state);
    }
    return sum - 6.0;
}

static void check(sim_reader_t *s, bool ok, const char *rule)
{
    if (!ok) {
        s->violations++;
        s->violation = rule;
    }
}

/* Attenuation of one HMC425A: a low line inserts its section. */
static double attenuation_db(uint8_t lines)
{
    static const double section[6] = {16.0, 8.0, 4.0, 2.0, 1.0, 0.5};
    double total = 0.0;
    for (int i = 0; i < 6; i++) {
        total += (lines & (1U << i)) ? 0.0 : section[i];
    }
    return total;
}

static bool locked(const sim_reader_t *s)
{
    return s->synth_on && !s->never_lock && s->vco_ghz >= 4.0 && s->vco_ghz <= 8.0 &&
           s->time_us - s->tuned_at >= LOCK_US &&
           !(s->vco_ghz >= s->no_lock_from_ghz && s->vco_ghz <= s->no_lock_to_ghz);
}

double sim_output_ghz(const sim_reader_t *s, sirfa_output_t output)
{
    if (!s->synth_on) {
        return 0.0;
    }
    switch (output) {
    case SIRFA_OUT_TX:
        return (s->reg[0x72] & 0x08U) ? s->vco_ghz : 0.0;
    case SIRFA_OUT_RF8:
        return (s->reg[0x25] & 0x04U) ? s->vco_ghz / (1U << ((s->reg[0x24] >> 4) & 7U)) : 0.0;
    case SIRFA_OUT_RF16:
        return (s->reg[0x25] & 0x08U) ? 2.0 * s->vco_ghz : 0.0;
    case SIRFA_OUT_RF32:
        return (s->reg[0x25] & 0x10U) ? 4.0 * s->vco_ghz : 0.0;
    default:
        return 0.0;
    }
}

double sim_tx_dbm(const sim_reader_t *s)
{
    const double f = sim_output_ghz(s, SIRFA_OUT_TX);
    if (f <= 0.0 || !s->rail[SIRFA_RAIL_LDO6]) {
        return NO_SIGNAL_DBM;
    }
    /* Typical maximum of the budget: 19.5 dBm at 4 GHz and 15.3 dBm at 8 GHz. */
    return 19.5 - (f - 4.0) * (19.5 - 15.3) / 4.0 - attenuation_db(s->tx_lines) - s->tx_loss_db;
}

double sim_path_db(const sim_reader_t *s, double f)
{
    double db = -s->path_loss_db - 1.5 * (f - 4.0) + 0.5 * sin(7.0 * f);
    for (int i = 0; i < SIM_NOTCHES; i++) {
        const double x = (f - s->tag.freq_ghz[i]) / s->tag.width_ghz[i];
        db -= s->tag.depth_db[i] / (1.0 + x * x);
    }
    return db;
}

sim_tag_t sim_make_tag(uint32_t seed)
{
    sim_tag_t tag;
    uint32_t state = seed * 2654435761U + 1U;
    for (int i = 0; i < SIM_NOTCHES; i++) {
        tag.freq_ghz[i] = 4.2 + 3.6 * uniform(&state);
        tag.depth_db[i] = 5.0 + 8.0 * uniform(&state);
        tag.width_ghz[i] = 0.02 + 0.06 * uniform(&state);
    }
    return tag;
}

static uint32_t hal_now(void *ctx)
{
    sim_reader_t *s = ctx;
    return s->time_us++;
}

static bool hal_supply(void *ctx)
{
    return ((sim_reader_t *)ctx)->supply;
}

static void hal_rail(void *ctx, sirfa_rail_t rail, bool on)
{
    sim_reader_t *s = ctx;
    if (on && !s->rail[rail]) {
        s->rail_on_at[rail] = s->time_us;
        s->rail_risen[rail] = false;
    }
    if (on) {
        const bool *r = s->rail;
        switch (rail) {
        case SIRFA_RAIL_BUCK:
            break;
        case SIRFA_RAIL_CPI:
        case SIRFA_RAIL_BOOST:
        case SIRFA_RAIL_LDO1:
        case SIRFA_RAIL_LDO2:
            check(s, r[SIRFA_RAIL_BUCK], "rail on without the buck");
            break;
        case SIRFA_RAIL_LDO3:
            check(s, r[SIRFA_RAIL_CPI], "LDO3 on without the charge pump");
            break;
        case SIRFA_RAIL_LDO6:
            check(s, r[SIRFA_RAIL_BOOST], "LDO6 on without the boost");
            check(s, r[SIRFA_RAIL_LDO2] && r[SIRFA_RAIL_LDO3],
                  "amplifiers on without the control supplies");
            check(s, s->tx_lines == 0U && s->rx_lines == 0U,
                  "amplifiers on with low attenuation");
            break;
        case SIRFA_RAIL_LDO4:
            check(s, r[SIRFA_RAIL_LDO1], "5V_VCO on without 3V3_SYN");
            check(s, r[SIRFA_RAIL_BOOST], "5 V LDO on without the boost");
            break;
        default:
            check(s, r[SIRFA_RAIL_BOOST], "5 V LDO on without the boost");
            break;
        }
    } else if (!s->rail[rail]) {
        return; /* already off */
    } else if (rail == SIRFA_RAIL_LDO4) {
        check(s, !s->synth_on, "synthesizer supply off with SYN_CE high");
        s->vco_off_at = s->time_us;
        s->vco_charged = true;
    } else if (rail == SIRFA_RAIL_LDO1 || rail == SIRFA_RAIL_BUCK) {
        check(s, !s->synth_on, "synthesizer supply off with SYN_CE high");
        check(s, s->rail_broken[rail] ||
                     (!s->rail[SIRFA_RAIL_LDO4] &&
                      (!s->vco_charged || s->time_us - s->vco_off_at >= VCO_FALL_US)),
              "3V3_SYN off with 5V_VCO still charged");
    } else if (rail == SIRFA_RAIL_LDO2) {
        check(s, s->rail_broken[rail] || !s->rail[SIRFA_RAIL_LDO3], "3V3_CTRL off before -2V5");
        check(s, s->tx_lines == 0U && s->rx_lines == 0U && !s->filter,
              "control line high without 3V3_CTRL");
    } else if (rail == SIRFA_RAIL_LDO3) {
        check(s, !s->rail[SIRFA_RAIL_LDO6], "-2V5 off with the amplifiers on");
    }
    s->rail[rail] = on;
    s->time_us += 1U;
}

static bool hal_rail_good(void *ctx, sirfa_rail_t rail)
{
    sim_reader_t *s = ctx;
    check(s, rail != SIRFA_RAIL_BOOST && rail != SIRFA_RAIL_CPI, "rail without power-good");
    if (s->rail[rail] && !s->rail_risen[rail]) {
        const uint32_t on_for = s->time_us - s->rail_on_at[rail];
        s->rail_risen[rail] = on_for >= PG_RISE_US;
        if (!s->rail_risen[rail]) {
            return on_for < PG_STALE_US;
        }
    }
    /* The pull-up of the buck is always supplied. */
    return s->rail[rail] ? !s->rail_broken[rail] : rail == SIRFA_RAIL_BUCK;
}

static void hal_detectors(void *ctx, bool on)
{
    sim_reader_t *s = ctx;
    check(s, !on || s->rail[SIRFA_RAIL_LDO5], "detectors on without 5V_DET");
    s->detectors = on;
}

static void hal_synth_enable(void *ctx, bool on)
{
    sim_reader_t *s = ctx;
    check(s, !on || (s->rail[SIRFA_RAIL_LDO1] && s->rail[SIRFA_RAIL_LDO4]),
          "SYN_CE high without its supplies");
    s->synth_on = on;
    if (!on) {
        memset(s->reg, 0, sizeof s->reg);
        s->reg[0x00] = 0x18; /* 4-wire SPI after power-up */
        s->vco_ghz = 0.0;
    }
}

static void hal_synth_write(void *ctx, uint16_t reg, uint8_t value)
{
    sim_reader_t *s = ctx;
    s->time_us++;
    check(s, s->synth_on, "SPI write with the synthesizer off");
    check(s, reg == 0x00U || s->reg[0x00] == 0x00U, "SPI write before the 3-wire setup");
    check(s, reg < 0x80U, "register out of range");
    s->reg[reg & 0x7FU] = value;
    if (reg != 0x10U) {
        return;
    }

    const uint8_t *r = s->reg;
    const double integer = (double)((r[0x11] << 8) | r[0x10]);
    const double frac1 =
        (double)(((uint32_t)(r[0x17] & 1U) << 24) | ((uint32_t)r[0x16] << 16) |
                 ((uint32_t)r[0x15] << 8) | r[0x14]);
    const double frac2 = (double)(((r[0x18] & 0x7FU) << 7) | (r[0x17] >> 1));
    const double mod2 = (double)(((r[0x1A] & 0x3FU) << 8) | r[0x19]);
    const double second = (r[0x2B] & 0x10U) ? frac2 / mod2 : 0.0;
    s->vco_ghz = 0.1 * (integer + (frac1 + second) / 33554432.0);
    s->tuned_at = s->time_us;
    s->tunes++;
}

static uint8_t hal_synth_read(void *ctx, uint16_t reg)
{
    return ((sim_reader_t *)ctx)->reg[reg & 0x7FU];
}

static bool hal_locked(void *ctx)
{
    return locked(ctx);
}

static void hal_tx_att(void *ctx, uint8_t lines)
{
    sim_reader_t *s = ctx;
    check(s, lines == 0U || s->rail[SIRFA_RAIL_LDO2], "TX attenuator line high without supply");
    s->tx_lines = lines;
}

static void hal_rx_att(void *ctx, uint8_t lines)
{
    sim_reader_t *s = ctx;
    check(s, lines == 0U || s->rail[SIRFA_RAIL_LDO2], "RX attenuator line high without supply");
    s->rx_lines = lines;
}

static void hal_filter(void *ctx, bool level)
{
    sim_reader_t *s = ctx;
    check(s, !level || s->rail[SIRFA_RAIL_LDO2], "FILT_SEL high without supply");
    s->filter = level;
}

static float detector_volts(sim_reader_t *s, double freq_ghz, double dbm, uint16_t samples)
{
    /* The curve is limited at both ends, outside the specified range. */
    const double in = 10.0 * log10(pow(10.0, dbm / 10.0) + pow(10.0, -8.0));
    const ad8318_law_t law = ad8318_law((uint64_t)(freq_ghz * 1e9));
    double v = ad8318_voltage(&law, (float)fmin(in, 5.0));
    v += gaussian(&s->rng) * s->noise_v / sqrt((double)samples);
    v = fmax(0.0, fmin(ADC_VREF, v));
    return (float)(round(v / ADC_VREF * 65535.0) / 65535.0 * ADC_VREF);
}

static sirfa_detectors_t hal_detectors_read(void *ctx, uint16_t samples)
{
    sim_reader_t *s = ctx;
    check(s, s->detectors, "reading with the detectors off");
    s->time_us += samples;
    const double f = s->vco_ghz;
    const double tx = sim_tx_dbm(s);
    const double rx = tx + sim_path_db(s, f) - 2.0 * attenuation_db(s->rx_lines);
    return (sirfa_detectors_t){
        .rx_v = detector_volts(s, f, rx, samples),
        .txc_v = detector_volts(s, f, tx - 21.0, samples),
        .txi_v = detector_volts(s, f, tx - 31.0, samples), /* 10 dB return loss */
    };
}

void sim_init(sim_reader_t *s, sirfa_hal_t *hal)
{
    *s = (sim_reader_t){
        .rng = 2463534242U,
        .supply = true,
        .path_loss_db = 32.0,
        .noise_v = 0.001,
        .tag = sim_make_tag(1),
    };
    s->reg[0x00] = 0x18;
    *hal = (sirfa_hal_t){
        .ctx = s,
        .now_us = hal_now,
        .sample_ns = 1000,
        .supply_ok = hal_supply,
        .rail_enable = hal_rail,
        .rail_good = hal_rail_good,
        .detectors_enable = hal_detectors,
        .synth_enable = hal_synth_enable,
        .synth_write = hal_synth_write,
        .synth_read = hal_synth_read,
        .synth_locked = hal_locked,
        .tx_att_lines = hal_tx_att,
        .rx_att_lines = hal_rx_att,
        .filter_line = hal_filter,
        .read_detectors = hal_detectors_read,
    };
}
