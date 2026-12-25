/* AES-256-GCM in software, checked against OpenSSL. The table lookups take a time
 * that depends on the data, so somebody who can measure the reader very closely
 * could learn about the key. The CRYP block of the MCU does not have this problem
 * and is faster: it can replace this file once there is a board to try it on. */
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
