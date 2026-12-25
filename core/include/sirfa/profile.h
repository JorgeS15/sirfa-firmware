/* Tag profile: the response stored by "Register tag". */
#ifndef SIRFA_PROFILE_H
#define SIRFA_PROFILE_H

#include "sirfa/types.h"

#define PROFILE_NAME_SIZE 24U   /* with the final zero */
#define PROFILE_READER_SIZE 12U /* unique ID of the MCU, 96 bits */
#define PROFILE_NO_DATA INT16_MIN

/* Packed profile. The first 8 bytes (magic, version, sweeps and number of points)
 * are not encrypted in the memory. */
#define PROFILE_PUBLIC_SIZE 8U
#define PROFILE_HEADER_SIZE 64U
#define PROFILE_MAX_BYTES (PROFILE_HEADER_SIZE + 2U * SIRFA_MAX_POINTS)

typedef struct {
    char name[PROFILE_NAME_SIZE];
    uint8_t reader[PROFILE_READER_SIZE]; /* reader that made the profile */
    sirfa_range_t range;
    int16_t tx_target_cdbm; /* 0.01 dBm, or PROFILE_NO_DATA without the TX AGC */
    uint16_t samples; /* conversions averaged at each point */
    uint8_t sweeps;   /* sweeps averaged */
    uint16_t count;
    int16_t response_cdb[SIRFA_MAX_POINTS]; /* 0.01 dB, or PROFILE_NO_DATA */
} profile_t;

/* Name of 1 to 23 printable ASCII characters. */
bool profile_name_ok(const char *name);

int16_t profile_encode_db(float db);
size_t profile_valid_points(const profile_t *p);

/* Little-endian bytes, with a format version. profile_pack() returns the number
 * of bytes, or 0 if they do not fit. */
size_t profile_pack(const profile_t *p, uint8_t *buffer, size_t size);
sirfa_status_t profile_unpack(profile_t *p, const uint8_t *buffer, size_t size);

/* These look only at the first PROFILE_PUBLIC_SIZE bytes. The size is 0 if they
 * are not of a profile that this version can read. */
bool profile_has_magic(const uint8_t *buffer);
size_t profile_packed_size(const uint8_t *buffer);

/* Normalized cross-correlation of two responses, from -1 to 1. Points without
 * data in either one are left out; `used` returns how many were compared.
 * The result is 0 if a response has no variation. */
float ncc(const int16_t *a, const int16_t *b, size_t count, size_t *used);

#endif
