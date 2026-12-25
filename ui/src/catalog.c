#include "catalog.h"

#include "lvgl.h"

#define MAX_SLOTS 16384U
#define SLOTS_PER_CALL 2048U

static uint8_t used[MAX_SLOTS / 8U];
static uint32_t total;   /* slots of the memory */
static uint32_t scanned; /* slots seen so far */
static uint32_t count;
static uint32_t changes;
static bool started;

static bool is_used(uint32_t slot)
{
    return (used[slot / 8U] >> (slot % 8U)) & 1U;
}

bool catalog_poll(sirfa_store_t *store)
{
    if (!started || changes != store->changes) {
        started = true;
        changes = store->changes;
        total = LV_MIN(store->slots, MAX_SLOTS);
        scanned = 0;
        count = 0;
        lv_memzero(used, sizeof used);
    }
    const uint32_t end = LV_MIN(scanned + SLOTS_PER_CALL, total);
    for (; scanned < end; scanned++) {
        if (store_used(store, scanned)) {
            used[scanned / 8U] |= (uint8_t)(1U << (scanned % 8U));
            count++;
        }
    }
    return scanned == total;
}

uint32_t catalog_count(void)
{
    return count;
}

int catalog_slot(uint32_t n)
{
    for (uint32_t slot = 0; slot < scanned; slot++) {
        if (is_used(slot) && n-- == 0U) {
            return (int)slot;
        }
    }
    return -1;
}

int catalog_next_free(void)
{
    for (uint32_t slot = 0; slot < scanned; slot++) {
        if (!is_used(slot)) {
            return (int)slot;
        }
    }
    return -1;
}
