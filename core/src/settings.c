#include "sirfa/settings.h"

#include <string.h>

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

/* ---- Copy in the flash ---- */

#define PACKED_VERSION 1U /* change it when a field is added or moved */
#define CRC_OFFSET (SETTINGS_PACKED_SIZE - 4U)

static uint32_t crc32(const uint8_t *data, size_t size)
{
    uint32_t crc = UINT32_MAX;
    for (size_t i = 0; i < size; i++) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc >> 1) ^ (0xEDB88320U & (0U - (crc & 1U)));
        }
    }
    return ~crc;
}

/* One function goes through the fields in both directions, so the two can never
 * disagree. */
typedef struct {
    uint8_t *bytes;
    size_t at;
    bool writing;
} codec_t;

static void code(codec_t *c, uint64_t *value, unsigned size)
{
    if (!c->writing) {
        *value = 0;
    }
    for (unsigned i = 0; i < size; i++) {
        if (c->writing) {
            c->bytes[c->at] = (uint8_t)(*value >> (8U * i));
        } else {
            *value |= (uint64_t)c->bytes[c->at] << (8U * i);
        }
        c->at++;
    }
}

static void code_u16(codec_t *c, uint16_t *value)
{
    uint64_t v = *value;
    code(c, &v, 2);
    *value = (uint16_t)v;
}

static void code_u8(codec_t *c, uint8_t *value)
{
    uint64_t v = *value;
    code(c, &v, 1);
    *value = (uint8_t)v;
}

static void code_bool(codec_t *c, bool *value)
{
    uint64_t v = *value ? 1U : 0U;
    code(c, &v, 1);
    *value = v != 0U;
}

static void code_float(codec_t *c, float *value)
{
    uint32_t bits;
    memcpy(&bits, value, sizeof bits);
    uint64_t v = bits;
    code(c, &v, 4);
    bits = (uint32_t)v;
    memcpy(value, &bits, sizeof bits);
}

static void code_all(codec_t *c, uint64_t *version, uint64_t *sequence, settings_t *s)
{
    code(c, version, 4);
    code(c, sequence, 4);
    code(c, &s->register_range.start_hz, 8);
    code(c, &s->register_range.stop_hz, 8);
    code(c, &s->register_range.step_hz, 8);
    code_u16(c, &s->register_samples);
    code_u8(c, &s->register_sweeps);
    code_float(c, &s->verify_threshold);
    code_u16(c, &s->verify_samples);
    code_u8(c, &s->verify_sweeps);
    code_float(c, &s->identify_margin);
    code_u8(c, &s->min_usable_pct);
    code_bool(c, &s->tx_agc);
    code_float(c, &s->tx_target_dbm);
    code_float(c, &s->tx_att_db);
    code_bool(c, &s->rx_agc);
    code_float(c, &s->rx_target_dbm);
    code_float(c, &s->rx_att_db);
    code_u16(c, &s->rf_idle_minutes);
    code_u8(c, &s->brightness_pct);
    code_bool(c, &s->privacy);
    code_u8(c, &s->language);
}

void settings_pack(const settings_t *s, uint32_t sequence, uint8_t bytes[SETTINGS_PACKED_SIZE])
{
    settings_t copy = *s;
    uint64_t version = PACKED_VERSION, number = sequence;
    memset(bytes, 0, SETTINGS_PACKED_SIZE);
    code_all(&(codec_t){.bytes = bytes, .writing = true}, &version, &number, &copy);
    uint64_t crc = crc32(bytes, CRC_OFFSET);
    code(&(codec_t){.bytes = bytes, .at = CRC_OFFSET, .writing = true}, &crc, 4);
}

bool settings_unpack(settings_t *s, uint32_t *sequence, const uint8_t bytes[SETTINGS_PACKED_SIZE])
{
    uint8_t copy[SETTINGS_PACKED_SIZE];
    settings_t read = settings_default();
    uint64_t version = 0, number = 0, crc = 0;
    memcpy(copy, bytes, sizeof copy);
    code(&(codec_t){.bytes = copy, .at = CRC_OFFSET}, &crc, 4);
    if (crc != crc32(copy, CRC_OFFSET)) {
        return false;
    }
    code_all(&(codec_t){.bytes = copy}, &version, &number, &read);
    if (version != PACKED_VERSION || !settings_valid(&read)) {
        return false;
    }
    *s = read;
    *sequence = (uint32_t)number;
    return true;
}
