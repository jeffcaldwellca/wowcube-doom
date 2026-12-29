// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Artur Bieniek (the state of a level: port/game/g_save.c of DMC100-Doom)
//
// The whole game state between two tics as one block of bytes, to copy it from one module to the others.
#include <stddef.h>
#include <string.h>

#include "doomdef.h"
#include "doomstat.h"
#include "d_loop.h"
#include "d_main.h"
#include "g_game.h"
#include "p_local.h"
#include "p_mapdata.h"

#include "dmc_fw.h"
#include "img.h"
#include "r_strip.h"
#include "things.h"

#include "cube.h"

extern int prndindex, rndindex;
extern unsigned short seg1, seg2, seg2tail;
extern unsigned o_moverused;
extern gamestate_t oldgamestate;
extern boolean onground;
extern uint32_t cube_used;
extern int32_t cube_trig;
extern cube_engine_t cube_ce;

// the player record first
#define VARS(X)                                                                                                  \
    X(players[0]) X(leveltime) X(prndindex) X(rndindex) X(usergame) X(o_pool) X(o_ndrops) X(o_r0) X(o_cursor)    \
    X(seg1) X(seg2) X(seg2tail) X(o_moverused) X(numlights) X(onground) X(gamestate) X(oldgamestate)             \
    X(gameaction) X(gametic) X(cube_used) X(cube_trig)                                                            \
    X(cube_ce.st.map) X(cube_ce.st.map_at) X(cube_ce.st.skip)
#define VAR(v) {&(v), sizeof(v)},
#define SIZE(v) +sizeof(v)
static const struct { void *p; unsigned n; } vars[] = {VARS(VAR)};
#define VARS_BYTES ((0 VARS(SIZE) + 7) & ~7u)
#ifdef __arm__
_Static_assert(VARS_BYTES + CUBE_ARENA <= CUBE_STATE, "CUBE_STATE");
#endif

static uintptr_t ref(mobj_t *mo) { return !mo ? H_NONE : mo == O_DETACHED ? H_DANGLE : H_OBJ(O_PAGEIDX(mo)); }
static mobj_t *deref(uintptr_t h) { return h == H_NONE ? NULL : h == H_DANGLE ? O_DETACHED : O_PAGE(H_IDX(h)); }

uint32_t cube_state_save(uint8_t *b)
{
    player_t *p = (player_t *)(void *)b;
    uint8_t *d = b;
    if (VARS_BYTES + M.plan.arena_bytes > CUBE_STATE)
        return 0;
    for (unsigned i = 0; i < sizeof(vars) / sizeof(*vars); d += vars[i++].n)
        memcpy(d, vars[i].p, vars[i].n);
    p->mo = (mobj_t *)ref(p->mo);
    p->attacker = (mobj_t *)ref(p->attacker);
    p->message = NULL;
    for (int i = 0; i < NUMPSPRITES; i++)
        if (p->psprites[i].state)
            p->psprites[i].state = (const state_t *)(uintptr_t)(p->psprites[i].state - dmc_states + 1);
    memcpy(b + VARS_BYTES, O_ARENA_END - M.plan.arena_bytes, M.plan.arena_bytes);
    return VARS_BYTES + M.plan.arena_bytes;
}

// The level of this state is loaded: cube_engine_t.jump
void cube_state_load(const uint8_t *b)
{
    player_t *p = &players[0];
    memcpy(O_ARENA_END - M.plan.arena_bytes, b + VARS_BYTES, M.plan.arena_bytes);
    for (unsigned i = 0; i < sizeof(vars) / sizeof(*vars); b += vars[i++].n)
        memcpy(vars[i].p, b, vars[i].n);
    p->mo = deref((uintptr_t)p->mo);
    p->attacker = deref((uintptr_t)p->attacker);
    for (int i = 0; i < NUMPSPRITES; i++)
        if (p->psprites[i].state)
            p->psprites[i].state = &dmc_states[(uintptr_t)p->psprites[i].state - 1];
    R_PaletteChanged();
}
