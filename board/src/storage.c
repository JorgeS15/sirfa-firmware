#include "storage.h"

#include "device_key.h"
#include "memory_map.h"
#include "nor_flash.h"
#include "sirfa/aes_gcm.h"

_Static_assert(NOR_FLASH_SECTOR_SIZE == STORE_SECTOR_SIZE, "one slot in each sector");
_Static_assert(PROFILE_FIRST_SECTOR + PROFILE_SECTORS <= SETTINGS_FIRST_SECTOR &&
                   SETTINGS_FIRST_SECTOR + SETTINGS_SECTORS <= NOR_FLASH_SECTORS,
               "the areas must not overlap");

/* ---- Profiles ---- */

static uint32_t slot_address(uint32_t slot)
{
    return (PROFILE_FIRST_SECTOR + slot) * NOR_FLASH_SECTOR_SIZE;
}

static bool slot_read(void *ctx, uint32_t slot, uint8_t *data, size_t size)
{
    (void)ctx;
    return nor_flash_read(slot_address(slot), data, size);
}

static bool slot_erase(void *ctx, uint32_t slot)
{
    (void)ctx;
    return nor_flash_erase_sector(slot_address(slot));
}

static bool slot_write(void *ctx, uint32_t slot, const uint8_t *data, size_t size)
{
    return slot_erase(ctx, slot) && nor_flash_program(slot_address(slot), data, size);
}

static bool cipher_random(void *ctx, uint8_t *data, size_t size)
{
    (void)ctx;
    return device_random(data, size);
}

static bool cipher_seal(void *ctx, const uint8_t nonce[STORE_NONCE_SIZE], const uint8_t *extra,
                        size_t extra_size, uint8_t *data, size_t size,
                        uint8_t tag[STORE_TAG_SIZE])
{
    (void)ctx;
    aes_gcm_seal(device_key(), nonce, extra, extra_size, data, size, tag);
    return true;
}

static bool cipher_open(void *ctx, const uint8_t nonce[STORE_NONCE_SIZE], const uint8_t *extra,
                        size_t extra_size, uint8_t *data, size_t size,
                        const uint8_t tag[STORE_TAG_SIZE])
{
    (void)ctx;
    return aes_gcm_open(device_key(), nonce, extra, extra_size, data, size, tag);
}

void storage_init(sirfa_store_t *store)
{
    const bool flash_ok = nor_flash_init();
    const bool key_ok = device_key_init();
    store->ctx = NULL;
    store->slots = (flash_ok && key_ok) ? PROFILE_SECTORS : 0U;
    store->changes = 0;
    store->read = slot_read;
    store->write = slot_write;
    store->erase = slot_erase;
    store->cipher = (sirfa_cipher_t){
        .random = cipher_random, .seal = cipher_seal, .open = cipher_open};
}

/* ---- Settings ----
 * Two copies take turns, so a power failure while saving leaves the previous one. */

static uint32_t sequence;
static uint32_t newest; /* copy with that sequence, 0 or 1 */

static uint32_t copy_address(uint32_t copy)
{
    return (SETTINGS_FIRST_SECTOR + copy) * NOR_FLASH_SECTOR_SIZE;
}

settings_t storage_load_settings(void)
{
    settings_t settings = settings_default();
    bool found = false;
    sequence = 0;
    newest = 1; /* so that the first save uses copy 0 */
    for (uint32_t copy = 0; copy < SETTINGS_SECTORS; copy++) {
        uint8_t bytes[SETTINGS_PACKED_SIZE];
        settings_t read;
        uint32_t number;
        if (nor_flash_read(copy_address(copy), bytes, sizeof bytes) &&
            settings_unpack(&read, &number, bytes) &&
            (!found || (int32_t)(number - sequence) > 0)) {
            settings = read;
            sequence = number;
            newest = copy;
            found = true;
        }
    }
    return settings;
}

bool storage_save_settings(const settings_t *settings)
{
    uint8_t bytes[SETTINGS_PACKED_SIZE];
    const uint32_t copy = 1U - newest;
    settings_pack(settings, sequence + 1U, bytes);
    if (!nor_flash_erase_sector(copy_address(copy)) ||
        !nor_flash_program(copy_address(copy), bytes, sizeof bytes)) {
        return false;
    }
    sequence++;
    newest = copy;
    return true;
}
