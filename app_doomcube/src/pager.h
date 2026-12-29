// SPDX-License-Identifier: GPL-2.0-or-later
// Demand paging out of the app's own pack, with public calls only.
//
// The game image is packed as 32x16 RAW565 sprites, one 1 KB page each. One of the module's three displays, the
// one on the playfield (pg.field, the face that shows the game) or on the face opposite it, draws a chain of sprite pairs: link 0 shows a calibration tile (the display's
// orientation), link k > 0 the page the engine waits for. The PROCEDURAL_CUSTOM reader over every tile copies it
// out of the back buffer into the page cache and resumes the engine, which runs until it needs another page (the
// next link brings it, in the same redraw) or has nothing to do. The other two displays redraw only when their
// text changes. Costs on the cube: docs/notes.md.
#pragma once
#include "oct_api.h"
#include "oct_consts.h"
#include "co.h"
#define PG_W 32
#define PG_H 16
#define PG_BYTES 1024u
#ifndef PG_PAGES
#define PG_PAGES 40                      // page cache, tools/buildcube.py fills the module's memory with it (at most 254)
#endif
#ifndef PG_LINKS
#define PG_LINKS 104                     // link 0 included; one layer per link; 16 fewer links are 3 more pages of cache
#endif
#ifndef PG_SPARE
#define PG_SPARE 12                      // links more than the last redraw needed, see pg_fit()
#endif
#ifndef PG_LEAST
#define PG_LEAST 40
#endif
#define PG_TEXTS 2                       // the other two displays
#define PG_POOL (2 + 2 * (PG_LINKS + PG_TEXTS))
#define PG_GAP 18
#define PG_NONE 0xFFFFu
#define PG_CANARY 0x5AC3E17Du

typedef struct {
    octSprite_t spr[PG_POOL];
    uint8_t data[PG_PAGES][PG_BYTES];
    uint16_t tag[PG_PAGES];
    uint32_t used[PG_PAGES], clock;
    uint8_t slot[IMG_PAGES];             // page -> cache slot, 0xFF = not there
    int16_t tile[PG_LINKS + PG_TEXTS], reader[PG_LINKS + PG_TEXTS];
    int32_t ori;
    int32_t len, need;                   // links in use: 0 .. len-2 and the last one; the last link that brought a page
    int8_t text_plane[PG_TEXTS];         // faces of the other two displays
    int8_t field, turn;                  // the playfield, and how far its picture is turned (90 degrees, counterclockwise)
    int32_t quads;                       // where the displays were at the last pg_place()
    int8_t side;                         // the module is on the left (0) or right (1) of the picture
    int8_t qx, qy;                       // quarter of the picture the active display is: 0 left/upper, 1 right/lower; qx -1: opposite face
    uint16_t want;                       // page the engine waits for, PG_NONE = it is not waiting for data
    bool dead;
    void *eng_sp, *os_sp;
    uint32_t faults, frames, badcal, missed;
} pager_t;
TL static pager_t pg;
TL static uint8_t pg_stack[CO_STACK] __attribute__((aligned(16)));

// ---- engine side

// Gives the module back to the OS until the next link (page wanted) or the next redraw (PG_NONE).
static void pg_yield(uint32_t want) { pg.want = (uint16_t)want; co_swap(&pg.eng_sp, pg.os_sp); }

static const uint8_t* pg_page(uint32_t page) {
    while (pg.slot[page] == 0xFF) { pg.faults++; pg_yield(page); }
    uint32_t s = pg.slot[page];
    pg.used[s] = ++pg.clock;
    return pg.data[s];
}
// Blocking read of n bytes at off; the caller has checked the range.
static void pg_read(uint32_t off, void* dst, uint32_t n) {
    uint8_t* d = (uint8_t*)dst;
    while (n) {
        uint32_t at = off % PG_BYTES, run = PG_BYTES - at;
        if (run > n) run = n;
        memcpy(d, pg_page(off / PG_BYTES) + at, run);
        d += run; off += run; n -= run;
    }
}

// The first n bytes of the page cache as a buffer, until the engine runs again. Its pages are loaded again later.
[[maybe_unused]] static void* pg_borrow(uint32_t n) {
    for (uint32_t i = 0; i * PG_BYTES < n; i++) {
        if (pg.tag[i] != PG_NONE) pg.slot[pg.tag[i]] = 0xFF;
        pg.tag[i] = PG_NONE; pg.used[i] = 0;
    }
    return pg.data;
}

// ---- OS side

// Texel (r, c) of a w x h picture centred on the display -> index in the 120x120 back buffer, for orientation o.
static inline int32_t pg_src(int32_t o, int32_t w, int32_t h, int32_t r, int32_t c) {
    const int32_t x0 = (120 - w) / 2, y0 = (120 - h) / 2;
    switch (o) { case 0: return (y0 + r) * 120 + x0 + c;
                 case 1: return (x0 + c) * 120 + y0 + h - 1 - r;
                 case 2: return (y0 + h - 1 - r) * 120 + x0 + w - 1 - c;
                 default: return (x0 + w - 1 - c) * 120 + y0 + r; }
}
static int32_t pg_orientation(const uint16_t* back) {      // calibration tile: texel i holds i + 1
    for (int32_t o = 0; o < 4; o++)
        if (back[pg_src(o, PG_W, PG_H, 0, 0)] == 1 && back[pg_src(o, PG_W, PG_H, 0, 1)] == 2 &&
            back[pg_src(o, PG_W, PG_H, PG_H - 1, 0)] == (PG_H - 1) * PG_W + 1) return o;
    return -1;
}
#if defined(__arm__)
__attribute__((optimize("O3"), noinline))
#endif
static void pg_copy(uint16_t* dst, const uint16_t* back, int32_t o) {
    typedef uint32_t __attribute__((may_alias, aligned(2))) u32a;
    const int32_t at = pg_src(o, PG_W, PG_H, 0, 0), dc = pg_src(o, PG_W, PG_H, 0, 1) - at, dr = pg_src(o, PG_W, PG_H, 1, 0) - at;
    const uint16_t* row = back + at;
    for (int32_t r = 0; r < PG_H; r++, row += dr) {
        const uint16_t* s = row;
        if (dc == 1) {                   // straight rows: two pixels at a time
            const u32a* a = (const u32a*)(const void*)s; u32a* d = (u32a*)(void*)dst;
            for (int32_t n = PG_W / 4; n; n--, a += 2, d += 2) { uint32_t x = a[0], y = a[1]; d[0] = x; d[1] = y; }
            dst += PG_W;
        } else for (int32_t n = PG_W / 4; n; n--, dst += 4) {
            uint32_t p = s[0], q = s[dc]; s += 2 * dc; uint32_t u = s[0], v = s[dc]; s += 2 * dc;
            dst[0] = (uint16_t)p; dst[1] = (uint16_t)q; dst[2] = (uint16_t)u; dst[3] = (uint16_t)v;
        }
    }
}
// The renderer decides at the start of a redraw which sprites it draws: changing Frame in mid-redraw works,
// unhiding does not. So an idle link shows the calibration tile and is never hidden.
static void pg_show(int32_t link, int32_t bmp) {
    octSprite_t* s = &pg.spr[pg.tile[link]];
    s->FrameFrom = s->FrameTo = s->Frame = (uint16_t)bmp;
}
// A link costs time even when it brings nothing (0.1-0.17 ms), and most frames need far fewer than PG_LINKS. So the
// links between len-2 and the last one, which paints, are hidden. A redraw that ran out of links gets all of them next.
static void pg_fit(void) {
    int32_t n = pg.want != PG_NONE ? PG_LINKS : pg.need + 2 + PG_SPARE;
    if (n < PG_LEAST) n = PG_LEAST;
    if (n < pg.len - 8) n = pg.len - 8;  // shorter only step by step: one light frame says little
    if (n > PG_LINKS) n = PG_LINKS;
    for (int32_t k = n - 1; k < pg.len - 1; k++) pg.spr[pg.tile[k]].Hidden = pg.spr[pg.reader[k]].Hidden = 1;
    for (int32_t k = pg.len - 1; k < n - 1; k++) pg.spr[pg.tile[k]].Hidden = pg.spr[pg.reader[k]].Hidden = 0;
    pg.len = n;
}
static int32_t pg_opposite(int32_t p) { return p == OCT_PLANE_TOP ? OCT_PLANE_BOTTOM : p == OCT_PLANE_BOTTOM ? OCT_PLANE_TOP : ((p + 1) & 3) + 1; }
// "Up" of the picture is (-sin, cos) of its turn in the plane's x, y; "right" is (cos, sin).
static inline float pg_right(float x, float y) { return pg.turn == 0 ? x : pg.turn == 1 ? y : pg.turn == 2 ? -x : -y; }
static inline float pg_up(float x, float y) { return pg.turn == 0 ? y : pg.turn == 1 ? -x : pg.turn == 2 ? -y : x; }
// Angle/90 of "up" on face s towards its neighbour p, [p][s] (the kit template's UP_TOWARD table); 9: no common edge
static const uint8_t PG_TOWARD[6][6] = {{9, 0, 0, 0, 0, 9}, {2, 9, 1, 9, 3, 0}, {3, 3, 9, 1, 9, 3}, {0, 9, 3, 9, 1, 2}, {1, 1, 9, 3, 9, 1}, {9, 2, 2, 2, 2, 9}};
static int32_t pg_quads(void) { return OCT_screen_quad(0) | OCT_screen_quad(1) << 8 | OCT_screen_quad(2) << 16; }
static void pg_place(void) {             // after a twist the module's displays are on other faces
    int32_t text = 0;
    pg.quads = pg_quads();
    for (int32_t d = 0; d < 3; d++) {
        int32_t q = OCT_screen_quad(d);
        if (q < 0) continue;
        int8_t plane = (int8_t)(q >> 2);
        float x = (float)XSIGN[q & 3] * (119.5f + PG_GAP), y = (float)YSIGN[q & 3] * (119.5f + PG_GAP);
        bool active = plane == pg.field || plane == pg_opposite(pg.field);
        if (!active && text >= PG_TEXTS) continue;
        int32_t from = active ? 0 : PG_LINKS + text, to = active ? PG_LINKS : from + 1;
        if (active) { pg.qx = plane != pg.field ? -1 : pg_right(x, y) > 0; pg.qy = pg_up(x, y) < 0; } else { pg.text_plane[text] = plane; text++; }
        for (int32_t k = from; k < to; k++) {      // same layer: the reader sits lower, so it is drawn after its tile
            OCT_TM_set(&pg.spr[pg.tile[k]].Tm, x, y, 0, plane);
            OCT_TM_set(&pg.spr[pg.reader[k]].Tm, x, y - 8.f, 0, plane);
        }
    }
    float r = 0.f;
    for (int32_t i = 0; i < PG_TEXTS; i++) {
        pg.spr[pg.reader[PG_LINKS + i]].DrawKey++;
        int32_t a = PG_TOWARD[pg.text_plane[i]][pg.field];
        if (a < 4) r += pg_right(a == 1 ? -1.f : a == 3 ? 1.f : 0.f, a == 0 ? 1.f : a == 2 ? -1.f : 0.f);
    }
    pg.side = r > 0.f;
}
static void pg_init(void (*engine)(void), int32_t field, int32_t turn) {
    memset(&pg, 0, sizeof(pg));
    pg.field = (int8_t)field; pg.turn = (int8_t)turn;
    OCT_restart((int*)pg.spr, PG_POOL, (int32_t)sizeof(octSprite_t));
    OCT_viewports_layout(SCHEME_CUBE, PG_GAP, PG_GAP);
    OCT_background(0);
    memset(pg.slot, 0xFF, sizeof(pg.slot));
    for (int32_t i = 0; i < PG_PAGES; i++) pg.tag[i] = PG_NONE;
    pg.want = PG_NONE; pg.ori = -1; pg.len = PG_LINKS;
    for (int32_t k = 0; k < PG_LINKS + PG_TEXTS; k++) {
        int32_t layer = k < PG_LINKS ? k : 0;
        int32_t t = OCT_add(layer, false, 0, 0.f, 0.f, 0, false, BMP_CAL, BMP_CAL, 0);
        int32_t r = OCT_add(layer, false, 0, 0.f, 0.f, 0, false, 0, 0, 0);
        pg.tile[k] = (int16_t)t; pg.reader[k] = (int16_t)r;
        pg.spr[r].Procedural = PROCEDURAL_CUSTOM; pg.spr[r].Number = (int16_t)k;
        if (k >= PG_LINKS) pg.spr[r].Keyed = 1;
    }
    pg_place();
    *(uint32_t*)(void*)pg_stack = PG_CANARY;
    pg.eng_sp = co_make(pg_stack, CO_STACK, engine);
}
static void pg_resume(void) { co_swap(&pg.os_sp, pg.eng_sp); }
static bool pg_stack_ok(void) { return *(const uint32_t*)(const void*)pg_stack == PG_CANARY; }
// A mark in the corners of the tile area: still there at the next link = that tile was not drawn.
static const int16_t PG_AT[4] = {(120 - PG_H) / 2 * 120 + (120 - PG_W) / 2, (120 - PG_W) / 2 * 120 + (120 + PG_H) / 2 - 1,
                                 (120 + PG_H) / 2 * 120 - 120 + (120 + PG_W) / 2 - 1, (120 + PG_W) / 2 * 120 - 120 + (120 - PG_H) / 2};
#define PG_MARK(i) ((uint16_t)(0xA5C3u ^ ((uint32_t)(i) * 0x1D2Fu)))
static bool pg_marked(const uint16_t* back) {
    for (int32_t i = 0; i < 4; i++) if (back[PG_AT[i]] != PG_MARK(i)) return false;
    return true;
}
// Reader k of the chain. True on the last link: the caller paints the screen then.
static bool pg_draw(uint16_t* back, int32_t k) {
    if (k == 0) {
        pg.frames++; pg.need = 0;
        pg.ori = pg_orientation(back);
        if (pg.ori < 0) pg.badcal++;
    }
    if (pg.ori < 0 || pg.dead) return k == PG_LINKS - 1;
    if (k > 0 && pg.want != PG_NONE && pg.spr[pg.tile[k]].Frame == BMP_PAGE0 + pg.want) {
        if (pg_marked(back)) pg.missed++;                  // the page stays wanted: next link
        else {
            int32_t v = 0;
            for (int32_t i = 1; i < PG_PAGES; i++) if (pg.used[i] < pg.used[v]) v = i;
            if (pg.tag[v] != PG_NONE) pg.slot[pg.tag[v]] = 0xFF;
            pg_copy((uint16_t*)(void*)pg.data[v], back, pg.ori);
            pg.tag[v] = pg.want; pg.slot[pg.want] = (uint8_t)v; pg.used[v] = ++pg.clock; pg.want = PG_NONE; pg.need = k;
            pg_resume();
        }
    } else if (pg.want == PG_NONE && k == 0) pg_resume();   // it was idle: one new slice per redraw
    if (k == PG_LINKS - 1) { pg_fit(); return true; }
    for (int32_t i = 0; i < 4; i++) back[PG_AT[i]] = PG_MARK(i);
    pg_show(k < pg.len - 2 ? k + 1 : PG_LINKS - 1, pg.want == PG_NONE ? BMP_CAL : BMP_PAGE0 + pg.want);
    return false;
}
