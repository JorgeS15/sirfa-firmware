/* Memory of the tag profiles: one 4 kB flash sector for each slot, encrypted
 * and authenticated with AES-GCM. docs/storage.md has the format. */
#ifndef SIRFA_STORE_H
#define SIRFA_STORE_H

#include "sirfa/profile.h"

#define STORE_SECTOR_SIZE 4096U
#define STORE_NONCE_SIZE 12U
#define STORE_TAG_SIZE 16U
#define STORE_MAX_BYTES (PROFILE_MAX_BYTES + STORE_NONCE_SIZE + STORE_TAG_SIZE)

/* AES-GCM and random numbers, the last ones from the RNG block of the MCU. The key never
 * leaves this interface. */
typedef struct {
    void *ctx;
    bool (*random)(void *ctx, uint8_t *data, size_t size);
    /* Both work in place. `extra` is authenticated but not encrypted. */
    bool (*seal)(void *ctx, const uint8_t nonce[STORE_NONCE_SIZE], const uint8_t *extra,
                 size_t extra_size, uint8_t *data, size_t size, uint8_t tag[STORE_TAG_SIZE]);
    /* False if anything was changed. The data must not be used then. */
    bool (*open)(void *ctx, const uint8_t nonce[STORE_NONCE_SIZE], const uint8_t *extra,
                 size_t extra_size, uint8_t *data, size_t size,
                 const uint8_t tag[STORE_TAG_SIZE]);
} sirfa_cipher_t;

typedef struct {
    void *ctx;
    uint32_t slots;
    /* Each returns false if the memory fails. read() starts at the beginning of
     * the slot and write() replaces the whole slot. */
    bool (*read)(void *ctx, uint32_t slot, uint8_t *data, size_t size);
    bool (*write)(void *ctx, uint32_t slot, const uint8_t *data, size_t size);
    bool (*erase)(void *ctx, uint32_t slot);
    sirfa_cipher_t cipher;
    uint32_t changes; /* grows when a slot is saved or deleted */
    uint8_t buffer[STORE_MAX_BYTES]; /* used by the functions below */
} sirfa_store_t;

/* True if the slot has a profile, even if it is damaged. */
bool store_used(sirfa_store_t *store, uint32_t slot);

/* SIRFA_ERR_DATA if the slot is free, damaged or was changed. */
sirfa_status_t store_load(sirfa_store_t *store, uint32_t slot, profile_t *profile);

/* Saves in the first free slot and reads it back. Returns the slot, or -1 if
 * the memory is full or fails. */
int store_save(sirfa_store_t *store, const profile_t *profile);

/* SIRFA_ERR_DATA if the slot is free or the memory fails. */
sirfa_status_t store_delete(sirfa_store_t *store, uint32_t slot);

#endif
