/* Encrypted memory of the profiles. */
#include <string.h>

#include "sirfa/aes_gcm.h"
#include "check.h"
#include "sim_store.h"

static sim_store_t memory;
static sirfa_store_t store;
static profile_t p, q;

/* Expected values computed with OpenSSL. */
static void test_cipher(void)
{
    static const uint8_t expected[] = {
        0x48, 0x1C, 0xD0, 0x73, 0x65, 0xCA, 0x7C, 0xAF, 0x06, 0x5D, 0x19, 0xA5,
        0x8E, 0x3E, 0x08, 0x94, 0x32, 0xB5, 0x78, 0x8F, 0x07, 0xFF, 0x69, 0xD3,
        0x0F, 0x7E, 0x1A, 0xF5, 0x3F, 0x68, 0x77, 0x91, 0x74, 0x0E, 0xAE, 0x35,
        0xB0, 0xE8, 0x06, 0xE6, 0xA2, 0x8F, 0xD5, 0xD8, 0x0B, 0xD0, 0x56, 0x94,
        0x0E, 0xB0, 0x73, 0xE9, 0x03,
    };
    static const uint8_t empty_tag[] = {
        0x53, 0x0F, 0x8A, 0xFB, 0xC7, 0x45, 0x36, 0xB9, 0xA9, 0x63, 0xB4, 0xF1,
        0xC4, 0xCB, 0x73, 0x8B,
    };
    uint8_t key[32], nonce[12], data[37], tag[16];
    for (unsigned i = 0; i < sizeof key; i++) {
        key[i] = (uint8_t)i;
    }
    for (unsigned i = 0; i < sizeof nonce; i++) {
        nonce[i] = (uint8_t)(100U + i);
    }
    for (unsigned i = 0; i < sizeof data; i++) {
        data[i] = (uint8_t)(7U * i);
    }
    const uint8_t *extra = (const uint8_t *)"header+slot!";
    aes_gcm_seal(key, nonce, extra, 12, data, sizeof data, tag);
    CHECK(memcmp(data, expected, sizeof data) == 0);
    CHECK(memcmp(tag, expected + sizeof data, sizeof tag) == 0);
    CHECK(aes_gcm_open(key, nonce, extra, 12, data, sizeof data, tag));
    CHECK_EQ(data[36], (7 * 36) & 0xFF);

    memset(key, 0, sizeof key);
    memset(nonce, 0, sizeof nonce);
    aes_gcm_seal(key, nonce, extra, 0, data, 0, tag);
    CHECK(memcmp(tag, empty_tag, sizeof tag) == 0);
}

static void start(uint16_t count)
{
    sim_store_free(&memory);
    sim_store_init(&memory, &store);
    memset(&p, 0, sizeof p);
    strcpy(p.name, "Sample 01");
    p.range = (sirfa_range_t){4000000000ULL, 4000000000ULL + (count - 1U) * 2000000ULL, 2000000ULL};
    p.samples = 16;
    p.sweeps = 3;
    p.count = count;
    for (int i = 0; i < count; i++) {
        p.response_cdb[i] = (int16_t)(-4000 + i);
    }
}

static bool contains(const uint8_t *data, size_t size, const void *text, size_t length)
{
    for (size_t i = 0; i + length <= size; i++) {
        if (memcmp(data + i, text, length) == 0) {
            return true;
        }
    }
    return false;
}

static void test_largest_profile(void)
{
    start(SIRFA_MAX_POINTS);
    CHECK_EQ(STORE_MAX_BYTES, 4094);
    CHECK_EQ(store_save(&store, &p), 0);
    CHECK_EQ(store_load(&store, 0, &q), SIRFA_OK);
    CHECK(memcmp(&p, &q, sizeof p) == 0);
    /* Neither the name nor the response can be read in the flash. */
    CHECK(!contains(memory.sector[0], STORE_SECTOR_SIZE, "Sample", 6));
    CHECK(!contains(memory.sector[0], STORE_SECTOR_SIZE, p.response_cdb, 8));
    /* The same profile looks different each time. */
    CHECK_EQ(store_save(&store, &p), 1);
    CHECK(memcmp(memory.sector[0] + 8, memory.sector[1] + 8, 12) != 0);
    CHECK(memcmp(memory.sector[0] + 20, memory.sector[1] + 20, 64) != 0);
}

static void test_changes(void)
{
    start(20);
    CHECK_EQ(store_save(&store, &p), 0);
    const size_t size = PROFILE_HEADER_SIZE + 2U * 20U + STORE_NONCE_SIZE + STORE_TAG_SIZE;
    for (size_t i = 0; i < size; i++) {
        memory.sector[0][i] ^= 0x10U;
        CHECK_EQ(store_load(&store, 0, &q), SIRFA_ERR_DATA);
        memory.sector[0][i] ^= 0x10U;
    }
    CHECK_EQ(store_load(&store, 0, &q), SIRFA_OK);

    /* Copied to another slot. */
    CHECK(store.write(store.ctx, 5, memory.sector[0], STORE_SECTOR_SIZE));
    CHECK(store_used(&store, 5));
    CHECK_EQ(store_load(&store, 5, &q), SIRFA_ERR_DATA);
    CHECK_EQ(store_delete(&store, 5), SIRFA_OK);

    /* Another key: the flash was moved to another reader. */
    memory.key[0] ^= 1U;
    CHECK_EQ(store_load(&store, 0, &q), SIRFA_ERR_DATA);
}

static void test_slots(void)
{
    start(2);
    store.slots = 10;
    for (int slot = 0; slot < 10; slot++) {
        CHECK_EQ(store_save(&store, &p), slot);
    }
    CHECK_EQ(store_save(&store, &p), -1);
    CHECK_EQ(store_delete(&store, 7), SIRFA_OK);
    CHECK_EQ(store_delete(&store, 7), SIRFA_ERR_DATA);
    CHECK_EQ(store_delete(&store, 10), SIRFA_ERR_DATA);
    CHECK_EQ(store_load(&store, 10, &q), SIRFA_ERR_DATA);
    CHECK_EQ(store_save(&store, &p), 7);
    memory.failing = true;
    CHECK_EQ(store_delete(&store, 7), SIRFA_ERR_DATA);
}

int main(void)
{
    test_cipher();
    test_largest_profile();
    test_changes();
    test_slots();
    sim_store_free(&memory);
    return CHECK_RESULT();
}
