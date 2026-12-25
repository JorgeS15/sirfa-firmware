#include "sirfa/profile.h"

#include <math.h>
#include <string.h>

#include "sirfa/sweep.h"

#define FORMAT_VERSION 1U
static const uint8_t magic[4] = {'S', 'R', 'F', 'P'};

/* Offsets of the header fields. */
enum {
    OFF_MAGIC = 0,
    OFF_VERSION = 4,
    OFF_COUNT = 6,
    OFF_NAME = 8,
    OFF_READER = 32,
    OFF_START = 44,
    OFF_STEP = 52,
    OFF_TX_TARGET = 60,
    OFF_SAMPLES = 62,
};

static void put_le(uint8_t *p, uint64_t value, unsigned bytes)
{
    for (unsigned i = 0; i < bytes; i++) {
        p[i] = (uint8_t)(value >> (8U * i));
    }
}

static uint64_t get_le(const uint8_t *p, unsigned bytes)
{
    uint64_t value = 0;
    for (unsigned i = 0; i < bytes; i++) {
        value |= (uint64_t)p[i] << (8U * i);
    }
    return value;
}

static uint32_t crc32(const uint8_t *data, size_t size)
{
    uint32_t crc = 0xFFFFFFFFU;
    for (size_t i = 0; i < size; i++) {
        crc ^= data[i];
        for (unsigned bit = 0; bit < 8U; bit++) {
            crc = (crc >> 1) ^ ((crc & 1U) ? 0xEDB88320U : 0U);
        }
    }
    return ~crc;
}

bool profile_name_ok(const char *name)
{
    size_t length = 0;
    while (length < PROFILE_NAME_SIZE && name[length] != '\0') {
        if (name[length] < ' ' || name[length] > '~') {
            return false;
        }
        length++;
    }
    return length > 0U && length < PROFILE_NAME_SIZE;
}

int16_t profile_encode_db(float db)
{
    const float scaled = roundf(db * 100.0f);
    if (!(fabsf(scaled) <= 32767.0f)) {
        return PROFILE_NO_DATA;
    }
    return (int16_t)scaled;
}

size_t profile_valid_points(const profile_t *p)
{
    size_t valid = 0;
    for (size_t i = 0; i < p->count; i++) {
        valid += (p->response_cdb[i] != PROFILE_NO_DATA) ? 1U : 0U;
    }
    return valid;
}

size_t profile_save(const profile_t *p, uint8_t *buffer, size_t size)
{
    if (p->count > SIRFA_MAX_POINTS || !profile_name_ok(p->name)) {
        return 0;
    }
    const size_t body = PROFILE_HEADER_SIZE + 2U * (size_t)p->count;
    if (size < body + 4U) {
        return 0;
    }
    memset(buffer, 0, PROFILE_HEADER_SIZE);
    memcpy(buffer + OFF_MAGIC, magic, sizeof magic);
    put_le(buffer + OFF_VERSION, FORMAT_VERSION, 2);
    put_le(buffer + OFF_COUNT, p->count, 2);
    memcpy(buffer + OFF_NAME, p->name, strlen(p->name));
    memcpy(buffer + OFF_READER, p->reader, PROFILE_READER_SIZE);
    put_le(buffer + OFF_START, p->range.start_hz, 8);
    put_le(buffer + OFF_STEP, p->range.step_hz, 8);
    put_le(buffer + OFF_TX_TARGET, (uint16_t)p->tx_target_cdbm, 2);
    put_le(buffer + OFF_SAMPLES, p->samples, 2);
    for (size_t i = 0; i < p->count; i++) {
        put_le(buffer + PROFILE_HEADER_SIZE + 2U * i, (uint16_t)p->response_cdb[i], 2);
    }
    put_le(buffer + body, crc32(buffer, body), 4);
    return body + 4U;
}

bool profile_stored(const uint8_t *buffer, size_t size)
{
    if (size < PROFILE_HEADER_SIZE + 4U || memcmp(buffer, magic, sizeof magic) != 0 ||
        get_le(buffer + OFF_VERSION, 2) != FORMAT_VERSION) {
        return false;
    }
    const size_t count = (size_t)get_le(buffer + OFF_COUNT, 2);
    const size_t body = PROFILE_HEADER_SIZE + 2U * count;
    return count != 0U && count <= SIRFA_MAX_POINTS && size >= body + 4U &&
           get_le(buffer + body, 4) == crc32(buffer, body);
}

sirfa_status_t profile_load(profile_t *p, const uint8_t *buffer, size_t size)
{
    if (!profile_stored(buffer, size)) {
        return SIRFA_ERR_DATA;
    }
    const size_t count = (size_t)get_le(buffer + OFF_COUNT, 2);
    *p = (profile_t){0};
    memcpy(p->name, buffer + OFF_NAME, PROFILE_NAME_SIZE);
    memcpy(p->reader, buffer + OFF_READER, PROFILE_READER_SIZE);
    p->range.start_hz = get_le(buffer + OFF_START, 8);
    p->range.step_hz = get_le(buffer + OFF_STEP, 8);
    p->range.stop_hz = p->range.start_hz + (count - 1U) * p->range.step_hz;
    p->tx_target_cdbm = (int16_t)get_le(buffer + OFF_TX_TARGET, 2);
    p->samples = (uint16_t)get_le(buffer + OFF_SAMPLES, 2);
    p->count = (uint16_t)count;
    for (size_t i = 0; i < count; i++) {
        p->response_cdb[i] = (int16_t)get_le(buffer + PROFILE_HEADER_SIZE + 2U * i, 2);
    }
    if (!profile_name_ok(p->name) || p->samples == 0U ||
        sweep_point_count(SIRFA_OUT_TX, &p->range) != count) {
        return SIRFA_ERR_DATA;
    }
    return SIRFA_OK;
}

float ncc(const int16_t *a, const int16_t *b, size_t count, size_t *used)
{
    /* Integer sums are exact: 2001 x 32767^2 is far below 2^63. */
    int64_t n = 0, sa = 0, sb = 0, saa = 0, sbb = 0, sab = 0;
    for (size_t i = 0; i < count; i++) {
        if (a[i] == PROFILE_NO_DATA || b[i] == PROFILE_NO_DATA) {
            continue;
        }
        n++;
        sa += a[i];
        sb += b[i];
        saa += (int64_t)a[i] * a[i];
        sbb += (int64_t)b[i] * b[i];
        sab += (int64_t)a[i] * b[i];
    }
    if (used != NULL) {
        *used = (size_t)n;
    }
    /* n times the sums of the products of the deviations. */
    const int64_t va = n * saa - sa * sa;
    const int64_t vb = n * sbb - sb * sb;
    const int64_t cov = n * sab - sa * sb;
    if (va <= 0 || vb <= 0) {
        return 0.0f;
    }
    return (float)((double)cov / (sqrt((double)va) * sqrt((double)vb)));
}
