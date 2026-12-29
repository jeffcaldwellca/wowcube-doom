// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "oct_api.h"
#include "oct_consts.h"
#include "app_timing_ids.h"
// Storage speed test, run on a real cube. Every screen shows its own module's figures.
// Each tick does K reads at scattered offsets. K doubles every STEP seconds until the
// module can no longer finish K reads per 50 ms tick; the rate then is the real limit.
// Timing uses the 1 s wall clock, so the cube's clock must be set (the phone app does it).
#define GAP 18
#define CAP 64
#define STEP 3
#define KMAX 512
#define SIZES 3
static const uint32_t SIZE[SIZES] = {64u, 512u, 4096u};
TL static octSprite_t gObjects[CAP];
TL static int32_t gLabel[24];
TL static uint8_t gBuf[4096];
TL static struct {
    int32_t phase, k, secs;      // phase = index in SIZE, SIZES = done
    uint32_t last, reads, seed, errs, ticks;
    int32_t rate[SIZES]; bool limit[SIZES];
} g;
static void show(void) {
    char t[128];
    if (g.last <= 1u) snprintf(t, sizeof(t), "NO CLOCK\nconnect the\nphone app");
    else snprintf(t, sizeof(t), "%s K%d E%u\n64B  %s%d/s\n512B %s%d/s\n4K   %s%d/s", g.phase < SIZES ? "RUN" : "DONE", (int)g.k, (unsigned)g.errs,
             g.limit[0] ? "" : ">", (int)g.rate[0], g.limit[1] ? "" : ">", (int)g.rate[1], g.limit[2] ? "" : ">", (int)g.rate[2]);
    for (int32_t i = 0; i < 24; i++) if (gLabel[i] > 0) OCT_label_embed(&gObjects[gLabel[i]], t);
}
OCT_CALLBACK void on_init() {
    OCT_restart((int*)gObjects, CAP, (int32_t)sizeof(octSprite_t));
    OCT_viewports_layout(SCHEME_CUBE, GAP, GAP);
    OCT_background(0x0010);
    memset(&g, 0, sizeof(g)); g.k = 4;
    for (int32_t i = 0; i < 24; i++) {
        gLabel[i] = OCT_add_label(1, false, i / 4, (float)XSIGN[i % 4] * 120.f, (float)YSIGN[i % 4] * 120.f, 0, FONT_1, ALIGN_CENTER);
        if (gLabel[i] > 0) gObjects[gLabel[i]].Data0 = 0xFFFF;
    }
}
OCT_CALLBACK void on_tick() {
    if (++g.ticks < 20u) return;
    uint32_t now = OCT_calendar_time();
    if (now != g.last) {
        bool first = g.last <= 1u;
        g.last = now;
        if (first) { g.reads = 0; g.secs = 0; }
        else if (g.phase < SIZES && ++g.secs >= STEP) {
            int32_t r = (int32_t)(g.reads / (uint32_t)STEP);
            if (r > g.rate[g.phase]) g.rate[g.phase] = r;
            bool lim = r < 16 * g.k;                       // under 80 % of 20 ticks x K
            if (lim || g.k >= KMAX) { g.limit[g.phase] = lim; g.phase++; g.k = 4; } else g.k *= 2;
            g.reads = 0; g.secs = 0;
        }
        show();
    } else if (g.ticks == 20u) show();
    if (g.phase >= SIZES || g.last <= 1u) return;
    uint32_t n = SIZE[g.phase];
    for (int32_t i = 0; i < g.k; i++) {
        g.seed = g.seed * 1664525u + 1013904223u;
        uint32_t off = (g.seed >> 8) % ((uint32_t)APP_SAVE_SIZE - n) & ~3u;
        if (OCT_save_read(gBuf, off, n) != (int)n) g.errs++;
        g.reads++;
    }
    if (g.ticks % 200u == 0u) OCT_trace(-1, "TIMING phase=%d k=%d %d %d %d errs=%u\n", (int)g.phase, (int)g.k, (int)g.rate[0], (int)g.rate[1], (int)g.rate[2], (unsigned)g.errs);
}
OCT_CALLBACK void on_pretwisted(int32_t side) { (void)side; }
OCT_CALLBACK void on_twisted(int32_t twid, uint32_t ms) { (void)twid; (void)ms; }
OCT_CALLBACK void on_tap(int32_t tapid, int32_t count) { (void)tapid; (void)count; }
OCT_CALLBACK void on_shake(int32_t s) { (void)s; }
