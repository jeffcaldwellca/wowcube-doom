// SPDX-License-Identifier: GPL-2.0-or-later
// Replays a read trace (tools/hostbuild.sh, DMC_TRACE) through an LRU page cache.
// usage: pagemodel trace page_bytes cache_pages [asset_cache_bytes]
// Prints page loads per tic and per frame (3D view + rest), and how many of them miss the OS asset cache (= SD reads).
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MAXP 16384
static uint32_t used[2][MAXP], clk; static uint8_t in[2][MAXP]; static int n[2];
static int lru(int c, uint32_t p, int cap) {      // 1 = miss
    used[c][p] = ++clk; if (in[c][p]) return 0;
    if (n[c] == cap) { uint32_t v = 0, best = 0xFFFFFFFFu; for (uint32_t i = 0; i < MAXP; i++) if (in[c][i] && used[c][i] < best) { best = used[c][i]; v = i; } in[c][v] = 0; n[c]--; }
    in[c][p] = 1; n[c]++; return 1;
}
static int cmp(const void* a, const void* b) { return *(const int*)a - *(const int*)b; }
static void show(const char* name, int* v, int k) {
    if (!k) return; double s = 0; for (int i = 0; i < k; i++) s += v[i]; qsort(v, (size_t)k, sizeof(int), cmp);
    printf("  %s mean %6.1f median %4d p90 %4d p99 %4d max %5d", name, s / k, v[k / 2], v[k * 9 / 10], v[k * 99 / 100], v[k - 1]);
}
int main(int c, char** a) {
    FILE* f = fopen(a[1], "rb"); uint32_t S = (uint32_t)atoi(a[2]); int P = atoi(a[3]); long L2 = c > 4 ? atol(a[4]) : 1090000;
    int cap2 = (int)(L2 / S); if (cap2 > 1024) cap2 = 1024;
    static int T[100000], F[100000]; int nt = 0, nf = 0, cur[3] = {0}; long sd = 0; uint32_t r[2]; int skip = 0;
    static uint32_t buf[1 << 16][2]; size_t got;
    while ((got = fread(buf, 8, 1 << 16, f)) > 0) for (size_t i = 0; i < got; i++) {
        r[0] = buf[i][0]; r[1] = buf[i][1]; int kind = (r[1] >> 16) & 255, fl = (int)(r[1] >> 24); uint32_t len = r[1] & 65535;
        if (kind < 16) { if (!len) continue; for (uint32_t p = r[0] / S; p <= (r[0] + len - 1) / S; p++) if (lru(0, p, P)) { cur[kind]++; sd += lru(1, p, cap2); } }
        else if (kind == 16) { skip = fl; if (!skip) T[nt++] = cur[0]; cur[0] = 0; }          // level loads left out
        else if (kind == 17) { if (!skip) F[nf++] = cur[1] + cur[2]; cur[1] = cur[2] = 0; }   // the status bar of the frame before counts here
    }
    printf("page %5u cache %3d (%6u B)", S, P, S * (uint32_t)P); show("tic", T, nt); show("frame", F, nf); printf("  SD reads/tic %.1f\n", (double)sd / nt);
    return 0;
}
