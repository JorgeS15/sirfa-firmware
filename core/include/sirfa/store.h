/* Memory of the tag profiles: one 4 kB flash sector for each slot. */
#ifndef SIRFA_STORE_H
#define SIRFA_STORE_H

#include "sirfa/profile.h"

#define STORE_SLOTS 64U

typedef struct {
    void *ctx;
    /* Each returns false if the memory fails. write() replaces the whole slot. */
    bool (*read)(void *ctx, uint32_t slot, uint8_t *data, size_t size);
    bool (*write)(void *ctx, uint32_t slot, const uint8_t *data, size_t size);
    bool (*erase)(void *ctx, uint32_t slot);
    uint8_t buffer[PROFILE_MAX_BYTES]; /* used by the functions below */
} sirfa_store_t;

/* SIRFA_ERR_DATA if the slot is empty or damaged. */
sirfa_status_t store_load(sirfa_store_t *store, uint32_t slot, profile_t *profile);

/* Saves in the first free slot and reads it back. Returns the slot, or -1 if
 * the memory is full or fails. */
int store_save(sirfa_store_t *store, const profile_t *profile);

/* SIRFA_ERR_DATA if the slot has no profile or the memory fails. */
sirfa_status_t store_delete(sirfa_store_t *store, uint32_t slot);

#endif
