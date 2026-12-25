#include <stdint.h>

#include "math.h"
#include "stdlib.h"
#include "string.h"

void *memcpy(void *to, const void *from, size_t size)
{
    char *t = to;
    const char *f = from;
    while (size-- > 0U) {
        *t++ = *f++;
    }
    return to;
}

void *memmove(void *to, const void *from, size_t size)
{
    char *t = to;
    const char *f = from;
    if (t < f) {
        return memcpy(to, from, size);
    }
    while (size-- > 0U) {
        t[size] = f[size];
    }
    return to;
}

void *memset(void *to, int value, size_t size)
{
    char *t = to;
    while (size-- > 0U) {
        *t++ = (char)value;
    }
    return to;
}

int memcmp(const void *a, const void *b, size_t size)
{
    const unsigned char *x = a, *y = b;
    for (; size > 0U; size--, x++, y++) {
        if (*x != *y) {
            return *x - *y;
        }
    }
    return 0;
}

size_t strlen(const char *text)
{
    size_t n = 0;
    while (text[n] != '\0') {
        n++;
    }
    return n;
}

char *strncpy(char *to, const char *from, size_t size)
{
    size_t i = 0;
    for (; i < size && from[i] != '\0'; i++) {
        to[i] = from[i];
    }
    for (; i < size; i++) {
        to[i] = '\0';
    }
    return to;
}

double round(double x)
{
    return x < 0.0 ? -__builtin_floor(0.5 - x) : __builtin_floor(x + 0.5);
}

float roundf(float x)
{
    return (float)round((double)x);
}

/* Only the 4 kB sectors of the profile memory are allocated. */
#define BLOCK 4096U
static union block {
    union block *next;
    uint8_t data[BLOCK];
} blocks[64], *first_free;
static size_t used;

void *malloc(size_t size)
{
    union block *b = first_free;
    if (size > BLOCK) {
        return NULL;
    }
    if (b != NULL) {
        first_free = b->next;
        return b;
    }
    return used < 64U ? &blocks[used++] : NULL;
}

void free(void *block)
{
    union block *b = block;
    if (b != NULL) {
        b->next = first_free;
        first_free = b;
    }
}
