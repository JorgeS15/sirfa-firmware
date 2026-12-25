#include "sirfa/store.h"

static bool read_slot(sirfa_store_t *store, uint32_t slot)
{
    return slot < STORE_SLOTS &&
           store->read(store->ctx, slot, store->buffer, sizeof store->buffer);
}

sirfa_status_t store_load(sirfa_store_t *store, uint32_t slot, profile_t *profile)
{
    if (!read_slot(store, slot)) {
        return SIRFA_ERR_DATA;
    }
    return profile_load(profile, store->buffer, sizeof store->buffer);
}

int store_save(sirfa_store_t *store, const profile_t *profile)
{
    for (uint32_t slot = 0; slot < STORE_SLOTS; slot++) {
        if (!read_slot(store, slot) || profile_stored(store->buffer, sizeof store->buffer)) {
            continue;
        }
        const size_t size = profile_save(profile, store->buffer, sizeof store->buffer);
        const bool saved = size != 0U && store->write(store->ctx, slot, store->buffer, size) &&
                           read_slot(store, slot) &&
                           profile_stored(store->buffer, sizeof store->buffer);
        return saved ? (int)slot : -1;
    }
    return -1;
}

sirfa_status_t store_delete(sirfa_store_t *store, uint32_t slot)
{
    if (!read_slot(store, slot) || !profile_stored(store->buffer, sizeof store->buffer) ||
        !store->erase(store->ctx, slot)) {
        return SIRFA_ERR_DATA;
    }
    return SIRFA_OK;
}
