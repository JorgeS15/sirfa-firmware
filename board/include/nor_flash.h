/* Flash MX25LM51245G: 64 MB in sectors of 4 kB. */
#ifndef NOR_FLASH_H
#define NOR_FLASH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define NOR_FLASH_SECTOR_SIZE 4096U
#define NOR_FLASH_SECTORS 16384U

/* False if the chip does not answer with its identification. */
bool nor_flash_init(void);

bool nor_flash_read(uint32_t address, uint8_t *data, size_t size);
/* Takes up to 0.4 s, and usually 25 ms (datasheet, tSE). */
bool nor_flash_erase_sector(uint32_t address);
/* The bytes must be erased. */
bool nor_flash_program(uint32_t address, const uint8_t *data, size_t size);

#endif
