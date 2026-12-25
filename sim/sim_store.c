#include "sim_store.h"

#include <stdlib.h>
#include <string.h>

#include "sirfa/aes_gcm.h"

static bool store_read(void *ctx, uint32_t slot, uint8_t *data, size_t size)
{
    const sim_store_t *s = ctx;
    if (s->sector[slot] == NULL) {
        memset(data, 0xFF, size);
    } else {
        memcpy(data, s->sector[slot], size);
    }
    return true;
}

static bool store_erase(void *ctx, uint32_t slot)
{
    sim_store_t *s = ctx;
    if (s->failing) {
        return false;
    }
    free(s->sector[slot]);
    s->sector[slot] = NULL;
    return true;
}

static bool store_write(void *ctx, uint32_t slot, const uint8_t *data, size_t size)
{
    sim_store_t *s = ctx;
    if (!store_erase(ctx, slot)) {
        return false;
    }
    s->sector[slot] = malloc(STORE_SECTOR_SIZE);
    if (s->sector[slot] == NULL) {
        return false;
    }
    memset(s->sector[slot], 0xFF, STORE_SECTOR_SIZE);
    memcpy(s->sector[slot], data, size);
    return true;
}

/* A fixed sequence, good enough only because the simulated key is public. */
static bool cipher_random(void *ctx, uint8_t *data, size_t size)
{
    sim_store_t *s = ctx;
    for (size_t i = 0; i < size; i++) {
        s->random_state = s->random_state * 6364136223846793005ULL + 1442695040888963407ULL;
        data[i] = (uint8_t)(s->random_state >> 56);
    }
    return true;
}

static bool cipher_seal(void *ctx, const uint8_t nonce[STORE_NONCE_SIZE], const uint8_t *extra,
                        size_t extra_size, uint8_t *data, size_t size,
                        uint8_t tag[STORE_TAG_SIZE])
{
    const sim_store_t *s = ctx;
    aes_gcm_seal(s->key, nonce, extra, extra_size, data, size, tag);
    return true;
}

static bool cipher_open(void *ctx, const uint8_t nonce[STORE_NONCE_SIZE], const uint8_t *extra,
                        size_t extra_size, uint8_t *data, size_t size,
                        const uint8_t tag[STORE_TAG_SIZE])
{
    const sim_store_t *s = ctx;
    return aes_gcm_open(s->key, nonce, extra, extra_size, data, size, tag);
}

void sim_store_init(sim_store_t *s, sirfa_store_t *store)
{
    memset(s, 0, sizeof *s);
    memcpy(s->key, "simulated reader, not a secret!", 32);
    s->random_state = 1;
    store->ctx = s;
    store->slots = SIM_STORE_SLOTS;
    store->changes = 0;
    store->read = store_read;
    store->write = store_write;
    store->erase = store_erase;
    store->cipher = (sirfa_cipher_t){
        .ctx = s,
        .random = cipher_random,
        .seal = cipher_seal,
        .open = cipher_open,
    };
}

void sim_store_free(sim_store_t *s)
{
    for (uint32_t slot = 0; slot < SIM_STORE_SLOTS; slot++) {
        free(s->sector[slot]);
        s->sector[slot] = NULL;
    }
}
