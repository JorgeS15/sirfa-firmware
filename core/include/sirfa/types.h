/* Common types and limits of the SIRFA reader. */
#ifndef SIRFA_TYPES_H
#define SIRFA_TYPES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SIRFA_MHZ 1000000ULL
#define SIRFA_GHZ 1000000000ULL

/* 4 to 8 GHz in 2 MHz steps. A profile of this size fits in one 4 kB flash sector. */
#define SIRFA_MAX_POINTS 2001U

typedef enum {
    SIRFA_OK = 0,
    SIRFA_ERR_ARG,   /* value outside the allowed range */
    SIRFA_ERR_STATE, /* not possible in the current state */
    SIRFA_ERR_DATA   /* stored data is damaged or incompatible */
} sirfa_status_t;

/* RF outputs of the reader. Only one is active at a time. */
typedef enum {
    SIRFA_OUT_TX = 0, /* main chain (RFAUX8), TX antenna, level controlled */
    SIRFA_OUT_RF8,    /* J7 / J6 */
    SIRFA_OUT_RF16,   /* J1 / J2 */
    SIRFA_OUT_RF32,   /* J12 / J11 */
    SIRFA_OUT_COUNT
} sirfa_output_t;

typedef struct {
    uint64_t start_hz;
    uint64_t stop_hz;
    uint64_t step_hz;
} sirfa_range_t;

#endif
