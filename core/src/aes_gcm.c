#include "sirfa/aes_gcm.h"

#include <string.h>

#define ROUNDS 14U

static uint8_t sbox[256];

static uint8_t times2(uint8_t x)
{
    return (uint8_t)((x << 1) ^ ((x & 0x80U) ? 0x1BU : 0U));
}

static uint8_t rotl8(uint8_t x, unsigned n)
{
    return (uint8_t)((x << n) | (x >> (8U - n)));
}

/* Walks the field with a generator (p) and its inverse (q). */
static void make_sbox(void)
{
    if (sbox[0] != 0U) {
        return; /* already made */
    }
    uint8_t p = 1, q = 1;
    do {
        p = (uint8_t)(p ^ times2(p)); /* p x 3 */
        q ^= (uint8_t)(q << 1);       /* q / 3 */
        q ^= (uint8_t)(q << 2);
        q ^= (uint8_t)(q << 4);
        q ^= (q & 0x80U) ? 0x09U : 0U;
        sbox[p] = (uint8_t)(q ^ rotl8(q, 1) ^ rotl8(q, 2) ^ rotl8(q, 3) ^ rotl8(q, 4) ^ 0x63U);
    } while (p != 1U);
    sbox[0] = 0x63;
}

typedef struct {
    uint8_t round_key[16U * (ROUNDS + 1U)];
} aes_t;

static void aes_init(aes_t *aes, const uint8_t key[32])
{
    uint8_t *w = aes->round_key;
    uint8_t rcon = 1;
    make_sbox();
    memcpy(w, key, 32);
    for (size_t i = 32; i < sizeof aes->round_key; i += 4) {
        uint8_t t[4];
        memcpy(t, w + i - 4, 4);
        if (i % 32U == 0U) {
            const uint8_t first = t[0];
            t[0] = sbox[t[1]] ^ rcon;
            t[1] = sbox[t[2]];
            t[2] = sbox[t[3]];
            t[3] = sbox[first];
            rcon = times2(rcon);
        } else if (i % 32U == 16U) {
            for (int k = 0; k < 4; k++) {
                t[k] = sbox[t[k]];
            }
        }
        for (size_t k = 0; k < 4; k++) {
            w[i + k] = w[i + k - 32U] ^ t[k];
        }
    }
}

static void aes_block(const aes_t *aes, const uint8_t in[16], uint8_t out[16])
{
    uint8_t s[16];
    for (int i = 0; i < 16; i++) {
        s[i] = in[i] ^ aes->round_key[i];
    }
    for (unsigned round = 1; round <= ROUNDS; round++) {
        uint8_t t[16];
        for (int i = 0; i < 16; i++) {
            t[i] = sbox[s[(i + 4 * (i % 4)) % 16]]; /* SubBytes and ShiftRows */
        }
        if (round < ROUNDS) {
            for (int c = 0; c < 16; c += 4) {
                const uint8_t all = t[c] ^ t[c + 1] ^ t[c + 2] ^ t[c + 3];
                const uint8_t first = t[c];
                for (int k = 0; k < 4; k++) {
                    const uint8_t next = (k < 3) ? t[c + k + 1] : first;
                    s[c + k] = t[c + k] ^ all ^ times2(t[c + k] ^ next);
                }
            }
        } else {
            memcpy(s, t, 16);
        }
        for (unsigned i = 0; i < 16U; i++) {
            s[i] ^= aes->round_key[16U * round + i];
        }
    }
    memcpy(out, s, 16);
}

static uint32_t load_word(const uint8_t *bytes)
{
    return ((uint32_t)bytes[0] << 24) | ((uint32_t)bytes[1] << 16) | ((uint32_t)bytes[2] << 8) |
           bytes[3];
}

/* y = (y xor block) x h, in the field of GCM. Bit 0 is the highest one of the
 * first byte, so the words are big-endian. */
static void ghash_block(uint8_t y[16], const uint8_t h[16], const uint8_t *block, size_t size)
{
    uint32_t z[4] = {0}, v[4];
    for (size_t i = 0; i < size; i++) {
        y[i] ^= block[i];
    }
    for (int i = 0; i < 4; i++) {
        v[i] = load_word(h + 4 * i);
    }
    for (int word = 0; word < 4; word++) {
        uint32_t bits = load_word(y + 4 * word);
        for (int bit = 0; bit < 32; bit++) {
            const uint32_t use = 0U - (bits >> 31);
            const uint32_t carry = 0U - (v[3] & 1U);
            for (int i = 0; i < 4; i++) {
                z[i] ^= v[i] & use;
            }
            v[3] = (v[3] >> 1) | (v[2] << 31);
            v[2] = (v[2] >> 1) | (v[1] << 31);
            v[1] = (v[1] >> 1) | (v[0] << 31);
            v[0] = (v[0] >> 1) ^ (carry & 0xE1000000U);
            bits <<= 1;
        }
    }
    for (int i = 0; i < 16; i++) {
        y[i] = (uint8_t)(z[i / 4] >> (24 - 8 * (i % 4)));
    }
}

static void ghash(uint8_t y[16], const uint8_t h[16], const uint8_t *data, size_t size)
{
    for (size_t i = 0; i < size; i += 16U) {
        ghash_block(y, h, data + i, (size - i < 16U) ? size - i : 16U);
    }
}

static void counter_block(uint8_t block[16], const uint8_t nonce[12], uint32_t counter)
{
    memcpy(block, nonce, 12);
    for (unsigned i = 0; i < 4U; i++) {
        block[12U + i] = (uint8_t)(counter >> (24U - 8U * i));
    }
}

static void make_tag(const aes_t *aes, const uint8_t nonce[12], const uint8_t *extra,
                     size_t extra_size, const uint8_t *data, size_t size, uint8_t tag[16])
{
    uint8_t h[16] = {0}, lengths[16], block[16], mask[16];
    aes_block(aes, h, h);
    memset(tag, 0, 16);
    ghash(tag, h, extra, extra_size);
    ghash(tag, h, data, size);
    for (unsigned i = 0; i < 8U; i++) {
        lengths[i] = (uint8_t)(((uint64_t)extra_size * 8U) >> (56U - 8U * i));
        lengths[8U + i] = (uint8_t)(((uint64_t)size * 8U) >> (56U - 8U * i));
    }
    ghash(tag, h, lengths, 16);
    counter_block(block, nonce, 1);
    aes_block(aes, block, mask);
    for (int i = 0; i < 16; i++) {
        tag[i] ^= mask[i];
    }
}

static void crypt(const aes_t *aes, const uint8_t nonce[12], uint8_t *data, size_t size)
{
    uint8_t block[16], stream[16];
    for (size_t i = 0; i < size; i++) {
        if (i % 16U == 0U) {
            counter_block(block, nonce, (uint32_t)(i / 16U) + 2U);
            aes_block(aes, block, stream);
        }
        data[i] ^= stream[i % 16U];
    }
}

void aes_gcm_seal(const uint8_t key[32], const uint8_t nonce[12], const uint8_t *extra,
                  size_t extra_size, uint8_t *data, size_t size, uint8_t tag[16])
{
    aes_t aes;
    aes_init(&aes, key);
    crypt(&aes, nonce, data, size);
    make_tag(&aes, nonce, extra, extra_size, data, size, tag);
}

bool aes_gcm_open(const uint8_t key[32], const uint8_t nonce[12], const uint8_t *extra,
                  size_t extra_size, uint8_t *data, size_t size, const uint8_t tag[16])
{
    aes_t aes;
    uint8_t expected[16];
    uint8_t difference = 0;
    aes_init(&aes, key);
    make_tag(&aes, nonce, extra, extra_size, data, size, expected);
    for (int i = 0; i < 16; i++) {
        difference |= (uint8_t)(expected[i] ^ tag[i]);
    }
    if (difference != 0U) {
        return false;
    }
    crypt(&aes, nonce, data, size);
    return true;
}
