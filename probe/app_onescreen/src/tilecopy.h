// SPDX-License-Identifier: GPL-2.0-or-later
// Copies a side x side tile, centred in the 120x120 back buffer, into dst in texel order, for display orientation o
// (the four cases of pg_src in pager.h). side is a multiple of 4.
#pragma once
#include <stdint.h>
#if defined(__arm__)
__attribute__((optimize("O3"), noinline))
#endif
static void tile_copy(uint16_t* dst, const uint16_t* back, int32_t side, int32_t o) {
    const int32_t at = (120 - side) / 2, m = side - 1, tl = at * 120 + at;
    static const int8_t DC[4] = {1, 0, -1, 0}, DCY[4] = {0, 1, 0, -1}, DR[4] = {0, -1, 0, 1}, DRY[4] = {1, 0, -1, 0};
    const int32_t dc = DC[o] + 120 * DCY[o], dr = DR[o] + 120 * DRY[o];       // buffer step per texel column, per row
    const uint16_t* row = back + tl + (o == 1 ? m : o == 2 ? m * 120 + m : o == 3 ? m * 120 : 0);
    for (int32_t r = 0; r < side; r++, row += dr) {
        const uint16_t* s = row;
        if (dc == 1) {                                                        // straight rows: two pixels at a time
            typedef uint32_t __attribute__((may_alias, aligned(2))) u32a;
            const u32a* a = (const u32a*)(const void*)s; u32a* d = (u32a*)(void*)dst;
            for (int32_t n = side >> 2; n; n--, a += 2, d += 2) { uint32_t x = a[0], y = a[1]; d[0] = x; d[1] = y; }
            dst += side;
        } else for (int32_t n = side >> 2; n; n--, dst += 4) {
            uint32_t p = s[0], q = s[dc]; s += 2 * dc; uint32_t u = s[0], v = s[dc]; s += 2 * dc;
            dst[0] = (uint16_t)p; dst[1] = (uint16_t)q; dst[2] = (uint16_t)u; dst[3] = (uint16_t)v;
        }
    }
}
