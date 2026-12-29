// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "oct_api.h"
#include "oct_consts.h"
#include "app_onescreen_ids.h"
#include "tilecopy.h"
// Is one redraw cheap when only one of a module's three displays changes, and can that display carry 119 pages?
// The active display is the one on the top or bottom face (every module has exactly one). Results: 0.1 ms per redraw.
#define GAP 18
#define LINKS 120                        // link 0 = calibration tile; one layer per link
#define LABELS 24
#define CAP (2 + 2 * (LINKS + 2) + 2 + 1500)
#define SETTLE 40
#define MEASURE 100                      // ticks
#ifndef READER_DY
#define READER_DY (-8.f)                 // same layer as its tile, lower on the face = drawn after it
#endif
static const struct { int16_t links; bool all, still, walls; } STEP[] = {
    {  1, true , false, false},          // A all three displays, empty (reference: line A of the tile test)
    {  1, false, false, false},          // B one display, empty
    { 40, false, false, false},          // C one display,  39 pages
    { 80, false, false, false},          // D one display,  79 pages
    {120, false, false, false},          // E one display, 119 pages
    {120, false, true , false},          // F the same, still pictures on the other two
    {120, false, true , true },          // G the same + 120x120 pixels of textured wall columns
};
#define STEPS ((int32_t)(sizeof(STEP) / sizeof(STEP[0])))
TL static octSprite_t spr[CAP];
TL static int16_t tile[LINKS + 2], reader[LINKS + 2], still[2], label[LABELS];   // last two pairs: the other displays
TL static uint16_t shown[LINKS], buf[1024] __attribute__((aligned(4))), pal[256];
TL static uint8_t cmap[256];
TL static struct { int32_t step, ori, res[8], pages; uint32_t ticks, frames, f0, s0, bad, seed, seen; } g;

static uint16_t expect(uint32_t bmp, uint32_t i) { uint32_t w = (bmp * 14400u + i) * 2654435761u; w ^= w >> 15; w *= 2246822519u; w ^= w >> 13; return (uint16_t)w; }
static inline int32_t src(int32_t o, int32_t r, int32_t c) {
    int32_t y, x;
    switch (o) { case 0: y = r; x = c; break; case 1: y = c; x = 31 - r; break; case 2: y = 31 - r; x = 31 - c; break; default: y = 31 - c; x = r; break; }
    return (44 + y) * 120 + 44 + x;
}
static void set_frame(int32_t k) {
    uint16_t b;
    do { g.seed = g.seed * 1664525u + 1013904223u; b = (uint16_t)(BMP_S + (int32_t)((g.seed >> 9) % (uint32_t)N_S)); } while (k > 1 && b == shown[k - 1]);
    octSprite_t* s = &spr[tile[k]]; s->FrameFrom = s->FrameTo = s->Frame = b; shown[k] = b;
}
static void place(void) {
    int32_t other = 0;
    for (int32_t d = 0; d < 3; d++) {
        int32_t q = OCT_screen_quad(d); if (q < 0) continue;
        int8_t plane = (int8_t)(q >> 2);
        float x = (float)XSIGN[q & 3] * (119.5f + GAP), y = (float)YSIGN[q & 3] * (119.5f + GAP);
        bool active = plane == OCT_PLANE_TOP || plane == OCT_PLANE_BOTTOM;
        if (!active && other > 1) continue;
        int32_t from = active ? 0 : LINKS + other, to = active ? LINKS : from + 1;
        for (int32_t k = from; k < to; k++) { OCT_TM_set(&spr[tile[k]].Tm, x, y, 0, plane); OCT_TM_set(&spr[reader[k]].Tm, x, y + READER_DY, 0, plane); }
        if (!active) OCT_TM_set(&spr[still[other++]].Tm, x, y, 0, plane);
    }
}
static void setup(void) {
    bool done = g.step >= STEPS; int32_t links = done ? 1 : STEP[g.step].links;
    for (int32_t k = 0; k < LINKS; k++) { spr[tile[k]].Hidden = spr[reader[k]].Hidden = k >= links; if (k && k < links) set_frame(k); }
    for (int32_t i = 0; i < 2; i++) {
        spr[tile[LINKS + i]].Hidden = spr[reader[LINKS + i]].Hidden = !(done || STEP[g.step].all);
        spr[still[i]].Hidden = done || !STEP[g.step].still;
    }
}
OCT_CALLBACK void on_init() {
    OCT_restart((int*)spr, CAP, (int32_t)sizeof(octSprite_t));
    OCT_viewports_layout(SCHEME_CUBE, GAP, GAP); OCT_background(0);
    memset(&g, 0, sizeof(g));
    for (int32_t i = 0; i < 256; i++) { cmap[i] = (uint8_t)(i * 7 + 3); pal[i] = (uint16_t)(i * 257); }
    for (int32_t k = 0; k < LINKS + 2; k++) {
        int32_t layer = k < LINKS ? k : 0;
        int32_t t = OCT_add(layer, false, 0, 0.f, 0.f, 0, false, BMP_CAL, BMP_CAL, 0), r = OCT_add(layer, false, 0, 0.f, 0.f, 0, false, 0, 0, 0);
        tile[k] = (int16_t)t; reader[k] = (int16_t)r; spr[r].Procedural = PROCEDURAL_CUSTOM; spr[r].Number = (int16_t)k;
    }
    for (int32_t i = 0; i < 2; i++) still[i] = (int16_t)OCT_add(0, false, 0, 0.f, 0.f, 0, false, BMP_STILL, BMP_STILL, 0);
    place(); setup();
}
OCT_CALLBACK void on_tick() {
    if (g.step >= STEPS) return;
    g.ticks++;
    if (g.ticks == SETTLE) { g.f0 = g.frames; g.s0 = g.seen; }
    if (g.ticks < SETTLE + MEASURE) return;
    uint32_t n = g.frames - g.f0;        // redraws of the active display
    g.res[g.step] = n ? (int32_t)((uint32_t)MEASURE * 500u / n) : -1;
    if (g.step == 4) g.pages = n ? (int32_t)((g.seen - g.s0 + n / 2) / n) : -1;
    g.ticks = 0; g.step++; setup();
    OCT_trace(-1, "ONE step=%d bad=%u seen=%u pages=%d  %d %d %d %d %d %d %d\n", (int)g.step, (unsigned)g.bad, (unsigned)g.seen, (int)g.pages, (int)g.res[0], (int)g.res[1], (int)g.res[2], (int)g.res[3], (int)g.res[4], (int)g.res[5], (int)g.res[6]);
    if (g.step < STEPS) return;
    char t[128];
    snprintf(t, sizeof(t), "DONE X%u\nP %d\nA %d\nB %d\nC %d\nD %d\nE %d\nF %d\nG %d", (unsigned)g.bad, (int)g.pages, (int)g.res[0], (int)g.res[1], (int)g.res[2], (int)g.res[3], (int)g.res[4], (int)g.res[5], (int)g.res[6]);
    for (int32_t i = 0; i < LABELS; i++) {
        label[i] = (int16_t)OCT_add_label(4, false, i / 4, (float)XSIGN[i % 4] * 120.f, (float)YSIGN[i % 4] * 120.f, 0, FONT_1, ALIGN_CENTER);
        if (label[i] > 0) { spr[label[i]].Data0 = 0xFFFF; OCT_label_embed(&spr[label[i]], t); }
    }
}
// What Doom's wall drawer does per pixel: texel, light table, palette; columns, so one buffer row per pixel.
static void walls(uint16_t* back) {
    const uint8_t* tex = (const uint8_t*)(const void*)buf;
    for (int32_t x = 0; x < 120; x++) {
        const uint8_t* col = tex + (x & 15) * 128; uint32_t f = g.frames * 4096u, st = 50000u + (uint32_t)x * 256u; uint16_t* p = back + x;
        for (int32_t y = 0; y < 120; y++, p += 120, f += st) *p = pal[cmap[col[(f >> 16) & 127]]];
    }
}
static void fill(uint16_t* back, uint32_t c) { c *= 0x10001u; uint32_t* p = (uint32_t*)(void*)back; for (int32_t i = 0; i < 7200; i++) p[i] = c; }
OCT_CALLBACK void on_proc_draw(uint16_t* back, int idx, float x, float y, int angle, int vid, int reserved) {
    if (idx <= 0 || idx >= CAP || spr[idx].Procedural != PROCEDURAL_CUSTOM) return;
    const int32_t k = spr[idx].Number, step = g.step, last = step < STEPS ? STEP[step].links - 1 : 0;
    const uint32_t color = step < STEPS ? 0x0010u + (uint32_t)step : 0x0200u;
    if (k >= LINKS) { fill(back, color); return; }
    if (k == 0) {
        g.frames++; g.ori = -1;
        for (int32_t o = 0; o < 4; o++) if (back[src(o, 0, 0)] == 1 && back[src(o, 0, 1)] == 2 && back[src(o, 31, 0)] == 993) g.ori = o;
        if (g.ori < 0) g.bad++;
    } else if (g.ori >= 0) {
        tile_copy(buf, back, 32, g.ori);
        bool ok = true;
        for (int32_t i = 5; i < 1024; i += 146) ok &= buf[i] == expect(shown[k], (uint32_t)i);
        if (ok) g.seen++; else g.bad++;
        if (k < last) set_frame(k + 1);  // chosen in mid-frame, as the pager does
    }
    if (k == last) { if (step < STEPS && STEP[step].walls) walls(back); else fill(back, color); }
}
OCT_CALLBACK void on_pretwisted(int32_t side) { (void)side; }
OCT_CALLBACK void on_twisted(int32_t twid, uint32_t ms) { (void)twid; (void)ms; place(); }
OCT_CALLBACK void on_tap(int32_t tapid, int32_t count) { (void)tapid; (void)count; }
OCT_CALLBACK void on_shake(int32_t s) { (void)s; }
