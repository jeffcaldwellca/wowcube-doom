// SPDX-License-Identifier: GPL-2.0-or-later
// Plays a planned walk (tools/bot_plan.py) with the engine and writes it as a vanilla demo.
// usage: bot <image.bin> <plan.txt> <out.lmp> <map> <skill 1-5> <max tics> [seed [tilt]]
//        bot <image.bin> replay <run.txt> <map>     plays "forward turn tap" lines and prints the state of the game
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doomdef.h"
#include "doomstat.h"
#include "d_main.h"
#include "g_game.h"
#include "p_local.h"
#include "cube.h"
static uint8_t *image; static long size;
static void rd(uint32_t o, void *d, uint32_t n) { memcpy(d, image + o, n); }
static int32_t ticks(void) { return 0; }
static void idle(void) {}
static void panic(const char *m) { fprintf(stderr, "PANIC %s\n", m); exit(1); }
extern ticcmd_t *netcmds; extern boolean singletics;
void cube_boot(void); void cube_play_tic(const cube_input_t *in);
static cube_engine_t *ce;
extern int cube_help, cube_skill;                    // env BOT_HELP: the engine's help with taps and aim; env BOT_CLUMSY: degrees the hands are off
// Plays with the cube's own controls: tilt and taps at 20 Hz, doors by themselves. Writes "forward turn tap" per tick.
static int tilt_play(const char *out, int n, int *px, int *py, int max) {
    FILE *f = fopen(out, "w"); int range = 300 + rand() % 900, cone = 6 + rand() % 30, patience = 40 + rand() % 160, slow = 30 + rand() % 60, gap = 3 + rand() % 6; double clumsy = getenv("BOT_GAP") ? gap = atoi(getenv("BOT_GAP")) + rand() % 5, 0 : 0; clumsy = getenv("BOT_CLUMSY") ? atof(getenv("BOT_CLUMSY")) : 0; if (getenv("BOT_HELP")) cube_help = atoi(getenv("BOT_HELP"));
    int at = 0, tick = 0, fire = 0, stuck = 0, engaged = 0, last = -99, done = 0; double lx = 0, ly = 0; cube_input_t ring[2] = {{0}};
    cube_play_tic(NULL);
    for (; tick < max && !done; tick++) {
        if (getenv("BOT_GOD")) players[0].cheats |= CF_GODMODE;      // can the level be finished with the cube's controls?
        mobj_t *mo = players[0].mo; double x = mo->x / 65536., y = mo->y / 65536., ang = (uint32_t)mo->angle / 4294967296. * 2 * M_PI; int tap = 0, seen = 0;
        for (int k = at; k < n && k < at + 12; k++) if (hypot(px[k] - x, py[k] - y) < 28) at = k + 1;
        if (at >= n) at = n - 1;
        static double off; int look = at + 2 < n ? at + 2 : n - 1; double want = atan2(py[look] - y, px[look] - x);
        if (engaged < patience) for (int d = 0; d <= cone && !seen; d++) for (int s = -1; s <= 1; s += 2) {
            double a = ang + s * d * 3 * M_PI / 180; P_AimLineAttack(mo, (angle_t)(int64_t)(a / (2 * M_PI) * 4294967296.), range * FRACUNIT);
            if (linetarget) { want = a; seen = d < 3 ? 2 : 1; break; } }
        if (clumsy) { if (tick % 8 == 0) off = (rand() % 2001 - 1000) / 1000. * clumsy * M_PI / 180; want += off; }
        engaged = seen ? engaged + 1 : engaged > 0 ? engaged - 1 : 0;
        double e = remainder(want - ang, 2 * M_PI); int turn = (int)lrint(-e * 57.3 / 8.6 * 90); if (turn > 100) turn = 100; if (turn < -100) turn = -100;
        int fwd = fabs(e) > 0.9 ? 0 : fabs(e) > 0.35 ? slow : 100; if (seen) fwd = engaged % 40 < 12 ? -60 : 0;
        stuck = hypot(x - lx, y - ly) < 1.5 ? stuck + 1 : 0; lx = x; ly = y; if (stuck > 110) { at = at > 6 ? at - 6 : 0; stuck = 0; }
        if (seen == 2 && tick - last >= gap && tick > 1) { tap = 1; last = tick; fire = 3; }
        if (!tick) fwd = turn = tap = fire = 0;                               // the tick of the start tap is always neutral
        cube_input_t in = {(int8_t)fwd, (int8_t)turn, fire > 0, 0}; if (fire) fire--;
        fprintf(f, "%d %d %d\n", fwd, turn, tap);
        while ((int)CUBE_TICK(ce->st) == tick) { int was = ce->st.mark_tics; cube_play_tic(&in); if (ce->st.mark_tics != was) printf("SYNC tic=%u chain=%08x\n", ce->st.mark_tics, ce->st.mark_chain);
            if (gamestate != GS_LEVEL) done = 1; if (players[0].playerstate == PST_DEAD) done = 2; }
    }
    fclose(f); printf("%s: %d ticks, waypoint %d of %d, health %d, kills %d of %d\n", done == 1 ? "EXIT" : done ? "died" : "time", tick, at, n, players[0].health, players[0].killcount, totalkills); return 0; }
static int replay(const char *run) {
    FILE *f = fopen(run, "r"); int a, b, tap, tick = 0, fire = 0; if (!f) return 1;
    cube_play_tic(NULL);
    for (; fscanf(f, "%d %d %d", &a, &b, &tap) == 3; tick++) {
        if (tap) fire = 3;
        cube_input_t in = {(int8_t)a, (int8_t)b, fire > 0, 0}; if (fire) fire--;
        while ((int)CUBE_TICK(ce->st) == tick) { int was = ce->st.mark_tics; cube_play_tic(&in); if (ce->st.mark_tics != was) printf("SYNC tic=%u chain=%08x\n", ce->st.mark_tics, ce->st.mark_chain); }
    }
    fclose(f); printf("%d ticks, health %d, kills %d of %d\n", tick, players[0].health, players[0].killcount, totalkills); return 0; }
static int32_t no_sound(uint32_t t, int32_t id, int32_t v, int32_t s) { return 0; }
int main(int c, char **v) {
    FILE *f = fopen(v[1], "rb"); fseek(f, 0, 2); size = ftell(f); rewind(f); image = malloc(size + 64); fread(image, 1, size, f); fclose(f);
    if (!strcmp(v[2], "replay")) {
        cube_host_t h = {.read = rd, .ticks = ticks, .sound = no_sound, .idle = idle, .panic = panic}; ce = cube_engine(&h); cube_boot(); singletics = true; ce->first = atoi(v[4]); return replay(v[3]); }
    static int px[20000], py[20000]; int n = 0; f = fopen(v[2], "r"); while (n < 20000 && fscanf(f, "%d %d", &px[n], &py[n]) == 2) n++; fclose(f);
    int map = atoi(v[4]), skill = atoi(v[5]) - 1, max = atoi(v[6]); srand(c > 7 ? atoi(v[7]) : 1); cube_skill = getenv("BOT_SKILL") ? atoi(getenv("BOT_SKILL")) - 1 : cube_skill; for (int i = 0; i < 9; i++) rand();
    int patience = 40 + rand() % 140, range = 300 + rand() % 900, cone = 8 + rand() % 28, swing = 8 + rand() % 24, back = rand() % 50 - 30;
    cube_host_t h = {.read = rd, .ticks = ticks, .sound = no_sound, .idle = idle, .panic = panic}; ce = cube_engine(&h); cube_boot(); singletics = true;
    ce->first = map;
    if (c > 8) return tilt_play(v[3], n, px, py, max);
    f = fopen(v[3], "wb"); uint8_t hd[13] = {109, skill, 1, map, 0, 0, 0, 0, 0, 1, 0, 0, 0}; fwrite(hd, 1, 13, f);
    G_InitNew(skill, 1, map);
    int at = 0, stuck = 0, used = -99, t, engaged = 0, kills0 = 0; double lx = 0, ly = 0;
    for (t = 0; t < max && gamestate == GS_LEVEL; t++) {
        mobj_t *mo = players[0].mo; ticcmd_t cmd; memset(&cmd, 0, sizeof(cmd));
        if (mo && t > 1 && players[0].playerstate == PST_LIVE) {
            double x = mo->x / 65536., y = mo->y / 65536., ang = (uint32_t)mo->angle / 4294967296. * 2 * M_PI;
            for (int k = at; k < n && k < at + 12; k++) if (hypot(px[k] - x, py[k] - y) < 28) at = k + 1;
            if (at >= n) at = n - 1;
            int look = at + 3 < n ? at + 3 : n - 1; double want = atan2(py[look] - y, px[look] - x); int fire = 0;
            // a monster in reach within 60 degrees: turn to it and shoot
            if (engaged < patience) for (int d = 0; d <= cone && !fire; d++) for (int s = -1; s <= 1; s += 2) {
                double a = ang + s * d * 5 * M_PI / 180; P_AimLineAttack(mo, (angle_t)(int64_t)(a / (2 * M_PI) * 4294967296.), range * FRACUNIT);
                if (linetarget) { want = a; fire = 1; break; } }
            engaged = fire ? engaged + 1 : engaged > 0 && t % 3 == 0 ? engaged - 1 : engaged;
            double turn = remainder(want - ang, 2 * M_PI), lim = 0.14; if (turn > lim) turn = lim; if (turn < -lim) turn = -lim;
            cmd.angleturn = (short)((int)lrint(turn / (2 * M_PI) * 256) * 256);
            double off = remainder(atan2(py[at] - y, px[at] - x) - ang, 2 * M_PI);
            cmd.forwardmove = (signed char)lrint(40 * cos(off)); cmd.sidemove = (signed char)lrint(-36 * sin(off));
            if (fire) { cmd.buttons |= BT_ATTACK; if (engaged > 6) { cmd.forwardmove = back; cmd.sidemove = (t / swing & 1) ? 36 : -36; } }
            stuck = hypot(x - lx, y - ly) < 1.5 ? stuck + 1 : 0; lx = x; ly = y;
            if (stuck > 4 && t - used > 90 && !fire) { cmd.buttons |= BT_USE; used = t; }
            if (stuck > 200) { at = at > 6 ? at - 6 : 0; stuck = 5; }
        }
        uint8_t q[4] = {(uint8_t)cmd.forwardmove, (uint8_t)cmd.sidemove, (uint8_t)(cmd.angleturn >> 8), cmd.buttons}; fwrite(q, 1, 4, f);
        netcmds = &cmd; G_Ticker(); gametic++;
        if (t % 350 == 0 && players[0].mo) printf("tic %d at %d/%d pos %d %d health %d kills %d\n", t, at, n, players[0].mo->x >> 16, players[0].mo->y >> 16, players[0].health, players[0].killcount);
        if (players[0].playerstate == PST_DEAD) { printf("died\n"); break; }
        if (gameaction == ga_completed) { printf("exit reached\n"); break; }
    }
    fputc(0x80, f); fclose(f); printf("%d tics, waypoint %d of %d, health %d, kills %d of %d\n", t, at, n, players[0].health, players[0].killcount, totalkills); return 0; }
