// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "oct_api.h"
#include "oct_consts.h"
#include "app_tiletest_ids.h"
#include "tilecopy.h"
// Where does the time of a page go? Each step runs one kind of chain on this module's three displays and reports the
// time of one redraw of all three in 0.1 ms. Nothing else is drawn while it measures; text only at the end.
#define GAP 18
#define LINKS 40                         // link 0 = calibration tile
#define LABELS 24
#define CAP (2 + 3 * LINKS * 2 + 1500)
#define SETTLE 40
#define MEASURE 100                      // ticks
enum { NONE, OLD, FAST };
static const struct { int16_t links, side; int8_t tiles, copy; } STEP[] = {
    { 1, 32, 0, NONE},                   // A empty redraw
    {40, 32, 0, NONE},                   // B + 39 readers without a tile
    {40, 32, 1, NONE},                   // C + 39 tiles of 2 KB, looked at but not copied
    {40, 32, 1, OLD},                    // D copied as in the page test
    {40, 32, 1, FAST},                   // E copied with tile_copy
    {40, 64, 1, NONE},                   // F 8 KB tiles, not copied
    {40, 64, 1, FAST},                   // G 8 KB tiles, copied
    {14, 120, 1, FAST},                  // H 13 tiles of 28.8 KB, copied
};
#define STEPS ((int32_t)(sizeof(STEP) / sizeof(STEP[0])))
TL static octSprite_t spr[CAP];
TL static int16_t tile[3][LINKS], reader[3][LINKS], label[LABELS];
TL static uint16_t shown[3][LINKS];
TL static uint16_t buf[14400] __attribute__((aligned(4)));
TL static struct { int32_t step; uint32_t ticks, frames, f0, bad, seed, seen; int32_t ori[3], res[8]; } g;

static inline int32_t src(int32_t side, int32_t o, int32_t r, int32_t c) {
    const int32_t m = side - 1, at = (120 - side) / 2; int32_t y, x;
    switch (o) { case 0: y = r; x = c; break; case 1: y = c; x = m - r; break; case 2: y = m - r; x = m - c; break; default: y = m - c; x = r; break; }
    return (at + y) * 120 + at + x;
}
static uint16_t expect(uint32_t bmp, uint32_t i) { uint32_t w = (bmp * 14400u + i) * 2654435761u; w ^= w >> 15; w *= 2246822519u; w ^= w >> 13; return (uint16_t)w; }
static void set_frame(int32_t d, int32_t k) {
    int32_t base = STEP[g.step].side == 32 ? BMP_S : STEP[g.step].side == 64 ? BMP_M : BMP_L, n = STEP[g.step].side == 32 ? N_S : STEP[g.step].side == 64 ? N_M : N_L;
    uint16_t b;
    do { g.seed = g.seed * 1664525u + 1013904223u; b = (uint16_t)(base + (int32_t)((g.seed >> 9) % (uint32_t)n)); } while (k > 1 && b == shown[d][k - 1]);
    octSprite_t* s = &spr[tile[d][k]]; s->FrameFrom = s->FrameTo = s->Frame = b; shown[d][k] = b;
}
static void place(void) {
    for (int32_t d = 0; d < 3; d++) {
        int32_t q = OCT_screen_quad(d); if (q < 0) continue;
        float x = (float)XSIGN[q & 3] * (119.5f + GAP), y = (float)YSIGN[q & 3] * (119.5f + GAP);
        for (int32_t k = 0; k < LINKS; k++) { OCT_TM_set(&spr[tile[d][k]].Tm, x, y, 0, q >> 2); OCT_TM_set(&spr[reader[d][k]].Tm, x, y, 0, q >> 2); }
    }
}
static void setup(void) {
    bool done = g.step >= STEPS;
    for (int32_t d = 0; d < 3; d++) for (int32_t k = 0; k < LINKS; k++) {
        bool on = k < (done ? 1 : STEP[g.step].links);
        spr[reader[d][k]].Hidden = !on; spr[tile[d][k]].Hidden = !on || (k && !STEP[g.step].tiles);
        if (on && k) set_frame(d, k);
    }
}
OCT_CALLBACK void on_init() {
    OCT_restart((int*)spr, CAP, (int32_t)sizeof(octSprite_t));
    OCT_viewports_layout(SCHEME_CUBE, GAP, GAP); OCT_background(0);
    memset(&g, 0, sizeof(g));
    for (int32_t d = 0; d < 3; d++) for (int32_t k = 0; k < LINKS; k++) {
        int32_t t = OCT_add(2 * k, false, 0, 0.f, 0.f, 0, false, BMP_CAL, BMP_CAL, 0), r = OCT_add(2 * k + 1, false, 0, 0.f, 0.f, 0, false, 0, 0, 0);
        tile[d][k] = (int16_t)t; reader[d][k] = (int16_t)r; spr[r].Procedural = PROCEDURAL_CUSTOM; spr[r].Number = (int16_t)(d * LINKS + k);
    }
    place(); setup();
}
OCT_CALLBACK void on_tick() {
    if (g.step >= STEPS) return;
    g.ticks++;
    if (g.ticks == SETTLE) g.f0 = g.frames;
    if (g.ticks < SETTLE + MEASURE) return;
    uint32_t n = g.frames - g.f0;        // displays drawn
    g.res[g.step] = n ? (int32_t)((uint32_t)MEASURE * 500u * 3u / n) : -1;
    g.ticks = 0; g.step++; setup();
    OCT_trace(-1, "TILE step=%d bad=%u seen=%u  %d %d %d %d %d %d %d %d\n", (int)g.step, (unsigned)g.bad, (unsigned)g.seen, (int)g.res[0], (int)g.res[1], (int)g.res[2], (int)g.res[3], (int)g.res[4], (int)g.res[5], (int)g.res[6], (int)g.res[7]);
    if (g.step < STEPS) return;
    char t[128];
    snprintf(t, sizeof(t), "DONE X%u\nA %d\nB %d\nC %d\nD %d\nE %d\nF %d\nG %d\nH %d", (unsigned)g.bad, (int)g.res[0], (int)g.res[1], (int)g.res[2], (int)g.res[3], (int)g.res[4], (int)g.res[5], (int)g.res[6], (int)g.res[7]);
    for (int32_t i = 0; i < LABELS; i++) {
        label[i] = (int16_t)OCT_add_label(2 * LINKS + 2, false, i / 4, (float)XSIGN[i % 4] * 120.f, (float)YSIGN[i % 4] * 120.f, 0, FONT_1, ALIGN_CENTER);
        if (label[i] > 0) { spr[label[i]].Data0 = 0xFFFF; OCT_label_embed(&spr[label[i]], t); }
    }
}
OCT_CALLBACK void on_proc_draw(uint16_t* back, int idx, float x, float y, int angle, int vid, int reserved) {
    static const uint16_t COLOR[] = {0x0010, 0x0011, 0x0012, 0x0013, 0x0014, 0x0015, 0x0016, 0x0017, 0x0200};
    if (idx <= 0 || idx >= CAP || spr[idx].Procedural != PROCEDURAL_CUSTOM) return;
    int32_t d = spr[idx].Number / LINKS, k = spr[idx].Number % LINKS, step = g.step, last = step < STEPS ? STEP[step].links - 1 : 0;
    if (k == 0) {
        g.frames++; g.ori[d] = -1;
        for (int32_t o = 0; o < 4; o++) if (back[src(32, o, 0, 0)] == 1 && back[src(32, o, 0, 1)] == 2 && back[src(32, o, 31, 0)] == 993) g.ori[d] = o;
        if (g.ori[d] < 0) g.bad++;
    } else if (step < STEPS && STEP[step].tiles && g.ori[d] >= 0) {
        const int32_t side = STEP[step].side, o = g.ori[d], n = side * side; const uint32_t b = shown[d][k];
        if (STEP[step].copy == OLD) { uint16_t* p = buf; for (int32_t r = 0; r < 32; r++) for (int32_t c = 0; c < 32; c++) *p++ = back[src(32, o, r, c)]; }
        else if (STEP[step].copy == FAST) tile_copy(buf, back, side, o);
        bool ok = true;
        for (int32_t i = 5; i < n; i += n / 7) ok &= (STEP[step].copy == NONE ? back[src(side, o, i / side, i % side)] : buf[i]) == expect(b, (uint32_t)i);
        if (!ok) g.bad++;
        g.seen++;
        if (k < last) set_frame(d, k + 1);               // chosen in mid-frame, as the pager does
    }
    if (k == last) { uint32_t c = COLOR[step] * 0x10001u; uint32_t* p = (uint32_t*)(void*)back; for (int32_t i = 0; i < 7200; i++) p[i] = c; }
}
OCT_CALLBACK void on_pretwisted(int32_t side) { (void)side; }
OCT_CALLBACK void on_twisted(int32_t twid, uint32_t ms) { (void)twid; (void)ms; place(); }
OCT_CALLBACK void on_tap(int32_t tapid, int32_t count) { (void)tapid; (void)count; }
OCT_CALLBACK void on_shake(int32_t s) { (void)s; }
