// SPDX-License-Identifier: GPL-2.0-or-later
// Doom on a WOWCube: the engine (vendor/dmc100-doom with port/cube/glue.c) runs on every module and draws the
// module's quarter of the face that was up at the start. Tilt walks and turns, a tap shoots, doors open on their own, a turn of
// the bottom (or top) layer changes the weapon, and before the start the level. An exit leads to the next level.
// All modules get the same input for the same game tic, so their games stay equal; a twist breaks that, see resync(). With -DSELFTEST=1 the app plays a
// recorded run of E1M1 instead, checks it against the original engine and shows its speed.
#pragma once
#include "app_doomcube_ids.h"
#include "pager.h"
#include "cube.h"
#if defined(__arm__)
static cube_engine_t* engine_open(const cube_host_t* h) { return cube_engine(h); }
extern "C" { extern uint32_t __bss_start__[], __bss_end__[]; }
static void clear_bss(void) { for (uint32_t* p = __bss_start__; p < __bss_end__; p++) *p = 0; }
#else                                    // simulator: eight modules in one process, each opens its own engine, a new one at every launch (24 copies)
#include <dlfcn.h>
static cube_engine_t* engine_open(const cube_host_t* h) {
    static int next;
    char p[512]; snprintf(p, sizeof(p), "%s/engine%d.dylib", CUBE_ENGINE_DIR, __atomic_fetch_add(&next, 1, __ATOMIC_SEQ_CST) % 24);
    void* lib = dlopen(p, RTLD_NOW | RTLD_LOCAL);
    if (!lib) { OCT_trace(-1, "ENGINE %s\n", dlerror()); return nullptr; }
    return ((cube_engine_t* (*)(const cube_host_t*))dlsym(lib, "cube_engine"))(h);
}
static void clear_bss(void) {}
#endif
extern "C" const uint8_t font8x8[95][8];
#ifndef SELFTEST
#define SELFTEST 0
#endif
#define INPUTS 256                       // ticks of input kept: a module may be 12.8 s behind (it loads a level)
#define TILT_DEAD 0.07f                  // sine of the tilt that does nothing, and that gives full speed
#define TILT_FULL 0.42f
#define FIRE_TICKS 3                     // a tap holds the trigger this long
#define SYNC_AFTER 40                    // ticks from the last twist to the copy of the game; it starts at a multiple of 16 of the system's ticks
#define SYNC_LATE 5                      // ticks an event may be late on some module
#define SWAP_AFTER 4                     // ticks from a twist to the change of weapon: by then all modules know of it
#define LEVEL_SYNC 24                    // ticks from an exit to the copy that all modules begin the next level with, before its pause ends
#define SYNC_REST 8                      // ticks the engines get to stop between two tics
#define VOICES (OCT_SND_VOICES_MAX - 2)   // for effects; the music takes one, and two while a piece fades into the next
#ifndef MUSIC_VOL
#define MUSIC_VOL 45
#endif
#define SOUND_LATE 10                    // ticks after which a sound is not worth playing
#define SOUND_FULL 64                    // the engine's volume that plays at 100 %
#ifndef TEST_LOG
#define TEST_LOG 0                      // 1: trace sounds and twists (tests)
#endif
#define TEXT_CELLS 7                     // 7 x 7 characters of 16 x 16 pixels on a 120 x 120 display

TL static cube_engine_t* ce;
TL static struct {
    int32_t ticks, t0, frozen;
    uint32_t cal0, late0, pages0, frames0, redraws0;
    char text[TEXT_CELLS * TEXT_CELLS];
    char fail[41];
    uint32_t mark;
    int32_t hud, shown_fps, fps_frames, up[PG_TEXTS];
} ui;
TL static struct {                       // the same on all modules
    cube_input_t ring[INPUTS];
    uint32_t count, hash;                // ticks of input so far, and their hash
    int32_t fire, away;
    float x0, y0;                        // how the cube is held: gravity in the picture at the start
    bool started;
    int32_t sync_at;                     // the system's tick of the next copy, 0 = none
    int32_t quiet;                       // events up to this tick are ignored: a copy has just ended
    int32_t shared;                      // the system's tick minus count
    int32_t sync_fails;
    int32_t swap_at[4];                  // the system's tick of a change of weapon, 0 = none
    int8_t swap[4];                      // 1 next, -1 previous
    int8_t swap_late;                    // came too close before a copy: the leader's goes along with it
    bool opened;                         // a layer has started to turn and not arrived
    bool asked;                          // a copy is under way
    bool load;                           // a copy waits until this module's engine rests
    bool boot;                           // the leader's level is on its way to all modules, at the start of the app
    uint32_t map_done;                   // cube_stats_t.map_at of the level that has had its copy
} in;

static void host_read(uint32_t off, void* dst, uint32_t n) { pg_read(off, dst, n); }
static int32_t host_ticks(void) { return ui.ticks; }
static void host_panic(const char* msg);
static const cube_input_t* host_input(uint32_t tick) {
    if (tick >= in.count) return nullptr;
    if (in.count - tick > INPUTS) host_panic("TOO SLOW");
    return &in.ring[tick % INPUTS];
}

// ---- sound: the four modules on the far side of the picture play it. They draw nothing, so it costs no frames, and
// each plays louder what is on its side. The engine runs between two ticks; the sounds of that time start at the tick.

TL static struct {
    struct { uint8_t id, vol; } wait[8];
    uint8_t waits, id[VOICES];           // engine's number of the sound on a voice
    int32_t start[VOICES], end[VOICES];  // ticks
    int32_t music0, piece;               // the system's tick at which the track began, 0 = not yet; the piece begun last
    int32_t track;                       // the level it belongs to, from 0
} snd;
static int32_t host_sound(uint32_t tick, int32_t id, int32_t vol, int32_t sep) {
    if (pg.qx >= 0 || id <= 0 || id >= SFX_COUNT || !SFX_SOUND[id]) return 0;
    if (!SELFTEST && tick + SOUND_LATE < in.count) return 0;               // catching up
    int32_t g = pg.side ? sep : 254 - sep;                                 // 127 and more: this side hears all of it
    vol = vol * 100 / SOUND_FULL * (g > 127 ? 127 : g < 0 ? 0 : g) / 127;
    if (vol > 100) vol = 100;
    if (vol > 0 && snd.waits < 8) { snd.wait[snd.waits].id = (uint8_t)id; snd.wait[snd.waits++].vol = (uint8_t)vol; }
    return SFX_TICKS[SFX_SOUND[id] - 1];
}
static void play_sounds(void) {          // nothing can stop a sound, so none may pile up
    for (int32_t i = 0; i < snd.waits; i++) {
        int32_t id = snd.wait[i].id, len = SFX_TICKS[SFX_SOUND[id] - 1], v = -1, idle = 0;
        bool skip = false;
        for (int32_t k = 0; k < VOICES; k++) {
            int32_t left = snd.end[k] - ui.ticks;
            if (left <= 0) { v = k; idle++; continue; }
            if (snd.id[k] == id && (len <= 7 ? left > 1 : ui.ticks - snd.start[k] < 3)) skip = id != SFX_CHGUN;   // a moving floor repeats its sound before it ends
        }
        if (skip || v < 0 || (idle < 3 && snd.wait[i].vol < 30)) continue; // faint ones do not take the last voices
        int32_t ok = SND_play(SND_ASSET0 + SFX_SOUND[id] - 1, snd.wait[i].vol);
        snd.id[v] = (uint8_t)id; snd.start[v] = ui.ticks; snd.end[v] = ui.ticks + len;
        if (TEST_LOG) OCT_trace(-1, "SND tick=%u id=%d vol=%d side=%d ok=%d\n", (unsigned)ui.ticks, (int)id, (int)snd.wait[i].vol, (int)pg.side, (int)ok);
        (void)ok;                        // differs between modules
    }
    snd.waits = 0;
}

// The track is a chain of short pieces, as nothing can stop or loop a sound. All modules keep the time, the far ones play;
// one that a twist brings there joins in with the next piece. The system's ticks go on while it holds the game for a copy:
// a piece that was due then comes late, and the track goes on from there.
[[maybe_unused]] static void play_music(void) {
    if (!MUSIC_PIECES || !snd.music0) return;
    int32_t t = (int32_t)in.count + in.shared - snd.music0, len = MUSIC_TICKS[snd.track], k = t / len, map = ce->st.map - 1;
    if (t < 0 || k <= snd.piece) return;
    if (t % len > 1) snd.music0 += t % len;                                // not for one tick: that may differ between modules
    if (map != snd.track && map >= 0 && map < LEVELS && in.count >= ce->st.map_at + 16) {     // by then all modules know the new level
        snd.music0 += k * len; k = 0; snd.track = map;
    }
    snd.piece = k;
    if (pg.qx >= 0) return;
    int32_t ok = SND_play(MUSIC_FIRST[snd.track] + k % MUSIC_COUNT[snd.track], MUSIC_VOL);
    if (TEST_LOG) OCT_trace(-1, "MUS tick=%d piece=%d track=%d ok=%d\n", (int)((int32_t)in.count + in.shared), (int)k, (int)snd.track, (int)ok);
    (void)ok;
}

static void host_idle(void) { pg_yield(PG_NONE); }
static void fail(const char* msg) {
    int32_t i = 0;
    for (; i < 40 && msg[i]; i++) ui.fail[i] = msg[i];
    ui.fail[i] = 0; pg.dead = true;
}
static void host_panic(const char* msg) { fail(msg); for (;;) pg_yield(PG_NONE); }

// ---- the text on the two side displays

static void row(int32_t r, char key, uint32_t v) {
    char* p = ui.text + r * TEXT_CELLS;
    memset(p, ' ', TEXT_CELLS); p[0] = key;
    int32_t i = TEXT_CELLS - 1;
    do { p[i--] = (char)('0' + v % 10); v /= 10; } while (v && i > 0);
}
static uint32_t rate(uint32_t n, uint32_t mul, uint32_t ticks) { return ticks ? (n * mul * 20u + ticks / 2) / ticks : 0; }
static void text_changed(void) { for (int32_t i = 0; i < PG_TEXTS; i++) pg.spr[pg.reader[PG_LINKS + i]].DrawKey++; }
static void show_error(void) {
    memset(ui.text, ' ', sizeof(ui.text)); memcpy(ui.text, "ERROR", 5);
    for (int32_t i = 0; ui.fail[i]; i++) ui.text[TEXT_CELLS + i] = ui.fail[i];
    text_changed();
}
static void line(int32_t r, const char* s) { for (char* p = ui.text + r * TEXT_CELLS; *s; ) *p++ = *s++; }
[[maybe_unused]] static void hud(void) {                  // health, ammunition, armour, kills
    const cube_stats_t* s = &ce->st;
    int32_t key = s->health * 7919 + s->ammo * 601 + s->armor * 31 + s->kills * 100003 + ui.shown_fps * 1000003 + s->weapon * 15485863 + s->map * 32452843 + s->dead + 1;
    if (key == ui.hud) return;
    ui.hud = key;
    memset(ui.text, ' ', sizeof(ui.text));
    if (s->dead) { line(1, "YOU"); line(2, "DIED"); line(4, "TAP TO"); line(5, "RETRY"); text_changed(); return; }
    row(0, 'H', (uint32_t)(s->health > 0 ? s->health : 0)); line(0, "HP");
    if (s->ammo >= 0) row(1, 'A', (uint32_t)s->ammo);
    line(1, "AMMO");
    row(2, 'A', (uint32_t)s->armor); line(2, "ARM");
    static const char NAMES[8][8] = {"FISTS", "PISTOL", "SHOTGUN", "CHAIN G", "ROCKETS", "PLASMA", "BFG", "SAW"};
    line(3, NAMES[s->weapon & 7]);
    row(4, 'K', (uint32_t)s->kills); line(4, "KILL");
    if (LEVELS > 1) { line(5, "E1M"); ui.text[5 * TEXT_CELLS + 3] = (char)('0' + s->map); }
    if (pg.qx >= 0) { row(6, 'F', (uint32_t)ui.shown_fps); line(6, "FPS"); }
    text_changed();
}
[[maybe_unused]] static void choice(void) {               // before the start
    if (LEVELS < 2 || ui.hud == -1 - ce->first) return;
    ui.hud = -1 - ce->first;
    memset(ui.text, ' ', sizeof(ui.text));
    line(0, "E1M"); ui.text[3] = (char)('0' + ce->first);
    line(2, "TWIST"); line(3, "BOTTOM"); line(4, "FOR"); line(5, "ANOTHER"); line(6, "LEVEL");
    text_changed();
}
[[maybe_unused]] static void stats(void) {
    memset(ui.text, ' ', sizeof(ui.text));
    {
        const cube_stats_t* s = &ce->st;
        uint32_t t = (uint32_t)(ui.ticks - ui.t0), sec = OCT_calendar_time() - ui.cal0;
        row(0, 'F', rate(s->frames - ui.frames0, 10, t));                 // frames per second x 10
        uint32_t late = s->late - ui.late0, due = t * 7 / 4;
        row(1, 'S', due ? (due > late ? (due - late) * 100 / due : 0) : 0);   // game speed in percent
        row(2, 'R', rate(pg.frames - ui.redraws0, 10, t));                // redraws per second x 10
        row(3, 'P', rate(pg.faults - ui.pages0, 1, t));                   // pages per second
        row(4, 'C', sec ? (t * 10 + sec / 2) / sec : 0);                  // clock check: 200 = 20.0 ticks per second
        row(5, 'X', pg.missed + pg.badcal);                               // must be 0
        const char* h = !s->demos ? "PLAYING" : s->done_tics == DEMO_TICS && s->done_chain == DEMO_CHAIN ? "DONE OK" : "DONE NO";
        memcpy(ui.text + 6 * TEXT_CELLS, h, TEXT_CELLS);
        if (s->demos && !ui.frozen) {
            ui.frozen = 1;
            OCT_trace(-1, "DOOM done tics=%u chain=%08x frames=%u late=%u faults=%u redraws=%u ticks=%u bad=%u\n", (unsigned)s->done_tics, (unsigned)s->done_chain,
                      (unsigned)s->frames, (unsigned)s->late, (unsigned)pg.faults, (unsigned)pg.frames, (unsigned)t, (unsigned)(pg.missed + pg.badcal));
        }
    }
    text_changed();
}
static void fill(uint16_t* back, uint32_t c) {
    typedef uint32_t __attribute__((may_alias)) u32a;
    c *= 0x10001u; u32a* p = (u32a*)(void*)back;
    for (int32_t i = 0; i < 7200; i++) p[i] = c;
}
static void glyph(uint16_t* p, int32_t dc, int32_t dr, char ch, uint16_t color) {       // 16 x 16
    uint32_t c = (uint8_t)ch; if (c <= 32 || c > 126) return;
    const uint8_t* g = font8x8[c - 32];
    for (int32_t y = 0; y < 16; y++) for (int32_t x = 0; x < 16; x++) if (g[y >> 1] & (0x80 >> (x >> 1))) p[y * dr + x * dc] = color;
}
static void draw_text(uint16_t* back, int32_t which) {
    int32_t o = pg_orientation(back);
    fill(back, 0);
    if (o < 0) return;
    o = (o + 3 * ui.up[which]) & 3;
    const int32_t at = pg_src(o, 120, 120, 0, 0), dc = pg_src(o, 120, 120, 0, 1) - at, dr = pg_src(o, 120, 120, 1, 0) - at;
    for (int32_t i = 0; i < TEXT_CELLS * TEXT_CELLS; i++)
        glyph(back + at + (i / TEXT_CELLS * 16 + 4) * dr + (i % TEXT_CELLS * 16 + 4) * dc, dc, dr, ui.text[i], SELFTEST && i % TEXT_CELLS == 0 ? 0xFD20 : 0xFFFF);
}

// ---- the picture

#if defined(__arm__)
__attribute__((optimize("O2"), noinline))
#endif
static void draw_picture(uint16_t* back) {
    if (pg.ori < 0 || !ce || pg.qx < 0 || !ce->st.frames) { fill(back, 0); return; }
    const int32_t o = (pg.ori + 3 * pg.turn) & 3, at = pg_src(o, 120, 120, 0, 0), dc = pg_src(o, 120, 120, 0, 1) - at, dr = pg_src(o, 120, 120, 1, 0) - at;
    const uint16_t* lut = ce->lut; const uint8_t* s = ce->fb;
    for (int32_t y = 0; y < 120; y++) {
        uint16_t* p = back + at + y * dr;
        for (int32_t x = 30; x; x--, s += 4) { p[0] = lut[s[0]]; p[dc] = lut[s[1]]; p[2 * dc] = lut[s[2]]; p[3 * dc] = lut[s[3]]; p += 4 * dc; }
    }
    if (SELFTEST || pg.qy) return;
    if (LEVELS > 1 && (!in.started || (ce->st.map_at && in.count < ce->st.map_at + PAUSE_LEVEL && in.count >= ce->st.map_at))) {        // which level, while it loads
        const char name[] = {'E', '1', 'M', (char)('0' + (in.started ? ce->st.map : ce->first))};
        for (int32_t i = 0; i < 2; i++) glyph(back + at + 56 * dr + (i * 16 + (pg.qx ? 0 : 88)) * dc, dc, dr, name[i + (pg.qx ? 2 : 0)], 0xFFFF);
    }
    if (in.started) return;
    static const char msg[] = "TAP TO START";                              // across the two upper quarters
    for (int32_t i = 0; i < 6; i++) glyph(back + at + 84 * dr + (i * 16 + (pg.qx ? 0 : 24)) * dc, dc, dr, msg[i + (pg.qx ? 6 : 0)], ui.ticks & 16 ? 0xFFFF : 0xF800);
}

// ---- input: only values that are the same on all modules at the same tick

static int32_t top_side(void) { int32_t t = OCT_TM_top_side(); return t >= 0 && t < 6 ? t : OCT_PLANE_TOP; }
static int32_t up_turn(int32_t plane) { return (((int32_t)OCT_TM_face_up(plane) + 720) % 360 + 45) / 90 & 3; }
static void hold(void) {                 // the way the cube is held now is "stand still"
    float gx = OCT_TM_gravity_x(pg.field), gy = OCT_TM_gravity_y(pg.field);
    in.x0 = pg_right(gx, gy); in.y0 = pg_up(gx, gy);
}
static void choose_field(void) {
    pg.field = (int8_t)top_side(); pg.turn = (int8_t)up_turn(pg.field);
    pg_place(); in.away = 0; hold();
}
static int8_t tilt(float v) {            // fine control near the middle
    float a = (v < 0.f ? -v : v) - TILT_DEAD;
    if (a <= 0.f) return 0;
    a /= TILT_FULL - TILT_DEAD; if (a > 1.f) a = 1.f;
    a = 100.f * a * (0.4f + 0.6f * a);
    return (int8_t)(v < 0.f ? -a : a);
}
[[maybe_unused]] static void read_input(void) {
    if (OCT_TM_gravity_n(pg.field) > -0.25f) in.away++; else in.away = 0;  // the picture no longer faces up
    if (in.away >= 20) choose_field();
    if (!in.started) return;
    float gx = OCT_TM_gravity_x(pg.field), gy = OCT_TM_gravity_y(pg.field);
    cube_input_t* p = &in.ring[in.count % INPUTS];
    p->turn = tilt(pg_right(gx, gy) - in.x0); p->forward = tilt(pg_up(gx, gy) - in.y0);
    p->fire = in.fire > 0; p->swap = 0;
    for (int32_t i = 0; i < 4; i++) if (in.swap_at[i] && (int32_t)in.count + in.shared >= in.swap_at[i]) { p->swap = (int8_t)(p->swap + in.swap[i]); in.swap_at[i] = 0; }
    if (in.fire) in.fire--;
    in.count++;
    if (in.away) p->turn = p->forward = 0;
    in.hash = (in.hash ^ ((uint32_t)(uint8_t)p->turn | (uint32_t)(uint8_t)p->forward << 8 | (uint32_t)p->fire << 16 | (uint32_t)(uint8_t)p->swap << 24)) * 16777619u;
}

// ---- after a twist
//
// While a layer turns, the modules on one side of the cut miss some of the leader's motion reports: for a few ticks
// their tilt differs (seen in the simulator, up to 4 ticks), and from then on their game does. So the leader's inputs
// and game state go to all modules through the save area. What is decided after the copy comes from the copy.
//
// All modules must ask for the copy at the same tick: one that waits for an answer the leader has already given counts
// as stalled, and the system starts the app again. So the time of the copy depends only on what all of them know.
// on_twisted and on_tap come up to two ticks late on some module, but the pose they see is the same everywhere: its
// apply_tick is the time of the event. While the system holds the game for a copy it drops these calls, so an event close
// to the start or the end of a copy is known to some modules only: all of them ignore it. That is no loss, the copy
// repairs what happened before it. If a layer is turning when the copy starts, the leader's record says so, and all plan
// another one. on_pretwisted comes 2-3 ticks apart on the two halves and decides nothing by itself: a turn that is given
// up gets its copy after the next tap.

static_assert(PG_PAGES * PG_BYTES >= sizeof(syncRecord_t), "the page cache lends the buffer");
static int32_t pose_tick(void) {         // the system's tick of the leader's last motion report
    octCubePose_t p; memset(&p, 0, sizeof(p));
    if (OCT_cube_pose(&p, sizeof(p)) < (int)sizeof(p) || !p.apply_tick) return (int32_t)in.count + in.shared;     // old firmware
    return (int32_t)p.apply_tick;
}
static bool sync_near(int32_t now) { return in.asked || now <= in.quiet || (in.sync_at && now > in.sync_at - SYNC_LATE); }
static void sync_after(int32_t ticks) {  // from commands only
    int32_t now = pose_tick();
    if (!sync_near(now)) in.sync_at = (now + ticks + 15) & ~15;
}
// Turning the bottom right (its front edge goes to the right) or the top left is one and the same move of the two halves:
// the id is clockwise for both, seen from outside. A turn by 180 degrees comes as two twists.
[[maybe_unused]] static void swap_weapon(int32_t twid) {
    int32_t side = twid >> 1, now = pose_tick();
    if (twid < 0 || twid > 11 || (side != pg.field && side != pg_opposite(pg.field))) return;
    if (!in.started) { if (ce && ce->first) ce->first = (uint8_t)(1 + (ce->first - 1 + (twid & 1 ? 1 : LEVELS - 1)) % LEVELS); return; }
    if (sync_near(now)) { if (!in.asked && now > in.quiet) in.swap_late = (int8_t)(in.swap_late + (twid & 1 ? 1 : -1)); return; }
    for (int32_t i = 0; i < 4; i++) if (!in.swap_at[i]) { in.swap_at[i] = now + SWAP_AFTER; in.swap[i] = twid & 1 ? 1 : -1; return; }
}
static void sync_load(void) {            // the game state, when the engine rests
    if (!in.load || !ce->resting) return;
    syncRecord_t* r = (syncRecord_t*)pg_borrow(sizeof(syncRecord_t));
    in.load = false; ce->rest = 0;
    if (OCT_save_read(r, 0, sizeof(*r)) != (int)sizeof(*r) || r->magic != SYNC_MAGIC || !r->tics) return;
    if (r->map != ce->st.map) { ce->jump = (uint8_t)r->map; ce->resting = 0; ce->rest = 1; in.load = true; return; }      // it had not reached the exit
    ce->load(r->state); ce->st.tics = r->tics; ce->st.chain = r->chain;
}
[[maybe_unused]] static void resync(void) {
    int32_t t = pose_tick() - (int32_t)in.count;                           // a report is never ahead: the largest difference is the true one
    if (t > in.shared) in.shared = t;
    sync_load();
    if (in.started && !in.asked && !in.load && !in.sync_at && ce->st.map_at != in.map_done) {      // a new level: also to be remembered
        in.map_done = ce->st.map_at; in.sync_at = ((int32_t)ce->st.map_at + in.shared + LEVEL_SYNC + 15) & ~15;
    }
    if (!in.sync_at || !in.started || in.asked) return;
    t = (int32_t)in.count + in.shared;
    ce->rest = in.load || t + SYNC_REST >= in.sync_at;                    // runs again if another twist has moved the copy
    if (t < in.sync_at) return;
    in.load = false;
    syncRecord_t* r = (syncRecord_t*)pg_borrow(sizeof(syncRecord_t));
    memset(r, 0, sizeof(*r));
    r->magic = SYNC_MAGIC; r->version = SYNC_VERSION; r->map = ce->st.map; r->map_at = ce->st.map_at; r->size = (uint16_t)sizeof(*r);
    r->count = in.count; r->hash = in.hash; r->x0 = in.x0; r->y0 = in.y0; r->fire = in.fire; r->away = in.away; r->field = pg.field; r->turn = pg.turn; r->opened = in.opened; r->swap = in.swap_late;
    for (int32_t i = 0; i < 4; i++) if (in.swap_at[i]) r->swap = (int8_t)(r->swap + in.swap[i]);
    for (uint32_t i = 0; i < SYNC_INPUTS && i < in.count; i++) r->ring[(in.count - 1 - i) % SYNC_INPUTS] = in.ring[(in.count - 1 - i) % INPUTS];
    if (ce->resting && CUBE_TICK(ce->st) + SYNC_INPUTS >= in.count && ce->save(r->state)) { r->tics = ce->st.tics; r->chain = ce->st.chain; }
    int w = OCT_save_write(r, 0, sizeof(*r)), a = OCT_save_sync(0, sizeof(*r));
    OCT_trace(-1, "COPY tick=%u map=%d tics=%u write=%d sync=%d at=%d late=%d\n", (unsigned)in.count, (int)ce->st.map, (unsigned)r->tics, w, a, (int)in.sync_at, (int)(t - in.sync_at));
    in.asked = a == OCT_SAVE_OK;
    if (!in.asked) { ce->rest = 0; in.sync_at = 0; }        // old firmware: the game goes on without
}
static void first_level(bool ok) {       // the level of the last copy, else the first
    syncRecord_t* r = (syncRecord_t*)pg_borrow(sizeof(syncRecord_t));
    in.boot = false;
    ok = ok && OCT_save_read(r, 0, SYNC_HEAD) == SYNC_HEAD && r->magic == SYNC_MAGIC && r->version == SYNC_VERSION && r->map >= 1 && r->map <= LEVELS;
    ce->first = ok ? (uint8_t)r->map : 1;
}
[[maybe_unused]] static void synced(int32_t result) {
    if (in.boot) { first_level(result == OCT_SAVE_OK); return; }
    syncRecord_t* r = (syncRecord_t*)pg_borrow(sizeof(syncRecord_t));
    bool ok = result == OCT_SAVE_OK && OCT_save_read(r, 0, sizeof(*r)) == (int)sizeof(*r) && r->magic == SYNC_MAGIC;
    OCT_trace(-1, "COPIED result=%d ok=%d tick=%u from=%u tics=%u own=%u\n", (int)result, (int)ok, (unsigned)in.count, (unsigned)(ok ? r->count : 0), (unsigned)(ok ? r->tics : 0), (unsigned)ce->st.tics);
    int32_t now = pose_tick();
    in.asked = in.opened = false; in.sync_at = 0; in.quiet = now + SYNC_LATE;
    memset(in.swap_at, 0, sizeof(in.swap_at)); in.swap_late = 0;
    if (!ok) { ce->rest = 0; if (++in.sync_fails < 4) in.sync_at = (now + 100 + 15) & ~15; return; }
    in.sync_fails = 0; in.started = true;
    if (r->swap) { in.swap_at[0] = now + SWAP_AFTER; in.swap[0] = r->swap; }
    in.shared += (int32_t)(in.count - r->count);
    in.count = r->count; in.hash = r->hash; in.x0 = r->x0; in.y0 = r->y0; in.fire = r->fire; in.away = r->away;
    for (uint32_t i = 0; i < SYNC_INPUTS && i < in.count; i++) in.ring[(in.count - 1 - i) % INPUTS] = r->ring[(in.count - 1 - i) % SYNC_INPUTS];
    pg.field = r->field; pg.turn = r->turn; pg_place();
    in.load = r->tics != 0;
    if (in.load) in.map_done = r->map_at;
    ce->rest = in.load;
    if (!in.load || r->opened) in.sync_at = (now + SYNC_AFTER + 15) & ~15;  // the leader was loading a level, or a layer was turning
    sync_load();
}

// ---- callbacks

OCT_CALLBACK void on_init() {
    clear_bss();
    static const cube_host_t host = {host_read, host_ticks, host_input, host_sound, host_idle, host_panic};
    memset(&ui, 0, sizeof(ui)); memset(&in, 0, sizeof(in)); memset(&snd, 0, sizeof(snd));
    ce = engine_open(&host);
    int32_t field = top_side();
    pg_init(ce ? ce->main : host_idle, field, up_turn(field));
    if (!ce) { fail("NO ENGINE"); return; }
    ce->demo_off = DEMO_OFF; ce->demo_size = SELFTEST ? DEMO_SIZE : 0;
    ce->want_qx = pg.qx; ce->want_qy = pg.qy;
    if (!SELFTEST) { in.boot = LEVELS > 1 && OCT_save_sync(0, SYNC_HEAD) == OCT_SAVE_OK; if (!in.boot) ce->first = 1; }
}
OCT_CALLBACK void on_tick() {
    ui.ticks++;
    if (!pg_stack_ok() && !pg.dead) fail("STACK");
    if (pg.dead) { if (ui.ticks % 40 == 0) show_error(); return; }
    if (pg_quads() != pg.quads) pg_place();                               // a twist while the system held the game: no callback
    play_sounds();
    if (!SELFTEST) play_music();
    if (TEST_LOG && ui.ticks % 40 == 0) OCT_trace(-1, "SIDE tick=%u qx=%d side=%d field=%d turn=%d\n", (unsigned)ui.ticks, (int)pg.qx, (int)pg.side, (int)pg.field, (int)pg.turn);
#if SELFTEST
    if (!ui.t0) {                        // counting starts with the game, not with its loading
        if (!ce->st.frames) return;
        ui.t0 = ui.ticks; ui.cal0 = OCT_calendar_time(); ui.late0 = ce->st.late; ui.pages0 = pg.faults; ui.frames0 = ce->st.frames; ui.redraws0 = pg.frames;
    }
    if (!ui.frozen && ui.ticks % 40 == 0) stats();
#else
    read_input();
    resync();
    ce->want_qx = pg.qx; ce->want_qy = pg.qy;
    for (int32_t i = 0; i < PG_TEXTS; i++) {
        int32_t u = up_turn(pg.text_plane[i]);
        if (u != ui.up[i]) { ui.up[i] = u; pg.spr[pg.reader[PG_LINKS + i]].DrawKey++; }
    }
    if (ui.ticks % 40 == 0) { ui.shown_fps = (int32_t)(ce->st.frames - (uint32_t)ui.fps_frames) / 2; ui.fps_frames = (int32_t)ce->st.frames; }
    if (ui.ticks % 4 == 0 && in.started && ce->st.ready) hud();
    if (!in.started && ce->first) choice();
    if (ce->st.mark_tics != ui.mark) {   // all modules must write the same hash for the same tic
        ui.mark = ce->st.mark_tics;
        OCT_trace(-1, "SYNC tic=%u chain=%08x frames=%u bad=%u\n", (unsigned)ui.mark, (unsigned)ce->st.mark_chain, (unsigned)ce->st.frames, (unsigned)(pg.missed + pg.badcal));
    }
#endif
}
OCT_CALLBACK void on_proc_draw(uint16_t* back, int idx, float x, float y, int angle, int vid, int reserved) {
    (void)x; (void)y; (void)angle; (void)vid; (void)reserved;
    if (idx <= 0 || idx >= PG_POOL || pg.spr[idx].Procedural != PROCEDURAL_CUSTOM) return;
    int32_t k = pg.spr[idx].Number;
    if (k >= PG_LINKS) draw_text(back, k - PG_LINKS);
    else if (pg_draw(back, k)) draw_picture(back);
}
OCT_CALLBACK void on_pretwisted(int32_t side) {
    if (TEST_LOG) OCT_trace(-1, "PRE count=%u side=%d\n", (unsigned)in.count, (int)side);
    (void)side; if (!in.asked && (int32_t)in.count + in.shared > in.quiet) in.opened = true;
}
OCT_CALLBACK void on_twisted(int32_t twid, uint32_t ms) {
    (void)twid; (void)ms; pg_place();
    if (SELFTEST) return;
    if (TEST_LOG) OCT_trace(-1, "TWI count=%u pose=%d shared=%d id=%d\n", (unsigned)in.count, (int)pose_tick(), (int)in.shared, (int)twid);
    in.opened = false;
    swap_weapon(twid);
    sync_after(SYNC_AFTER);
    if (ce) { ce->want_qx = pg.qx; ce->want_qy = pg.qy; }
}
OCT_CALLBACK void on_tap(int32_t tapid, int32_t count) {
    (void)tapid; (void)count;
    if (SELFTEST) return;
    if (!in.started) { choose_field(); in.started = true; snd.music0 = pose_tick() + SWAP_AFTER; snd.piece = -1; snd.track = ce->first ? ce->first - 1 : 0;
        if (in.sync_at) in.sync_at = (pose_tick() + SYNC_AFTER + 15) & ~15;     // of a twist before the start
        return; }        // before a module has loaded: it catches up
    in.fire = FIRE_TICKS;
    if (in.opened) { in.opened = false; if (!in.sync_at) sync_after(SYNC_AFTER); }
}
OCT_CALLBACK void on_save_synced(int32_t result) { if (!SELFTEST && ce && !pg.dead) synced(result); }
OCT_CALLBACK void on_shake(int32_t s) { (void)s; }
