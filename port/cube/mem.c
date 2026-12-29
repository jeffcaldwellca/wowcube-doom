// SPDX-License-Identifier: GPL-2.0-or-later
// memcpy and memset by words. The kit's own (weak, api/apps/src) go byte by byte, and copying 16-byte cache lines was a tenth
// of all processor time. The M4 loads and stores single words at any address; aligned(1) keeps the compiler from LDRD/LDM.
// buildcube.py links this file by name (cube_mem), as nothing else asks for it.
#include <stddef.h>
#include <stdint.h>
typedef uint32_t __attribute__((may_alias, aligned(1))) word_t;
const char cube_mem = 1;

void *memcpy(void *restrict d, const void *restrict s, size_t n)
{
    uint8_t *p = d;
    const uint8_t *q = s;
    for (; n >= 16; n -= 16, p += 16, q += 16) {
        uint32_t a = ((const word_t *)q)[0], b = ((const word_t *)q)[1], c = ((const word_t *)q)[2], e = ((const word_t *)q)[3];
        ((word_t *)p)[0] = a; ((word_t *)p)[1] = b; ((word_t *)p)[2] = c; ((word_t *)p)[3] = e;
    }
    for (; n >= 4; n -= 4, p += 4, q += 4)
        *(word_t *)p = *(const word_t *)q;
    while (n--)
        *p++ = *q++;
    return d;
}

void *memset(void *d, int c, size_t n)
{
    uint8_t *p = d;
    uint32_t v = (uint8_t)c * 0x01010101u;
    for (; n >= 16; n -= 16, p += 16) {
        ((word_t *)p)[0] = v; ((word_t *)p)[1] = v; ((word_t *)p)[2] = v; ((word_t *)p)[3] = v;
    }
    for (; n >= 4; n -= 4, p += 4)
        *(word_t *)p = v;
    while (n--)
        *p++ = (uint8_t)c;
    return d;
}
