// SPDX-License-Identifier: GPL-2.0-or-later
// Like pagemodel.c, for ideas not built yet. usage: pagemodel2 trace page ram_pages back_pages links_per_display pack
//   back_pages  pages the display's 28 800 byte buffer holds on top of RAM; emptied after links_per_display loads
//   pack        0 image as it is; N: N-byte lines re-ordered by how many tics/frames touch them (trained on the same
//               trace, so an upper bound on what re-grouping can give)
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXA (4u << 20)
static uint32_t used[MAXA / 256], clk; static int8_t where[MAXA / 256]; // 0 none 1 ram 2 back
static uint32_t ram[1024], back[1024]; static int nr, nb;
static uint32_t (*rec)[2]; static size_t nrec;
static uint32_t *hot, *last, *map, *ord; static uint32_t G;
static int byhot(const void* a, const void* b) { uint32_t x = *(const uint32_t*)a, y = *(const uint32_t*)b; return hot[x] != hot[y] ? (hot[x] < hot[y]) - (hot[x] > hot[y]) : (x > y) - (x < y); }
static int cmp(const void* a, const void* b) { return *(const int*)a - *(const int*)b; }
static int evict(uint32_t* v, int n) { int b = 0; for (int i = 1; i < n; i++) if (used[v[i]] < used[v[b]]) b = i; return b; }
int main(int c, char** a) {
    uint32_t S = (uint32_t)atoi(a[2]); int P = atoi(a[3]), B = atoi(a[4]), L = atoi(a[5]); G = (uint32_t)atoi(a[6]);
    FILE* f = fopen(a[1], "rb"); fseek(f, 0, SEEK_END); nrec = (size_t)ftell(f) / 8; rewind(f); rec = malloc(nrec * 8); if (fread(rec, 8, nrec, f) != nrec) return 1;
    if (G) { uint32_t n = MAXA / G, e = 1; hot = calloc(n, 4); last = calloc(n, 4); map = calloc(n, 4); ord = calloc(n, 4);
        for (size_t i = 0; i < nrec; i++) { uint32_t len = rec[i][1] & 65535; if (((rec[i][1] >> 16) & 255) >= 16) { e++; continue; } if (len) for (uint32_t p = rec[i][0] / G; p <= (rec[i][0] + len - 1) / G; p++) if (last[p] != e) { last[p] = e; hot[p]++; } }
        for (uint32_t i = 0; i < n; i++) ord[i] = i; qsort(ord, n, 4, byhot); for (uint32_t i = 0; i < n; i++) map[ord[i]] = i; }
    static int T[100000], F[100000]; int nt = 0, nf = 0, cur[3] = {0}, skip = 0, links = 0;
    for (size_t i = 0; i < nrec; i++) { uint32_t len = rec[i][1] & 65535, kind = (rec[i][1] >> 16) & 255, fl = rec[i][1] >> 24;
        if (kind == 16) { skip = (int)fl; if (!skip) T[nt++] = cur[0]; cur[0] = 0; continue; }
        if (kind == 17) { if (!skip) F[nf++] = cur[1] + cur[2]; cur[1] = cur[2] = 0; continue; }
        if (kind > 17 || !len) continue;
        uint32_t step = G ? G : S;
        for (uint32_t q = rec[i][0] / step; q <= (rec[i][0] + len - 1) / step; q++) {
            uint32_t p = (G ? map[q] * G : q * S) / S; used[p] = ++clk; if (where[p]) continue;
            cur[kind]++; links++;
            // every loaded page is copied to RAM (LRU); the buffer keeps a second set until its display is done
            if (B) { if (links % L == 0) nb = 0;
                int hit = 0; for (int k = 0; k < nb; k++) hit |= back[k] == p;
                if (hit) { cur[kind]--; links--; } else { if (nb == B) { int v = evict(back, nb); back[v] = back[--nb]; } back[nb++] = p; } }
            { if (nr == P) { int v = evict(ram, nr); where[ram[v]] = 0; ram[v] = ram[--nr]; } ram[nr++] = p; where[p] = 1; } } }
    double st = 0, sf = 0; for (int i = 0; i < nt; i++) st += T[i]; for (int i = 0; i < nf; i++) sf += F[i]; qsort(T, (size_t)nt, 4, cmp); qsort(F, (size_t)nf, 4, cmp);
    printf("page %5u ram %6u back %2d/%-2d pack %3u | loads: tic mean %6.1f p90 %4d  frame mean %6.1f p90 %4d | per second at 35 tics + 10 frames: %6.0f\n", S, S * (uint32_t)P, B, L, G, st / nt, T[nt * 9 / 10], sf / nf, F[nf * 9 / 10], 35 * st / nt + 10 * sf / nf);
    return 0;
}
