// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "app_pagertest_ids.h"
#define PG_LINKS 40
#define PG_PAGES 20
#define PG_EXTRA 1500                    // 24 labels, one sprite per character
#include "pager.h"                       // the first pager, with 2 KB pages; the game has a faster one
// Page speed test, run on a real cube. Every screen shows its own module's figures, one line per step:
//   A redraws/s with idle 12-link chains            B pages/s, 12 links, 200 pages (stay in the OS cache)
//   C the same with 40 links                        D 40 links, 1000 pages (2 MB: most come from the card)
//   E like B, but through the coroutine (engine on its own stack). Last, because it is the step that may crash.
#define STEPS 5
#define STEP_TICKS 120
TL static struct { int32_t step; uint32_t ticks, f0, l0, bad, seed; int32_t red[STEPS], pages[STEPS]; } g;
TL static int32_t gLabel[24];
static int32_t range(void) { return g.step == 3 ? IMG_PAGES : 200; }
static uint32_t word(uint32_t w) { w *= 2654435761u; w ^= w >> 15; w *= 2246822519u; w ^= w >> 13; return w; }
static int32_t next_page(void) { g.seed = g.seed * 1664525u + 1013904223u; return (int32_t)((g.seed >> 9) % (uint32_t)range()); }
static void check(uint32_t page, const uint8_t* d) { uint32_t v; for (uint32_t i = 0; i < 512u; i += 73u) { memcpy(&v, d + 4u * i, 4); if (v != word(page * 512u + i)) { g.bad++; return; } } }
TL static int32_t gWant;
static void direct(void) {               // called when the wanted page has arrived, or at a chain start with none wanted
    if (gWant >= 0) for (int32_t i = 0; i < PG_PAGES; i++) if (pg.tag[i] == gWant) { check((uint32_t)gWant, pg.data[i]); break; }
    if (g.step < 1 || g.step > 3) { gWant = -1; return; }
    for (bool have = true; have;) { gWant = next_page(); have = false; for (int32_t i = 0; i < PG_PAGES; i++) have |= pg.tag[i] == gWant; }
    pg.faults++; pg.want = (uint16_t)gWant;
}
static void engine_main(void) { for (;;) { if (g.step != 4) { pg_yield(PG_NONE); continue; } uint32_t p = (uint32_t)next_page(); check(p, pg_page(p)); } }
static void show(void) {
    char t[128];
    snprintf(t, sizeof(t), "%s E%u M%u\nA %d\nB %d %d\nC %d %d\nD %d %d\nE %d %d", g.step < STEPS ? "RUN" : "DONE", (unsigned)g.bad, (unsigned)pg.missed, (int)g.red[0],
             (int)g.red[1], (int)g.pages[1], (int)g.red[2], (int)g.pages[2], (int)g.red[3], (int)g.pages[3], (int)g.red[4], (int)g.pages[4]);
    for (int32_t i = 0; i < 24; i++) if (gLabel[i] > 0) OCT_label_embed(&pg.spr[gLabel[i]], t);
}
OCT_CALLBACK void on_init() {
    memset(&g, 0, sizeof(g)); gWant = -1;
    pg_init(engine_main); pg.direct = direct; pg_links(12);
    for (int32_t i = 0; i < 24; i++) {
        gLabel[i] = OCT_add_label(2 * PG_LINKS + 2, false, i / 4, (float)XSIGN[i % 4] * 120.f, (float)YSIGN[i % 4] * 120.f, 0, FONT_1, ALIGN_CENTER);
        if (gLabel[i] > 0) pg.spr[gLabel[i]].Data0 = 0xFFFF;
    }
    show();
}
OCT_CALLBACK void on_tick() {
    if (g.step >= STEPS || ++g.ticks % STEP_TICKS) return;
    if (g.ticks > STEP_TICKS) {          // the first interval lets the cube settle
        g.red[g.step] = (int32_t)((pg.frames - g.f0) * 20u / (3u * STEP_TICKS));   // frames counts all 3 displays
        g.pages[g.step] = (int32_t)((pg.resumes - g.l0) * 20u / STEP_TICKS);
        g.step++;
        pg_links(g.step == 2 || g.step == 3 ? 40 : 12);
        if (g.step == 4) { pg.direct = NULL; pg.want = PG_NONE; }
        if (g.step == STEPS) { pg.direct = direct; pg.want = PG_NONE; gWant = -1; }
    }
    g.f0 = pg.frames; g.l0 = pg.resumes; show();
    OCT_trace(-1, "PTEST step=%d bad=%u missed=%u badcal=%u A=%d B=%d/%d C=%d/%d D=%d/%d E=%d/%d\n", (int)g.step, (unsigned)g.bad, (unsigned)pg.missed, (unsigned)pg.badcal, (int)g.red[0],
        (int)g.red[1], (int)g.pages[1], (int)g.red[2], (int)g.pages[2], (int)g.red[3], (int)g.pages[3], (int)g.red[4], (int)g.pages[4]);
}
OCT_CALLBACK void on_proc_draw(uint16_t* back, int idx, float x, float y, int angle, int vid, int reserved) {
    if (idx <= 0 || idx >= PG_POOL || pg.spr[idx].Procedural != PROCEDURAL_CUSTOM) return;
    if (pg_draw(back, idx)) for (int32_t i = 0; i < 14400; i++) back[i] = g.step < STEPS ? 0x0010 : 0x0200;
}
OCT_CALLBACK void on_pretwisted(int32_t side) { (void)side; }
OCT_CALLBACK void on_twisted(int32_t twid, uint32_t ms) { (void)twid; (void)ms; pg_place(); }
OCT_CALLBACK void on_tap(int32_t tapid, int32_t count) { (void)tapid; (void)count; }
OCT_CALLBACK void on_shake(int32_t s) { (void)s; }
