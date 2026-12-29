// SPDX-License-Identifier: GPL-2.0-or-later
// See usecheck.py. usage: usecheck <image.bin> <lines: map line special x1 y1 x2 y2>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "doomdef.h"
#include "doomstat.h"
#include "d_main.h"
#include "g_game.h"
#include "p_local.h"
#include "things.h"
#include "p_spec.h"
#include "cube.h"
static uint8_t *image; static long size;
static void rd(uint32_t o, void *d, uint32_t n) { memcpy(d, image + o, n); }
static int32_t ticks(void) { return 0; }
static void idle(void) {}
static void panic(const char *m) { fprintf(stderr, "PANIC %s\n", m); exit(1); }
static int32_t no_sound(uint32_t t, int32_t id, int32_t v, int32_t s) { return 0; }
extern int cube_skill;
void cube_boot(void); void cube_play_tic(const cube_input_t *in);
static int active(void) { int n = 0; for (int k = 0; k < numsectors; k++) n += P_SecMover(k) != NOMOVER; return n; }
int main(int c, char **v)
{
    FILE *f = fopen(v[1], "rb"); fseek(f, 0, 2); size = ftell(f); rewind(f); image = malloc(size + 64); fread(image, 1, size, f); fclose(f);
    cube_host_t h = {.read = rd, .ticks = ticks, .sound = no_sound, .idle = idle, .panic = panic}; cube_engine_t *ce = cube_engine(&h); cube_boot(); singletics = true; cube_skill = 1;
    int map, line, sp, x1, y1, x2, y2, all[10] = {0}, ok[10] = {0}, room[10] = {0}, bad = 0; f = fopen(v[2], "r");
    while (fscanf(f, "%d %d %d %d %d %d %d", &map, &line, &sp, &x1, &y1, &x2, &y2) == 7) {
        double ln = hypot(x2 - x1, y2 - y1), nx = (y2 - y1) / ln, ny = -(x2 - x1) / ln; int done = 0, placed = 0;
        for (int k = 0; k < 9 && !done; k++) {
            double t = (double[]){.5, .3, .7}[k % 3], d = (double[]){20, 30, 44}[k / 3]; cube_input_t in = {0};
            ce->st.tics = 0; ce->first = map; cube_play_tic(NULL); mobj_t *mo = players[0].mo; for (int q = 0; q < NUMCARDS; q++) players[0].cards[q] = true; players[0].cheats |= CF_GODMODE;
            if (!P_TeleportMove(mo, (fixed_t)((x1 + (x2 - x1) * t + nx * d) * 65536), (fixed_t)((y1 + (y2 - y1) * t + ny * d) * 65536))) continue;
            mo = players[0].mo; P_CheckPosition(mo, mo->x, mo->y); mo->z = tmfloorz; mo->angle = (angle_t)(int64_t)((getenv("AWAY") ? atan2(ny, nx) : atan2(-ny, -nx)) / (2 * M_PI) * 4294967296.); if (tmceilingz - tmfloorz < 56 * FRACUNIT) continue;
            placed = 1; int was = active();
            for (int i = 0; i < 60 && !done; i++) { cube_play_tic(&in); done = gamestate != GS_LEVEL || active() > was; }
        }
        all[map]++; ok[map] += done; room[map] += !placed; if (!done) { bad++; printf("E1M%d line %d special %d at %d,%d: %s\n", map, line, sp, x1, y1, placed ? "DOES NOT WORK" : "no room for a player"); }
    }
    for (int m = 1; m < 10; m++) if (all[m]) printf("E1M%d: %d of %d work%s", m, ok[m], all[m], m < 9 ? ", " : "\n"); return bad != 0;
}
