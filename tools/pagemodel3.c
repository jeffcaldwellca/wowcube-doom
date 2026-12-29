// SPDX-License-Identifier: GPL-2.0-or-later
// Page loads with separate LRU caches for game logic and drawing. usage: pagemodel3 trace page tic_pages frame_pages
// (frame_pages 0 = one shared cache of tic_pages). Demand only; prints means and what the measured cube would do.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#define N 65536
static uint32_t used[2][N], clk, v[2][4096]; static uint8_t in[2][N]; static int n[2];
static int miss(int c, uint32_t p, int cap) { used[c][p] = ++clk; if (in[c][p]) return 0; int b = n[c]; if (b == cap) { b = 0; for (int i = 1; i < cap; i++) if (used[c][v[c][i]] < used[c][v[c][b]]) b = i; in[c][v[c][b]] = 0; } else n[c]++; v[c][b] = p; in[c][p] = 1; return 1; }
int main(int c, char** a) { (void)c;
    uint32_t S = (uint32_t)atoi(a[2]), r[2]; int P = atoi(a[3]), Q = atoi(a[4]), skip = 0; double t = 0, f = 0, ct = 0, cf = 0; int nt = 0, nf = 0;
    static uint32_t buf[65536][2]; size_t got; FILE* h = fopen(a[1], "rb"); if (!h) return 1;
    while ((got = fread(buf, 8, 65536, h)) > 0) for (size_t i = 0; i < got; i++) { r[0] = buf[i][0]; r[1] = buf[i][1]; uint32_t len = r[1] & 65535, k = (r[1] >> 16) & 255;
        if (k == 16) { skip = (int)(r[1] >> 24); if (!skip) { t += ct; nt++; } ct = 0; } else if (k == 17) { if (!skip) { f += cf; nf++; } cf = 0; }
        else if (k < 16 && len) for (uint32_t p = r[0] / S; p <= (r[0] + len - 1) / S; p++) { int d = k && Q; if (miss(d, p, d ? Q : P)) { if (k) cf++; else ct++; } } }
    t /= nt; f /= nf; const double ms = 0.44, base = 36;
    double left = 1000 - 35 * t * ms, fps = left / (f * ms + base);
    printf("%-22s logic %3u KB draw %3u KB | tic %5.1f frame %5.1f pages | cube: %5.1f fps at full speed%s\n", a[1], S * (uint32_t)P / 1024, S * (uint32_t)Q / 1024, t, f, fps > 0 ? fps : 0, fps <= 0 ? " (not possible: slow motion)" : "");
    return 0; }
