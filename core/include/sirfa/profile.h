/* Tag profile: the response stored by "Register tag". */
#ifndef SIRFA_PROFILE_H
#define SIRFA_PROFILE_H

#include "sirfa/types.h"

#define PROFILE_NAME_SIZE 24U   /* with the final zero */
#define PROFILE_READER_SIZE 12U /* unique ID of the MCU, 96 bits */
#define PROFILE_NO_DATA INT16_MIN

/* Largest stored profile: fits in one 4 kB sector of the flash. */
#define PROFILE_HEADER_SIZE 64U
#define PROFILE_MAX_BYTES (PROFILE_HEADER_SIZE + 2U * SIRFA_MAX_POINTS + 4U)

typedef struct {
    char name[PROFILE_NAME_SIZE];
    uint8_t reader[PROFILE_READER_SIZE]; /* reader that made the profile */
    sirfa_range_t range;
    int16_t tx_target_cdbm; /* 0.01 dBm */
    uint16_t samples;
    uint16_t count;
    int16_t response_cdb[SIRFA_MAX_POINTS]; /* 0.01 dB, or PROFILE_NO_DATA */
} profile_t;

/* Name of 1 to 23 printable ASCII characters. */
bool profile_name_ok(const char *name);

int16_t profile_encode_db(float db);
size_t profile_valid_points(const profile_t *p);

/* Stored format: little endian, with a version and a CRC-32 at the end.
 * profile_save() returns the number of bytes, or 0 if they do not fit. */
size_t profile_save(const profile_t *p, uint8_t *buffer, size_t size);
/* True if the buffer starts with an intact profile. */
bool profile_stored(const uint8_t *buffer, size_t size);
sirfa_status_t profile_load(profile_t *p, const uint8_t *buffer, size_t size);

/* Normalized cross-correlation of two responses, from -1 to 1. Points without
 * data in either one are left out; `used` returns how many were compared.
 * The result is 0 if a response has no variation. */
float ncc(const int16_t *a, const int16_t *b, size_t count, size_t *used);

#endif
