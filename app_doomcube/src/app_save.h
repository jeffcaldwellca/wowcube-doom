// SPDX-License-Identifier: GPL-2.0-or-later
// The save area carries the game from the leading module to the other seven after a twist (resync() in app_doomcube.h).
// It is no saved game: a start of the app begins the level of the last copy anew.
#pragma once
#include <stdint.h>
#include "cube.h"
#define SYNC_MAGIC 0x31434E59u
#define SYNC_VERSION 2
#define SYNC_INPUTS 128
#define SYNC_HEAD 16                     // bytes that the start of the app reads
typedef struct {
    uint32_t magic; uint16_t version, size;
    uint32_t map, map_at;                // the level, and the tick at which it began
    uint32_t count, hash;                // input ticks, as of the copy
    uint32_t tics, chain;                // game tics; tics 0 = no game state in this copy
    float x0, y0;
    int32_t fire, away;
    int8_t field, turn, opened, swap;    // opened: a layer was turning; swap: a change of weapon still to come
    cube_input_t ring[SYNC_INPUTS];      // the input of the last ticks
    uint8_t state[CUBE_STATE];
} syncRecord_t;
static_assert(sizeof(syncRecord_t) == 11828, "syncRecord_t");        // the packer reads this number: a plain one, no sum
#define APP_SAVE_SIZE sizeof(syncRecord_t)
