// SPDX-License-Identifier: GPL-2.0-or-later
// The platform of DMC100-Doom on a WOWCube module: game image, picture, clock, start-up, main loop.
// Replaces platform/, port/data/{img,extents,fat*}.c, port/game and the overlays: all code is resident.
#include <stdarg.h>
#include <string.h>

#include "doomdef.h"
#include "doomstat.h"
#include "d_loop.h"
#include "d_main.h"
#include "f_finale.h"
#include "g_game.h"
#include "hu_stuff.h"
#include "i_sound.h"
#include "i_system.h"
#include "i_timer.h"
#include "i_video.h"
#include "m_menu.h"
#include "m_random.h"
#include "p_local.h"
#include "p_setup.h"
#include "r_main.h"
#include "s_sound.h"
#include "st_stuff.h"
#include "v_video.h"
#include "wi_stuff.h"
#include "z_zone.h"

#include "cache.h"
#include "dmc_fw.h"
#include "fe.h"
#include "fetch.h"
#include "img.h"
#include "lcd.h"
#include "nor.h"
#include "ovl.h"
#include "pad.h"
#include "r_strip.h"
#include "rec.h"

#include "cube.h"

#ifndef __arm__
#include <stdlib.h>
#endif
extern boolean secretexit;
static cube_host_t host;
cube_engine_t cube_ce;
#define ce cube_ce
static int qx, qy;                      // quarter being drawn
#define cube_read host.read
#define cube_st ce.st
static __attribute__((noreturn)) void cube_panic(const char *msg)
{
    host.panic(msg);
    for (;;)
        ;
}

// ---- game image

img_dir_t img;

int img_init(void)
{
    dmc_header_t h;
    uint32_t seen = 0;
    memset(&img, 0, sizeof(img));
    cube_read(0, &h, sizeof(h));
    if (memcmp(h.magic, DMC_MAGIC, 8) || h.fmt_major != DMC_FMT_MAJOR)
        return IMG_E_HEADER;
    img.size = img.split = h.image_size;
    img.header_crc = h.header_crc;
    img.nmaps = h.nmaps;
    img.nsect = h.nsect;
    for (unsigned k = 0; k < h.nsect; k++) {
        dmc_sect_t s;
        cube_read(DMC_SECT_TABLE_OFF + 16 * k, &s, sizeof(s));
        if (s.id && s.id < DMC_SECT_MAX && s.off <= img.size && s.size <= img.size - s.off) {
            img.sect[s.id].off = s.off;
            img.sect[s.id].size = s.size;
            img.sect[s.id].flags = s.flags;
            seen |= 1u << s.id;
        }
    }
    return seen == (1u << DMC_SECT_MAX) - 2 ? IMG_OK : IMG_E_HEADER;
}

void img_read(uint32_t loff, void *dst, uint32_t n)
{
    if (loff > img.size || n > img.size - loff)
        dmc_fatal("image read out of range");
    cube_read(loff, dst, n);
}

int img_read_async(uint32_t loff, void *dst, uint32_t n, int prio)
{
    (void)prio;
    img_read(loff, dst, n);
    return 0;
}

void img_mapent(int k, dmc_mapent_t *e)
{
    img_read(DMC_MAP_TABLE_OFF + 32u * (unsigned)k, e, sizeof(*e));
}

bool nor_done(int ticket) { (void)ticket; return true; }
void nor_wait(int ticket) { (void)ticket; }
void nor_wait_all(void) {}
int nor_col_start(uint32_t a, void *dst, uint32_t n) { img_read(a, dst, n); return 0; }
void nor_col_wait(void) {}
uint32_t img_phys_run(uint32_t loff, uint32_t *run) { *run = img.size - loff; return loff; }

int dmc_demo_open(const char *name, uint32_t *size)
{
    (void)name;
    *size = ce.demo_size;
    return ce.demo_size ? 0 : -1;
}

void dmc_demo_read(uint32_t off, void *dst, uint32_t n) { cube_read(ce.demo_off + off, dst, n); }

// ---- picture: the 320x240 screen of the meter shrunk to 240x240 over one face, a quarter per module

uint16_t pump_lut[256];
static struct { int x, y0, h, dbl; } pw;

void pump_begin(int x0, int x1, int y0, int y1, int flags)
{
    (void)x1;
    pw.x = x0;
    pw.y0 = y0;
    pw.h = y1 - y0 + 1;
    pw.dbl = flags & PUMP_DOUBLE;
}

void pump_submit(const uint8_t *cols, int ncols)
{
    int top = qy * CUBE_FB, a = pw.y0 > top ? pw.y0 : top;
    int b = pw.y0 + pw.h < top + CUBE_FB ? pw.y0 + pw.h : top + CUBE_FB;
    for (int i = 0; i < ncols; i++, cols += pw.h) {
        int w = pw.dbl ? 2 : 1, x0 = pw.x * 3 / 4, x1 = (pw.x + w) * 3 / 4;
        pw.x += w;
        x0 -= qx * CUBE_FB;
        x1 -= qx * CUBE_FB;
        if (x0 < 0)
            x0 = 0;
        if (x1 > CUBE_FB)
            x1 = CUBE_FB;
        if (a >= b)
            continue;
        const uint8_t *s = cols + (a - pw.y0);
        for (; x0 < x1; x0++) {
            uint8_t *d = ce.fb + (a - top) * CUBE_FB + x0;
            const uint8_t *p = s;
            for (int y = a; y < b; y++, d += CUBE_FB)
                *d = *p++;
        }
    }
}

void pump_sync(int max) { (void)max; }
void pump_end(void) {}

// Logical view columns (0..159) this module shows, for the BSP walk and the strip loop
int r_half(int hi) { return (qx + hi) * 80; }

int r_noband(void) { return !qy; }

// ---- system interface of the engine

byte *I_VideoBuffer;
void I_InitGraphics(void) {}
void I_StartFrame(void) {}
void I_StartTic(void) {}
void I_UpdateNoBlit(void) {}
void I_FinishUpdate(void) {}
void I_SetPalette(int palette)
{
    R_PaletteChanged();
    pal_read(palette, pump_lut);
}
int I_GetTimeMS(void) { return host.ticks() * 50; }
int I_GetTime(void) { return host.ticks() * 7 / 4; }
void I_Sleep(int ms) { (void)ms; host.idle(); }
void I_InitTimer(void) {}
void I_WaitVBL(int count) { (void)count; }
void I_Error(char *error, ...) { cube_panic(error); }
void dmc_fatal(const char *msg) { cube_panic(msg); }
void plat_panic(const char *msg) { cube_panic(msg); }
void I_Quit(void) { cube_panic("quit"); }
void I_Tactile(int on, int off, int total) { (void)on; (void)off; (void)total; }

void I_InitSound(boolean use_sfx_prefix) { (void)use_sfx_prefix; }
void I_UpdateSound(void) {}
int I_GetSfxLumpNum(sfxinfo_t *sfx) { (void)sfx; return 0; }
static uint32_t snd_end[4];             // game tic at which the sound of a channel is over
int I_StartSound(sfxinfo_t *sfx, int channel, int vol, int sep)
{
    if (sfx == &S_sfx[sfx_pistol] && players[consoleplayer].readyweapon == wp_chaingun)
        sfx = &S_sfx[sfx_chgun];       // the engine uses the pistol's sound for both: too long for 8.75 shots a second
    int32_t n = host.sound(CUBE_TICK(ce.st), (int32_t)(sfx - S_sfx), vol, sep);
    snd_end[channel] = ce.st.tics + (uint32_t)n * 7 / 4;
    return n ? channel : -1;
}
void I_StopSound(int handle) { snd_end[handle] = 0; }   // the cube cannot: the sound plays on
boolean I_SoundIsPlaying(int handle) { return handle >= 0 && ce.st.tics < snd_end[handle]; }
void I_UpdateSoundParams(int handle, int vol, int sep) { (void)handle; (void)vol; (void)sep; }

static uint8_t pool[12 * sizeof(void *)] __attribute__((aligned(4)));   // the sound channels of S_Init
static uint32_t pool_used;
void Z_Init(void) {}
void Z_FreeTags(int lowtag, int hightag) { (void)lowtag; (void)hightag; }
void Z_CheckHeap(void) {}
void *Z_Malloc(int size, int tag, void *user)
{
    uint32_t n = ((uint32_t)size + 3u) & ~3u;
    (void)tag;
    (void)user;
    if (n > sizeof(pool) - pool_used)
        cube_panic("Z_Malloc");
    void *p = pool + pool_used;
    pool_used += n;
    return p;
}

// ---- front end: not in this build (menu, intermission, finale, saves, automap)

fe_state_t fe;
dmc_set_t dmc_set;
int dmc_render = 1;
volatile pad_t dmc_pad;
boolean menuactive, inhelpscreens, messageNeedsInput, automapactive;
int messageToPrint, showMessages = 1, detailLevel = 1, screenblocks = 10;
ticscratch_t dmc_tic __attribute__((aligned(8)));
int II_PadAxis(int v, int max) { (void)max; return v; }
void M_Init(void) {}
void M_Ticker(void) {}
boolean M_Responder(event_t *ev) { (void)ev; return false; }
void M_StartControlPanel(void) {}
void M_Drawer(void) {}
boolean AM_Responder(event_t *ev) { (void)ev; return false; }
void AM_Ticker(void) {}
void AM_Drawer(void) {}
void AM_Stop(void) {}
void WI_Start(wbstartstruct_t *wb) { (void)wb; }
void WI_Ticker(void) {}
void WI_Drawer(void) {}
void WI_End(void) {}
void F_StartFinale(void) { gameaction = ga_nothing; gamestate = GS_FINALE; }
boolean F_Responder(event_t *ev) { (void)ev; return false; }
void F_Ticker(void) {}
void F_Drawer(void) {}
void G_DoSaveGame(void) {}
void G_DoLoadGame(void) {}
void ovl_invalidate(void) {}
void fe_page(void) {}
void fe_frame(int view)
{
    if (view)
        fe.flags |= FE_VIEW;
    else
        fe.flags &= ~FE_VIEW;
}

// ---- memory of a level

static uint8_t rc_mem[RC_BYTES] __attribute__((aligned(4)));
static uint8_t flat_mem[4][DMC_FLAT_SIZE] __attribute__((aligned(4)));
#ifndef CUBE_SKILL                      // of map m: buildengine.py -D 'CUBE_SKILL(m)=...'
#define CUBE_SKILL(m) sk_easy
#endif
#if CUBE_ARENA > 60000                  // on the Mac, for tools/bot.c
int cube_skill = -1;
#define SKILL(m) (cube_skill >= 0 ? cube_skill : CUBE_SKILL(m))
#else
#define SKILL(m) CUBE_SKILL(m)
#endif
uint8_t cube_arena[CUBE_ARENA] __attribute__((aligned(16)));

void dmc_place_caches(void)
{
    R_FrameSetup();
    if (M.plan.arena_bytes > CUBE_ARENA)
        cube_panic("level arena");
    rc_place(rc_mem);
    flat_place(flat_mem);
}

// ---- main loop

extern boolean advancedemo;
extern ticcmd_t *netcmds;
extern int prndindex;
void D_Display(void);

// Game state of a tic: player and random index, FNV-1a by words (tools/hostbuild.sh computes the same)
static void chain(void)
{
    const mobj_t *mo = players[0].mo;
    uint32_t h = cube_st.chain, v[6];
    if (!mo)
        return;
    v[0] = (uint32_t)mo->x;
    v[1] = (uint32_t)mo->y;
    v[2] = (uint32_t)mo->z;
    v[3] = (uint32_t)mo->angle;
    v[4] = (uint32_t)players[0].health;
    v[5] = (uint32_t)prndindex;
    for (int i = 0; i < 6; i++)
        h = (h ^ v[i]) * 16777619u;
    cube_st.chain = h;
}

static int run_tic(void)
{
    ticcmd_t cmd;
    memset(&cmd, 0, sizeof(cmd));
    netcmds = &cmd;
    G_Ticker();
    if (!demoplayback)
        return 0;
    chain();
    cube_st.tics++;
    gametic++;
    return 1;
}

#define TICS_PER_FRAME 5   // most tics between two frames, then the game slows down instead

// The quarter to show changes with a twist, between two frames
static void quarter(void)
{
    if (ce.want_qx < 0)
        return;
    if (ce.want_qx == qx && ce.want_qy == qy)
        return;
    qx = ce.want_qx;
    qy = ce.want_qy;
    memset(ce.fb, 0, sizeof(ce.fb));
    R_PaletteChanged();                // the whole band again
}

void cube_boot(void)
{
    if (img_init() != IMG_OK)
        cube_panic("no game data");
    rc_place(rc_mem);
    flat_place(NULL);
    flat_set_slots(0);
    V_Init();
    S_Init(sfxVolume * 8);
    D_CheckNetGame();
    HU_Init();
    ST_Init();
    R_Init();
    P_Init();
    R_ExecuteSetViewSize();
}

// ---- playing: the input of the cube becomes ticcmds

static int use_hit;

static boolean PIT_AutoUse(intercept_t *in)
{
    line_t l;
    P_GetLine(in->d.line, &l);
    P_LineOpening(&l);
    if (!l.special)
        return openrange > 0;
    if (P_PointOnLineSide(players[0].mo->x, players[0].mo->y, &l) == 1)
        return false;
    switch (l.special) {
    case 1: case 26: case 27: case 28: case 31: case 32: case 33: case 34: case 117: case 118: {
        // a door: using one that opens or stands open would close it
        int m = P_SecMover(P_LineBackSector(in->d.line));
        if (m != NOMOVER)
            use_hit = movers[m].door.kind == MV_DOOR && movers[m].door.direction == -1;
        else
            use_hit = openrange < 56 * FRACUNIT;
        break;
    }
    case 7: case 9: case 11: case 14: case 15: case 18: case 20: case 21: case 23: case 29: case 41: case 42: case 43:
    case 45: case 49: case 50: case 51: case 55: case 60: case 61: case 62: case 63: case 64: case 65: case 66: case 67:
    case 68: case 69: case 70: case 71: case 99: case 101: case 102: case 103: case 111: case 112: case 113: case 114:
    case 115: case 116: case 122: case 123: case 127: case 131: case 132: case 133: case 134: case 135: case 136: case 137:
    case 138: case 139: case 140:
        use_hit = 1;                   // a switch
    }
    return false;
}

uint32_t cube_used;                    // tic of the last automatic use
int32_t cube_trig;                     // low byte: tics the trigger is still held for a tap; 256: the tap goes on
#define TRIG_TICS 16                   // how long a tap waits: the pistol looks at the trigger every 14 tics
#ifdef __arm__
#define HELP(bit) 1
#else
int cube_help = 3;                     // tests: 1 taps wait, 2 aim
#define HELP(bit) (cube_help & (bit))
#endif

static int shot_begins(void)           // the last tic pulled the trigger; the bullet leaves 3-4 tics later
{
    const player_t *p = &players[0];
    const pspdef_t *w = &p->psprites[ps_weapon];
    const state_t *s = &dmc_states[weaponinfo[p->readyweapon].atkstate];
    return w->state == s && w->tics == s->tics;
}

// A tap made while the weapon is still busy waits: the engine looks at the trigger only between two shots.
static int trigger(int fire)
{
    int left = cube_trig & 255;
    if (!HELP(1))
        return fire;
    if (left && shot_begins())
        left = 0;                      // it has fired
    else if (left)
        left--;
    if (fire && !(cube_trig & 256))
        left = TRIG_TICS;
    cube_trig = left | (fire ? 256 : 0);
    return fire || left > 0;
}

// Tilting aims roughly. When a shot begins that would miss, the player turns to the nearest target within 7 degrees.
static int aim(void)
{
    static const int8_t at[] = {0, 1, -1, 2, -2};
    const player_t *p = &players[0];
    if (!HELP(2) || !p->mo || p->readyweapon == wp_fist || p->readyweapon == wp_chainsaw)
        return 0;
    if (!shot_begins())
        return 0;
    for (unsigned i = 0; i < sizeof(at); i++) {
        P_AimLineAttack(p->mo, p->mo->angle + (angle_t)(at[i] * 640) * 65536u, 16 * 64 * FRACUNIT);
        if (linetarget)
            return at[i] * 640;
    }
    return 0;
}

// The next (step 1) or previous (-1) weapon the player has and can fire. The chainsaw takes the place of the bare fists
// as in the original, but with a berserk pack both are there.
static void swap(int step)
{
    static const uint8_t order[] = {wp_fist, wp_chainsaw, wp_pistol, wp_shotgun, wp_chaingun, wp_missile, wp_plasma, wp_bfg};
    const int n = sizeof(order);
    player_t *p = &players[0];
    weapontype_t was = p->pendingweapon != wp_nochange ? p->pendingweapon : p->readyweapon;
    int i = 0;
    while (i < n - 1 && order[i] != was)
        i++;
    for (int k = 1; k < n; k++) {
        weapontype_t w = order[(i + n + step * k) % n];
        ammotype_t a = weaponinfo[w].ammo;
        if (!p->weaponowned[w] || (a != am_noammo && !p->ammo[a]))
            continue;
        if (w == wp_fist && p->weaponowned[wp_chainsaw] && !p->powers[pw_strength])
            continue;
        p->pendingweapon = w == p->readyweapon ? wp_nochange : w;
        S_StartSound(p->mo, sfx_wpnup);
        return;
    }
}

// The ticcmd of game tic t. Doors and switches in front of the player are used on their own, once a second.
void cube_cmd(const cube_input_t *in, uint32_t t, ticcmd_t *cmd)
{
    memset(cmd, 0, sizeof(*cmd));
    if (!in)
        return;
    cmd->forwardmove = (signed char)(in->forward / 2);
    cmd->angleturn = (short)(-in->turn * 9);
    if (players[0].playerstate == PST_DEAD) {
        // begin the level again, but not with a tap that was meant as a shot: first the view sinks to the floor (1 s)
        if (in->fire && (!HELP(1) || players[0].viewheight <= 6 * FRACUNIT))
            cmd->buttons = BT_USE;
        cube_trig = 256;
        return;
    }
    if (in->swap && (t < 2 || (t - 1) * 4 / 7 != (t - 2) * 4 / 7))   // once: a tick is one or two tics
        for (int k = in->swap < 0 ? -in->swap : in->swap; k; k--)
            swap(in->swap < 0 ? -1 : 1);
    if (trigger(in->fire))
        cmd->buttons |= BT_ATTACK;
    cmd->angleturn += (short)aim();
    if (t < cube_used)
        cube_used = 0;
    if (gamestate == GS_LEVEL && players[0].mo && t % 4 == 0 && t - cube_used >= 36) {
        const mobj_t *mo = players[0].mo;
        int a = mo->angle >> ANGLETOFINESHIFT;
        use_hit = 0;
        P_PathTraverse(mo->x, mo->y, mo->x + (USERANGE >> FRACBITS) * finecosine(a), mo->y + (USERANGE >> FRACBITS) * finesine(a),
                       PT_ADDLINES, PIT_AutoUse);
        if (use_hit) {
            cmd->buttons |= BT_USE;
            cube_used = t;
        }
    }
}

static void status(void)
{
    const player_t *p = &players[0];
    ammotype_t a = weaponinfo[p->readyweapon].ammo;
    ce.st.health = (int16_t)p->health;
    ce.st.armor = (int16_t)p->armorpoints;
    ce.st.ammo = a == am_noammo ? -1 : (int16_t)p->ammo[a];
    ce.st.kills = (int16_t)p->killcount;
    ce.st.total = (int16_t)totalkills;
    ce.st.dead = p->playerstate == PST_DEAD;
    ce.st.weapon = (uint8_t)(p->pendingweapon != wp_nochange ? p->pendingweapon : p->readyweapon);
}

// One game tic of a played game. All modules run every tic with the same input: that keeps their games equal.
void cube_play_tic(const cube_input_t *in)
{
    ticcmd_t cmd;
    if (!ce.st.tics) {
        ce.st.chain = 2166136261u;
        gametic = 0;
        cube_used = 0;
        cube_trig = 0;
        ce.st.skip = ce.st.map_at = 0;
        ce.st.map = ce.first ? ce.first : 1;
        G_DeferedInitNew(SKILL(ce.st.map), 1, ce.st.map);
    } else if (gamestate != GS_LEVEL) {           // an exit: the next level, or a new game after the last one
        bool more = gamestate == GS_INTERMISSION && (secretexit ? M.secret_next : M.next) != DMC_NEXT_NOT_IN_PACK;
        ce.st.map_at = CUBE_TICK(ce.st);
        ce.st.skip += PAUSE_LEVEL;
        ce.st.map = more ? (uint8_t)(wminfo.next + 1) : 1;
        if (more) {
            gameskill = SKILL(ce.st.map);
            G_WorldDone();
        } else
            G_DeferedInitNew(SKILL(1), 1, 1);
    } else if (players[0].playerstate == PST_REBORN)
        ce.st.skip += PAUSE_RETRY;
#ifndef __arm__                          // tests: an exit after so many tics in a level
    static int exit_at = -1;
    if (exit_at < 0)
        exit_at = getenv("CUBE_EXIT_AT") ? atoi(getenv("CUBE_EXIT_AT")) : 0;
    if (exit_at && leveltime == exit_at && gamestate == GS_LEVEL && gameaction == ga_nothing)
        G_ExitLevel();
#endif
    cube_cmd(in, ce.st.tics, &cmd);
    netcmds = &cmd;
    G_Ticker();
    gametic++;
    ce.st.tics++;
    chain();
    if (ce.st.tics % 350 == 0) {
        ce.st.mark_chain = ce.st.chain;
        ce.st.mark_tics = ce.st.tics;
    }
    status();
}

uint32_t cube_state_save(uint8_t *b);
void cube_state_load(const uint8_t *b);

static void play_live(void)
{
    while (!ce.first)
        host.idle();
    cube_play_tic(NULL);
    for (;;) {
        const cube_input_t *in;
        int n = 0;
        if (ce.st.tics == 1 && ce.first && ce.first != ce.st.map) {
            ce.st.tics = 0;
            cube_play_tic(NULL);
            ce.st.ready = 0;
        }
        for (; ce.rest; host.idle()) {
            if (ce.jump) {
                G_InitNew(SKILL(ce.jump), 1, ce.jump);
                ce.st.map = ce.jump;
                ce.st.ready = 0;           // show it, although no tic may be due
                ce.jump = 0;
            }
            ce.resting = 1;
        }
        ce.resting = 0;
        // tic t needs the input of tick CUBE_TICK. Far behind (a level was loaded): catch up before the next frame
        while ((in = host.input(CUBE_TICK(ce.st))) && (n < TICS_PER_FRAME || host.input(CUBE_TICK(ce.st) + 6))) {
            cube_play_tic(in);
            n++;
        }
        if (n && players[consoleplayer].mo)
            S_UpdateSounds(players[consoleplayer].mo);
        if (ce.want_qx >= 0 && (n || !ce.st.ready || ce.want_qx != qx || ce.want_qy != qy)) {
            quarter();
            D_Display();
            ce.st.frames++;
        } else if (!n)
            host.idle();
        ce.st.ready = 1;
    }
}

static void cube_main(void)
{
    cube_boot();
    if (!ce.demo_size)
        play_live();
    singletics = true;
    for (;;) {
        cube_st.chain = 2166136261u;
        gametic = 0;
        advancedemo = false;
        G_DeferedPlayDemo("DEMO2.LMP");
        if (!run_tic())
            cube_panic("demo");
        int32_t t0 = host.ticks();     // game time 0
        for (;;) {
            int32_t due = (host.ticks() - t0) * 7 / 4 + 1;
            if (gametic >= due) {
                host.idle();
                continue;
            }
            int n = 0, on = 1;
            while (gametic < due && n < TICS_PER_FRAME && (on = run_tic()))
                n++;
            if (!on)
                break;
            if (gametic < due) {       // behind: the game runs slower
                int32_t late = (due - gametic) * 4 / 7;
                cube_st.late += (uint32_t)late * 7 / 4;
                t0 += late;
            }
            S_UpdateSounds(players[consoleplayer].mo);
            quarter();
            D_Display();
            cube_st.frames++;
        }
        if (!cube_st.demos++) {
            cube_st.done_tics = (uint32_t)gametic;
            cube_st.done_chain = cube_st.chain;
        }
        advancedemo = false;
    }
}

cube_engine_t *cube_engine(const cube_host_t *h)
{
    host = *h;
    ce.lut = pump_lut;
    ce.main = cube_main;
    ce.save = cube_state_save;
    ce.load = cube_state_load;
    return &ce;
}

#ifndef __arm__                        // D_DoomMain, which the cube's linker drops
int myargc;
char **myargv;
int M_CheckParm(char *s) { (void)s; return 0; }
int M_CheckParmWithArgs(char *s, int n) { (void)s; (void)n; return 0; }
#endif
