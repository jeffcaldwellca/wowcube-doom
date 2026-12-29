// SPDX-License-Identifier: GPL-2.0-or-later
// Between the engine (C, port/cube/glue.c) and the WOWCube app (C++, app_doomcube/src).
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define CUBE_FB 120
#define CUBE_STATE 11264                               // most bytes of a game state
typedef struct { int8_t forward, turn; uint8_t fire; int8_t swap; } cube_input_t;   // of one 20 Hz tick: -100..100, right is positive; swap: weapons to go on
typedef struct {                                       // the app provides
    void (*read)(uint32_t off, void* dst, uint32_t n); // game image, blocking (pauses the engine for a page)
    int32_t (*ticks)(void);                            // 20 Hz clock
    const cube_input_t* (*input)(uint32_t tick);       // input of game tick 0, 1, ...; NULL = that tick is still to come
    int32_t (*sound)(uint32_t tick, int32_t id, int32_t vol, int32_t sep);   // of input tick: 0..127, 0 (left)..255; returns its length in ticks, 0 = not played
    void (*idle)(void);                                // nothing to do until the next redraw
    void (*panic)(const char* msg);                    // does not return
} cube_host_t;
typedef struct {
    uint32_t tics, frames, late;                       // tics run, frames drawn, tics given up (slow motion)
    uint32_t chain;                                    // hash of the game state over all tics of this pass
    uint32_t demos;                                    // demo passes finished
    uint32_t done_tics, done_chain;                    // of the first pass
    uint32_t mark_tics, mark_chain;                    // the hash after every 350 tics of play
    int16_t health, ammo, armor, kills, total;         // ammo -1: the weapon needs none
    uint8_t weapon;                                    // in hand or coming up, as weapontype_t
    uint8_t dead, ready;                               // ready: the level is loaded and its first frame drawn
    uint8_t map;                                       // 1..9; the next one as soon as the exit is reached
    uint32_t map_at;                                   // tick of the change to this map, 0 = the first
    uint32_t skip;                                     // ticks without game tics so far: a level waits until all modules have it
} cube_stats_t;
#define CUBE_TICK(st) (((st).tics - 1) * 4 / 7 + (st).skip)   // the input tick of the next game tic
#define PAUSE_LEVEL 60                                 // ticks from an exit to the next level
#define PAUSE_RETRY 30                                 // and to a new try after death
typedef struct {                                       // the engine provides
    uint8_t fb[CUBE_FB * CUBE_FB];                     // this module's quarter of the 320x240 picture, colour indices
    uint16_t* lut;                                     // palette, RGB565
    uint32_t demo_off, demo_size;                      // set by the app: the demo recording in the image, size 0 = play
    int8_t want_qx, want_qy;                           // set by the app: quarter to show, 0 left/upper, 1 right/lower; qx -1 = none
    cube_stats_t st;
    uint8_t first;                                     // set by the app: the map to begin with, 0 = wait; may change until the first input
    uint8_t jump;                                      // set by the app while resting, with resting = 0: load this map for load(), then rest again
    uint8_t rest, resting;                             // set by the app: stop between two tics; answered by the engine
    uint32_t (*save)(uint8_t* b);                      // while resting: the game state to b, returns its size (0: too big)
    void (*load)(const uint8_t* b);                    // while resting: the game state from b (st.tics, st.chain: the app)
    void (*main)(void);                                // never returns
} cube_engine_t;
cube_engine_t* cube_engine(const cube_host_t* host);
#ifdef __cplusplus
}
#endif
