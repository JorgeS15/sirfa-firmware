/* AES-256-GCM in software, checked against OpenSSL. The table lookups take a time
 * that depends on the data, so somebody who can measure the reader very closely
 * could learn about the key. The STM32H7A3 has no block for AES. The STM32H7B3, with
 * the same pins, has one (CRYP) that is faster and does not have this problem. */
#ifndef SIRFA_AES_GCM_H
#define SIRFA_AES_GCM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void aes_gcm_seal(const uint8_t key[32], const uint8_t nonce[12], const uint8_t *extra,
                  size_t extra_size, uint8_t *data, size_t size, uint8_t tag[16]);
bool aes_gcm_open(const uint8_t key[32], const uint8_t nonce[12], const uint8_t *extra,
                  size_t extra_size, uint8_t *data, size_t size, const uint8_t tag[16]);

#endif
