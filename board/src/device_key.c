/* The key is in the last sector of the internal flash:
 *   magic (4) | zeros (12) | key (32)
 *
 * While the read protection of the MCU (RDP) is at level 0, anyone with a debugger can
 * read it. docs/storage.md has the plan for a real product. */
#include "device_key.h"

#include <string.h>

#include "fatal.h"
#include "memory_map.h"

#define MAGIC 0x4B465253U /* "SRFK" */
#define HEADER_SIZE 16U
#define RECORD_SIZE (HEADER_SIZE + DEVICE_KEY_SIZE)
#define FLASH_WORD 16U /* smallest write */

_Static_assert(RECORD_SIZE % FLASH_WORD == 0U, "whole flash words");

static RNG_HandleTypeDef generator;
static uint8_t key[DEVICE_KEY_SIZE];

bool device_random(uint8_t *data, size_t size)
{
    while (size > 0U) {
        uint32_t word;
        if (HAL_RNG_GenerateRandomNumber(&generator, &word) != HAL_OK) {
            return false;
        }
        const size_t part = (size < sizeof word) ? size : sizeof word;
        memcpy(data, &word, part);
        data += part;
        size -= part;
    }
    return true;
}

static bool sector_is_blank(void)
{
    const uint32_t *word = (const uint32_t *)KEY_ADDRESS;
    for (size_t i = 0; i < FLASH_SECTOR_SIZE / sizeof *word; i++) {
        if (word[i] != UINT32_MAX) {
            return false;
        }
    }
    return true;
}

/* The magic goes last: a record cut by a power failure is never taken as good. */
static bool write_record(const uint32_t record[RECORD_SIZE / 4U])
{
    bool ok = HAL_FLASH_Unlock() == HAL_OK;
    for (size_t at = RECORD_SIZE; ok && at > 0U; at -= FLASH_WORD) {
        const size_t offset = at - FLASH_WORD;
        ok = HAL_FLASH_Program(FLASH_TYPEPROGRAM_FLASHWORD, KEY_ADDRESS + offset,
                               (uint32_t)&record[offset / 4U]) == HAL_OK;
    }
    (void)HAL_FLASH_Lock();
    SCB_InvalidateDCache_by_Addr((void *)KEY_ADDRESS, (int32_t)RECORD_SIZE);
    return ok && memcmp((const void *)KEY_ADDRESS, record, RECORD_SIZE) == 0;
}

/* Only in a blank sector. A damaged record is left alone, because a new key would
 * make every stored profile unreadable for good. */
static bool make_key(void)
{
    uint32_t record[RECORD_SIZE / 4U] = {MAGIC};
    const bool ok = sector_is_blank() &&
                    device_random((uint8_t *)record + HEADER_SIZE, DEVICE_KEY_SIZE) &&
                    write_record(record);
    memset(record, 0, sizeof record);
    return ok;
}

bool device_key_init(void)
{
    __HAL_RCC_RNG_CLK_ENABLE();
    generator = (RNG_HandleTypeDef){.Instance = RNG,
                                    .Init = {.ClockErrorDetection = RNG_CED_ENABLE}};
    if (HAL_RNG_Init(&generator) != HAL_OK) {
        return false;
    }
    if (*(const uint32_t *)KEY_ADDRESS != MAGIC && !make_key()) {
        return false;
    }
    memcpy(key, (const uint8_t *)KEY_ADDRESS + HEADER_SIZE, sizeof key);
    return true;
}

const uint8_t *device_key(void)
{
    return key;
}
