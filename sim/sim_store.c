#include "sim_store.h"

#include <string.h>

static bool store_read(void *ctx, uint32_t slot, uint8_t *data, size_t size)
{
    sim_store_t *s = ctx;
    memcpy(data, s->data[slot], size);
    return true;
}

static bool store_erase(void *ctx, uint32_t slot)
{
    sim_store_t *s = ctx;
    if (s->failing) {
        return false;
    }
    memset(s->data[slot], 0xFF, sizeof s->data[slot]);
    return true;
}

static bool store_write(void *ctx, uint32_t slot, const uint8_t *data, size_t size)
{
    sim_store_t *s = ctx;
    if (!store_erase(ctx, slot)) {
        return false;
    }
    memcpy(s->data[slot], data, size);
    return true;
}

void sim_store_init(sim_store_t *s, sirfa_store_t *store)
{
    memset(s->data, 0xFF, sizeof s->data);
    s->failing = false;
    store->ctx = s;
    store->read = store_read;
    store->write = store_write;
    store->erase = store_erase;
}
