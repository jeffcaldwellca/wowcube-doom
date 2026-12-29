// SPDX-License-Identifier: GPL-2.0-or-later
// Demand paging out of the app's own pack, with public calls only.
//
// The game image is packed as 32x32 RAW565 sprites, one 2 KB page each. On each of this module's three
// displays a chain of sprite pairs is drawn: link 0 shows a calibration tile (its orientation on this
// display), link k > 0 shows the page the engine is waiting for. The PROCEDURAL_CUSTOM reader above every
// tile copies it out of the back buffer into the page cache and resumes the engine, which runs until it
// needs another page (that one goes on the next link, same frame) or has nothing left to do.
#pragma once
#include "oct_api.h"
#include "oct_consts.h"
#include "co.h"
#define PG_SIDE 32
#define PG_BYTES 2048u
#define PG_AT ((120 - PG_SIDE) / 2)      // first texel of a tile centred on a display
#ifndef PG_PAGES
#define PG_PAGES 10                      // page cache: 20 KB
#endif
#ifndef PG_LINKS
#define PG_LINKS 12                      // per display, link 0 included
#endif
#ifndef PG_EXTRA
#define PG_EXTRA 0                       // sprites the app adds for itself
#endif
#define PG_POOL (2 + 3 * PG_LINKS * 2 + PG_EXTRA)
#define PG_GAP 18
#define PG_NONE 0xFFFFu

typedef struct {
    octSprite_t spr[PG_POOL];
    uint8_t data[PG_PAGES][PG_BYTES];
    uint16_t tag[PG_PAGES];
    uint32_t used[PG_PAGES], clock;
    int16_t tile[3][PG_LINKS], reader[3][PG_LINKS];
    int8_t ori[3];
    uint16_t want;                       // page the engine waits for, PG_NONE = it is not waiting for data
    bool dead;
    int32_t links;                       // links in use (pg_links), 2..PG_LINKS
    void (*direct)(void);                // test hook: called instead of resuming the engine
    void *eng_sp, *os_sp;
    uint32_t faults, resumes, frames, badcal, missed;
} pager_t;
TL static pager_t pg;
TL static uint8_t pg_stack[CO_STACK] __attribute__((aligned(16)));

// ---- engine side

// Gives the module back to the OS until the next link (page wanted) or the next frame (PG_NONE).
static void pg_yield(uint16_t want) { pg.want = want; co_swap(&pg.eng_sp, pg.os_sp); }

static const uint8_t* pg_page(uint32_t page) {
    for (;;) {
        for (int32_t i = 0; i < PG_PAGES; i++) if (pg.tag[i] == page) { pg.used[i] = ++pg.clock; return pg.data[i]; }
        pg.faults++;
        pg_yield((uint16_t)page);
    }
}
// Blocking read of n bytes at off: what the engine's nor_read becomes.
[[maybe_unused]] static void pg_read(uint32_t off, void* dst, uint32_t n) {
    uint8_t* d = (uint8_t*)dst;
    while (n) {
        uint32_t at = off % PG_BYTES, run = PG_BYTES - at;
        if (run > n) run = n;
        memcpy(d, pg_page(off / PG_BYTES) + at, run);
        d += run; off += run; n -= run;
    }
}

// ---- OS side

static inline int32_t pg_src(int32_t o, int32_t r, int32_t c) {   // texel (r, c) of the page -> buffer index
    const int32_t m = PG_SIDE - 1; int32_t y, x;
    switch (o) { case 0: y = r; x = c; break; case 1: y = c; x = m - r; break;
                 case 2: y = m - r; x = m - c; break; default: y = m - c; x = r; break; }
    return (PG_AT + y) * 120 + PG_AT + x;
}
// The renderer decides at frame start which sprites it draws: changing Frame mid-frame works, unhiding does not
// (the reader would get the page before). So an idle link shows the calibration tile and is never hidden.
static void pg_show(int32_t d, int32_t link, int32_t bmp) {
    octSprite_t* s = &pg.spr[pg.tile[d][link]];
    s->FrameFrom = s->FrameTo = s->Frame = (uint16_t)bmp;
#ifdef PG_TEST_HIDE                      // puts that bug back, to test the marker check in pg_draw
    s->Hidden = bmp == BMP_CAL;
#endif
}
static void pg_place(void) {             // chains go to the displays this module shows now (again after a twist)
    for (int32_t d = 0; d < 3; d++) {
        int32_t q = OCT_screen_quad(d);
        if (q < 0) continue;
        float x = (float)XSIGN[q & 3] * (119.5f + PG_GAP), y = (float)YSIGN[q & 3] * (119.5f + PG_GAP);
        for (int32_t k = 0; k < PG_LINKS; k++) {
            OCT_TM_set(&pg.spr[pg.tile[d][k]].Tm, x, y, 0, q >> 2);
            OCT_TM_set(&pg.spr[pg.reader[d][k]].Tm, x, y, 0, q >> 2);
        }
    }
}
static void pg_init(void (*engine)(void)) {
    memset(&pg, 0, sizeof(pg));
    OCT_restart((int*)pg.spr, PG_POOL, (int32_t)sizeof(octSprite_t));
    OCT_viewports_layout(SCHEME_CUBE, PG_GAP, PG_GAP);
    OCT_background(0);
    for (int32_t i = 0; i < PG_PAGES; i++) pg.tag[i] = PG_NONE;
    pg.want = PG_NONE;
    for (int32_t d = 0; d < 3; d++) { pg.ori[d] = -1; for (int32_t k = 0; k < PG_LINKS; k++) {
        int32_t t = OCT_add(2 * k, false, 0, 0.f, 0.f, 0, false, BMP_CAL, BMP_CAL, 0);
        int32_t r = OCT_add(2 * k + 1, false, 0, 0.f, 0.f, 0, false, 0, 0, 0);
        pg.tile[d][k] = (int16_t)t; pg.reader[d][k] = (int16_t)r;
        pg.spr[r].Procedural = PROCEDURAL_CUSTOM;
        pg.spr[r].Number = (int16_t)(d * PG_LINKS + k);
        if (k) pg_show(d, k, BMP_CAL);
    } }
    pg_place();
    pg.links = PG_LINKS;
    pg.eng_sp = co_make(pg_stack, CO_STACK, engine);
}
static void pg_resume(void) { pg.resumes++; if (pg.direct) pg.direct(); else co_swap(&pg.os_sp, pg.eng_sp); }
// Uses the first n links of every chain (from on_tick: takes effect with the next frame).
[[maybe_unused]] static void pg_links(int32_t n) {
    pg.links = n;
    for (int32_t d = 0; d < 3; d++) for (int32_t k = 0; k < PG_LINKS; k++) pg.spr[pg.tile[d][k]].Hidden = pg.spr[pg.reader[d][k]].Hidden = k >= n;
}
// Reader of a chain. Returns true on the last link of a display: the caller paints the screen then.
// It leaves PG_MARK in the corners of the tile area: still there at the next link = that tile was not drawn.
#define PG_MARK(i) ((uint16_t)(0xA5C3u ^ ((i) * 0x1D2Fu)))
static bool pg_marked(const uint16_t* back) {
    for (int32_t i = 0; i < 4; i++) if (back[pg_src(i, 0, 0)] != PG_MARK((uint32_t)i)) return false;
    return true;
}
static bool pg_draw(uint16_t* back, int32_t idx) {
    int32_t n = pg.spr[idx].Number, d = n / PG_LINKS, k = n % PG_LINKS;
    if (k == 0) {
        pg.frames++;
        pg.ori[d] = -1;                  // calibration tile: texel i holds i + 1
        for (int32_t o = 0; o < 4 && pg.ori[d] < 0; o++)
            if (back[pg_src(o, 0, 0)] == 1 && back[pg_src(o, 0, 1)] == 2 && back[pg_src(o, PG_SIDE - 1, 0)] == 993) pg.ori[d] = (int8_t)o;
        if (pg.ori[d] < 0) pg.badcal++;
    }
    if (pg.ori[d] < 0 || pg.dead) return k == pg.links - 1;
    if (k > 0 && pg.want != PG_NONE && pg.spr[pg.tile[d][k]].Frame == BMP_PAGE0 + pg.want) {
      if (pg_marked(back)) pg.missed++;  // the page stays wanted: next link
      else {
        int32_t v = 0;
        for (int32_t i = 1; i < PG_PAGES; i++) if (pg.used[i] < pg.used[v]) v = i;
        uint16_t* out = (uint16_t*)(void*)pg.data[v];
        for (int32_t r = 0; r < PG_SIDE; r++) for (int32_t c = 0; c < PG_SIDE; c++) *out++ = back[pg_src(pg.ori[d], r, c)];
        pg.tag[v] = pg.want; pg.used[v] = ++pg.clock; pg.want = PG_NONE;
        pg_resume();
      }
    } else if (pg.want == PG_NONE && k == 0) {
        pg_resume();   // one new slice per display and frame
    }
    for (int32_t i = 0; i < 4; i++) back[pg_src(i, 0, 0)] = PG_MARK((uint32_t)i);
    if (k + 1 < pg.links) pg_show(d, k + 1, pg.want == PG_NONE ? BMP_CAL : BMP_PAGE0 + pg.want);
    return k == pg.links - 1;
}
