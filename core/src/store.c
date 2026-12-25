#include "sirfa/store.h"

#include <string.h>

/* The packed profile with the nonce in the middle and the tag at the end:
 * public part (8) | nonce (12) | encrypted part | tag (16) */
#define BODY_OFFSET (PROFILE_PUBLIC_SIZE + STORE_NONCE_SIZE)
#define EXTRA_SIZE (PROFILE_PUBLIC_SIZE + 4U)

_Static_assert(STORE_MAX_BYTES <= STORE_SECTOR_SIZE, "a profile must fit in one sector");

/* The public part and the slot: a profile copied to another slot is refused. */
static void make_extra(uint8_t extra[EXTRA_SIZE], const uint8_t *public_part, uint32_t slot)
{
    memcpy(extra, public_part, PROFILE_PUBLIC_SIZE);
    for (unsigned i = 0; i < 4U; i++) {
        extra[PROFILE_PUBLIC_SIZE + i] = (uint8_t)(slot >> (8U * i));
    }
}

bool store_used(sirfa_store_t *store, uint32_t slot)
{
    uint8_t start[PROFILE_PUBLIC_SIZE];
    /* A slot that cannot be read is not free. */
    return slot < store->slots && (!store->read(store->ctx, slot, start, sizeof start) ||
                                   profile_has_magic(start));
}

/* Leaves the packed profile at buffer + STORE_NONCE_SIZE and returns its size,
 * or 0 if it is not intact. */
static size_t open_slot(sirfa_store_t *store, uint32_t slot)
{
    uint8_t *b = store->buffer;
    uint8_t extra[EXTRA_SIZE];
    if (slot >= store->slots || !store->read(store->ctx, slot, b, STORE_MAX_BYTES)) {
        return 0;
    }
    const size_t packed = profile_packed_size(b);
    if (packed == 0U) {
        return 0;
    }
    const size_t body = packed - PROFILE_PUBLIC_SIZE;
    make_extra(extra, b, slot);
    if (!store->cipher.open(store->cipher.ctx, b + PROFILE_PUBLIC_SIZE, extra, sizeof extra,
                            b + BODY_OFFSET, body, b + BODY_OFFSET + body)) {
        return 0;
    }
    memcpy(b + STORE_NONCE_SIZE, extra, PROFILE_PUBLIC_SIZE);
    return packed;
}

sirfa_status_t store_load(sirfa_store_t *store, uint32_t slot, profile_t *profile)
{
    const size_t packed = open_slot(store, slot);
    if (packed == 0U) {
        return SIRFA_ERR_DATA;
    }
    return profile_unpack(profile, store->buffer + STORE_NONCE_SIZE, packed);
}

static bool save_in(sirfa_store_t *store, uint32_t slot, const profile_t *profile)
{
    uint8_t *b = store->buffer;
    uint8_t extra[EXTRA_SIZE];
    const size_t packed = profile_pack(profile, b + STORE_NONCE_SIZE, PROFILE_MAX_BYTES);
    if (packed == 0U) {
        return false;
    }
    const size_t body = packed - PROFILE_PUBLIC_SIZE;
    memmove(b, b + STORE_NONCE_SIZE, PROFILE_PUBLIC_SIZE);
    make_extra(extra, b, slot);
    /* A nonce must never repeat with the same key, so each save has a new one. */
    return store->cipher.random(store->cipher.ctx, b + PROFILE_PUBLIC_SIZE, STORE_NONCE_SIZE) &&
           store->cipher.seal(store->cipher.ctx, b + PROFILE_PUBLIC_SIZE, extra, sizeof extra,
                              b + BODY_OFFSET, body, b + BODY_OFFSET + body) &&
           store->write(store->ctx, slot, b, packed + STORE_NONCE_SIZE + STORE_TAG_SIZE) &&
           open_slot(store, slot) == packed;
}

int store_save(sirfa_store_t *store, const profile_t *profile)
{
    for (uint32_t slot = 0; slot < store->slots; slot++) {
        if (!store_used(store, slot)) {
            store->changes++;
            return save_in(store, slot, profile) ? (int)slot : -1;
        }
    }
    return -1;
}

sirfa_status_t store_delete(sirfa_store_t *store, uint32_t slot)
{
    if (!store_used(store, slot)) {
        return SIRFA_ERR_DATA;
    }
    store->changes++;
    return store->erase(store->ctx, slot) ? SIRFA_OK : SIRFA_ERR_DATA;
}
