/* AES-256-GCM for the simulated reader. It is slow and has no protection against
 * timing attacks: the board must use the CRYP block. */
#ifndef AES_GCM_H
#define AES_GCM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void aes_gcm_seal(const uint8_t key[32], const uint8_t nonce[12], const uint8_t *extra,
                  size_t extra_size, uint8_t *data, size_t size, uint8_t tag[16]);
bool aes_gcm_open(const uint8_t key[32], const uint8_t nonce[12], const uint8_t *extra,
                  size_t extra_size, uint8_t *data, size_t size, const uint8_t tag[16]);

#endif
