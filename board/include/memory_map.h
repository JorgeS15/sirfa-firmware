/* Use of the two flash memories. docs/storage.md explains the formats. */
#ifndef MEMORY_MAP_H
#define MEMORY_MAP_H

/* External flash, in sectors of 4 kB: profiles first, settings in the last two. */
#define PROFILE_FIRST_SECTOR 0U
#define PROFILE_SECTORS 16000U
#define SETTINGS_FIRST_SECTOR 16382U
#define SETTINGS_SECTORS 2U

/* Internal flash: the last sector of 8 kB, which the linker script leaves out of the
 * program. */
#define KEY_ADDRESS 0x081FE000U
#define KEY_BANK FLASH_BANK_2
#define KEY_SECTOR 127U

#endif
