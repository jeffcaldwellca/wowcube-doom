// SPDX-License-Identifier: GPL-2.0-or-later
// Runs register writes through emulated OPL3 chips (tools/mkmusic.py): oplrender <samples> < writes > float32 mono at 49,716 Hz
// A write is 8 bytes, little endian: u32 sample, u8 chip, u8 value, u16 register; sorted by sample.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "opl3.h"
#define CHIPS 4
static opl3_chip chip[CHIPS];
int main(int c, char **v)
{
    uint32_t n = strtoul(v[1], 0, 10);
    struct { uint32_t at; uint8_t chip, val; uint16_t reg; } w;
    for (int i = 0; i < CHIPS; i++) { OPL3_Reset(&chip[i], 49716); OPL3_WriteReg(&chip[i], 0x105, 1); OPL3_WriteReg(&chip[i], 0x01, 0x20); }
    int more = fread(&w, 8, 1, stdin) == 1;
    for (uint32_t s = 0; s < n; s++) {
        for (; more && w.at <= s; more = fread(&w, 8, 1, stdin) == 1)
            OPL3_WriteReg(&chip[w.chip % CHIPS], w.reg, w.val);
        float sum = 0;
        for (int i = 0; i < CHIPS; i++) { int16_t b[2]; OPL3_Generate(&chip[i], b); sum += b[0]; }
        sum /= 32768.f;
        fwrite(&sum, 4, 1, stdout);
    }
    return 0;
}
