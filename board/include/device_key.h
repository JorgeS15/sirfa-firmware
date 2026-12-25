/* Key that encrypts the profiles, and random numbers. */
#ifndef DEVICE_KEY_H
#define DEVICE_KEY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define DEVICE_KEY_SIZE 32U

/* Reads the key. The first start of a reader makes it, with the random number
 * generator. False if there is no usable key: then profiles cannot be kept. */
bool device_key_init(void);
const uint8_t *device_key(void);

bool device_random(uint8_t *data, size_t size);

#endif
