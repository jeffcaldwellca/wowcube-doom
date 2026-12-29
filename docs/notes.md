# Engineering notes

Written while the port was made (December 2026), in that order, so an early section can be overtaken by a later one. "The cube" is one Rubik's Founders Edition WOWCube;
numbers "on the cube" were read off its screens, all others come from the simulator or the emulator (`tools/cubeemu.py`) and say so. "The bot" is `tools/bot.c`, a program
that plays with the cube's own controls. Small test apps that are named here but not in this repository were simulator experiments; the four that ran on the cube are in `probe/`.

Target: OctaviOS (native Cortex-M4F modules), via the official kit in `vendor/wowcube-create`.
Confirmed: the Rubik's Founders Edition cube runs OctaviOS.
Not possible as a target: CubiOS-only "WOWCube 1.0" cubes.

## Verified in the simulator
- **Data out of the pack.** There is no API to read an asset. A RAW565 120x120 sprite (28 800 bytes) on layer 0 under a
  `PROCEDURAL_CUSTOM` sprite on layer 1 arrives byte-exact in `on_proc_draw`'s `back` buffer: 14400/14400 pixels for
  4 tiles on all 8 modules. Orientation differs per display, so tiles need an orientation marker. 
- **Save area.** 512 KB written in 32 KB blocks, 500 scattered 64-byte reads, 0 errors.

- **Demand paging, no save area** (`app_doomcube/src/pager.h`). The image is packed as 2 KB page sprites; a chain of
  12 tile/reader pairs per display delivers up to 11 pages per display per frame, each chosen mid-frame from the data
  just read. The engine runs as a coroutine that pauses on a missing page. Stand-in engine, 3 MB test image: 0 wrong
  bytes in 28 MB per module, all 8 modules, also across 8 twists.
  - Readers need `Zw = Zh = 0`, else they are called for neighbouring screens too.
  - A sprite hidden at frame start is not drawn when unhidden mid-frame (stale page). Idle tiles show the calibration
    tile instead; a marker check catches any undrawn tile and retries (tested by putting the bug back).
- Pager size on ARM: 1 984 text + 772 data + 30 760 bss, 20 KB of it page cache (stand-in engine included).

## Not verified at that time (the later sections answer all of it)
- `co_swap` for ARM (`co.h`): compiles and links, never executed. The simulator runs the arm64 Mac version.
- Pages per frame on hardware: simulator speed says nothing about the SD card.
- Speed of `OCT_save_read` on the SD card: `probe/app_timing`, see "Save area speed" below.
- That the `back` buffer trick behaves the same on hardware.

## Limits (from the kit's API.md)
256 KB per module for code + data + bss, no malloc, 32 KB scratch, 20 ticks/s, 120x120 RGB565 per screen, shake exits.

## Engine: vendor/dmc100-doom (GPL-2.0)
Doom for a 32 KB RAM multimeter: strip renderer, no framebuffer, data streamed from serial flash through a cache.
Its vape port (atc1441/Vape_DOOM_ScreenShare) reports 193 136 B text + 8 448 B bss fully resident, 18.2 KB cache,
483 storage accesses and 19.6 KB per frame at 320x240, episode 1 data 2.94 MB. Its README figures, not measured here.
That leaves about 54 KB of the 256 KB for cache, frame region and level state.

## Measured page demand
Real engine on the Mac (`tools/hostbuild.sh`), low detail, Freedoom, every read traced and replayed through an LRU page
cache (`tools/pagemodel.c`, `pagemodel2.c`). Loads of 2 KB pages, mean:

| Level | cache | per tic | per full frame | per second (35 tics + 10 frames) |
|---|---|---|---|---|
| E1M6 (DEMO1) | 20 KB | 164 | 381 | 9 557 |
| E1M6 (DEMO1) | 100 KB | 58 | 103 | 3 067 |
| E1M1 (route) | 20 KB | 115 | 766 | 11 667 |
| E1M1 (route) | 100 KB | 33 | 210 | 3 256 |

- The pager with 12 links gives 33 pages per redraw of the three displays: far too few with a 20 KB cache.
- SD reads are ~0.1 per tic (E1M6): the OS asset cache holds the working set. Delivery is the bottleneck, not the card.
- Packing hot 16/64 B lines together is worse than the image's own order; keeping the back buffer as cache gains ~0-4 %.
- Not modelled: one module draws a quarter of the view, so its frame demand is lower than the full-frame figures.
- Levels are 97-431 KB, so one fits the 512 KB save area: `OCT_save_read` from `on_tick` is the alternative for tic data.
- A 100 KB cache needs the engine's code overlays (99 KB resident on the meter, 189 KB in the vape build).
- `probe/app_pagertest` measures pages/s on the cube.

## Page speed on the cube (`probe/app_pagertest`)
0 wrong pages, 0 undrawn. Redraws/s and pages/s: A 23 idle; B 19, 632 (12 links); C 11, 1306 (40 links); D 2, 312 (2 MB
set, mostly card); E 15, 517 (coroutine: works on hardware). So ~0.44 ms per page, ~36 ms fixed per redraw (labels of the
test included), +2.4 ms for a page from the card.

Model with these costs, 100 KB cache, each module drawing its half of the columns (`DMC_X0/X1`, `pagemodel3.c`), full
game speed, **Doom's own CPU time not included**: E1M1 ~7 fps, E1M6 ~1 fps. At half the page cost: ~13 and ~10 fps.
Splitting the cache between logic and drawing is worse than sharing it. Next: get the page cost down (reader copy loop,
tile size, labels off) before any porting.

## Where the page time goes (`probe/app_tiletest` on the cube)
One redraw of 3 displays in 0.1 ms, 0 errors: A 393 empty; B 396 +117 readers; C 467 +117 2 KB tiles; D 819 old copy;
E 543 `tile_copy`; F 781 / G 1162 8 KB tiles without / with copy; H 1190 39 tiles of 28.8 KB, copied.
- A 2 KB page costs 0.13 ms with `tile_copy` (0.36 before). Readers are free; bigger tiles are not cheaper per KB.
- The fixed 13 ms per display now dominates: 117 pages per redraw = 2 155 pages/s. The table above charged it once per
  Doom frame, which is too optimistic: a redraw carries only as many pages as it has links.
- Idea, not measured: put all ~120 links on the one display that shows Doom and leave the other two unchanged
  (`OCT_DEV_DIRTY_SKIP`), so the fixed cost is 13 ms per ~119 pages instead of 39 ms. Same RAM for sprites.

## One active display (`probe/app_onescreen`)
0 errors, 119 pages per redraw. 0.1 ms per redraw: A 390 three displays empty; B 168 one display empty; C 260 / D 362 /
E 458 with 39 / 79 / 119 pages; F 458 with still pictures on the other two; G 476 plus 120x120 textured wall pixels.
- `OCT_DEV_DIRTY_SKIP` works: unchanged displays cost nothing. Tile and reader can share a layer (reader 8 px lower).
- A 2 KB page really costs 0.245 ms (0.18 tile draw + 0.065 copy), not 0.13: a 3-display redraw has ~14 ms of waiting
  that hid part of it. With that slack the old numbers agree (first page test: 0.48 predicted, 0.445 measured).
- Limit ~2 600 pages/s at 119 links. Wall pixels are cheap: 14 400 in ~2 ms.
- Model (`tools/pagemodel4.py`, `pagemodel3`), 100 KB cache, half view, full game speed, engine CPU guessed at
  10-20 ms per frame + 2-4 ms per tic: 2 KB pages E1M1 8-11 fps, E1M6 1-3; 1 KB pages (cost extrapolated from the 2 and
  8 KB tiles) E1M1 10-14, E1M6 2-4; 150 KB cache would give 15-22 and 11-17. Game logic at half rate: E1M6 ~15.
  Not in the model: code overlays, which the 100 KB cache needs and which load through the same pages.
- Only 4 of 8 modules touch a face; the other 4 can show the same view on the opposite face.

## Save area speed on the cube (`probe/app_timing`)
Per module, 0 errors: 64 B 704 reads/s, 512 B 640/s, 4 KB 309/s (1.2 MB/s). About 1.4 ms per read + 0.45 ms per KB, so a
2 KB page takes ~2.3 ms (~430/s). Game logic alone (100 KB cache, 33-58 pages per tic) would run at 21-37 % speed: too
slow as the live data path, fine for saves and loading at level start.

## Open
- Episode 1 of Freedoom converts to 3.89 MB, about 1 900 pages; the asset cap is 5 120 (over 2 048 needs newer firmware), so it fits.
- Modules draw at different rates, so each needs its own tic counter fed from one shared, tick-stamped input log.
- RAM is tight: engine 193 136 + 8 448 plus pager 33 516 leaves about 27 KB for frame region and level state.
- Engine tables and Freedoom data are generated in `build/dmc` (macOS: `llvm-nm` underscore fix in `tools/conv/upstream.py`).
- No other WOWCube Doom found on GitHub or the web.

## E1M1 test build

The real engine runs as `app_doomcube` (`dist/doom_cube.oct`): 98 KB code, 82 pages of 1 KB cache, 981 assets, about 0.8 KB of engine stack.
Every module runs the whole game and draws a quarter of the top or bottom face. It plays `assets/demo/e1m1.lmp`, a bot's run through E1M1 to the exit
(2,276 tics, 65 s, skill 3), and shows F fps x10, S game speed %, R redraws/s x10, P pages/s, C clock (200 = right), X errors, DONE OK = the game state
equals the original engine's on every tic.

- Emulator (`tools/cubeemu.py`, the ARM code with the page costs measured on the cube, 72 MIPS ASSUMED): F 154-160, S 99-100, P about 1,150, CPU 38 %.
- Simulator (`tools/simcube.sh`): all eight modules DONE OK with six twists, X 0.
- On the cube: F 154, S 98, R 191, P 1087, C 201, X 0. Last line DONE OK. The emulator is a good predictor: F within 1 %.

Build: `tools/build.sh`. Data pack: `tools/cubepack.py` (E1M1 only, half-width graphics, no title pictures). New demo: `buildengine.py --mac`, `walk.sh`.

## Controls (work on the cube)

Tilt to walk and turn, tap to fire, doors and switches work on their own, picture on the top face only (bottom dark, sides show
health, ammunition, armour, kills, fps). The way the cube is held at the start tap is "stand still". E1M1 at the easy skill, starts again at the exit.

- Playable: a bot limited to these controls reaches the exit in 197 of 240 tries (easy skill; 22 of 240 on medium).
- `tools/lockstep.sh`: the ARM code repeats the bot's run exactly on 4 quarters, other top faces and turned pictures. Death + retry and the exit work.
- **The kit's "same on all modules" does not hold for tilt during a twist**: modules on one side of the cut miss up to 4 ticks of motion reports, and
  `on_pretwisted` comes 2-3 ticks apart. Their games then differ for good. Repair (`resync()`): 2 s after the last twist the leading module's inputs
  and game state (11,820 bytes) go to all modules with `OCT_save_sync`. The game stands still for about 0.9 s and the system shows "SYNCING".
- All modules must ask for the copy at the same tick and be released together. One that lags counts as stalled and the system restarts the app
  (seen after a lag of a few ticks to 48). The version with controls still had this fault now and then; fixed in the next one, see Sound.
- Checked in the simulator with tilts, taps and quick or badly timed twists: equal again after every copy, no restart (`simsync.py`, `simlag.py`).
  `tools/copytest.sh`: a drifted ARM module plays the leader's game again.
- The packer takes the first number of the `static_assert` in `app_save.h` as the size of the save area: no sums there. `buildcube.py` checks it.
- Not measured on the cube: how long the copy really takes, whether modules drift without a twist.

## Sound

- 56 Freedoom effects as 22 kHz mono MP3 at 32 kbit/s, 212 KB (`tools/mksounds.py`, before `mkimage.py`). No music.
- The four modules on the far side of the picture play them: they draw nothing (8.5 % CPU in the emulator), so the frame rate stays. Each plays louder
  what is on its side (`pg.side`). Simulator: every sound from exactly four modules, two left and two right, at the same tick (`tools/simsound.py`).
- The kit cannot stop a sound and has 6 voices per module: the app counts them, drops late and faint ones and does not restart a moving floor's sound.
  The chaingun gets a short shot. Cutting the first, silent MP3 frame brings the attack from about 50 to 25 ms.
- Not measured on the cube: loudness, the delay after a tap, whether a hand under the cube muffles it.

Copy after a twist, second version. The first one could restart the app: a module that ran `on_twisted` one tick late could plan the copy 16 ticks late.
- `OCT_cube_pose().apply_tick` read inside `on_twisted` / `on_tap` is the same on all modules, even on a late one: it sets the time of the copy.
- While the system holds the game (a copy, a pause) it drops these callbacks. So events within 5 ticks of a copy's start or end are ignored by all,
  the leader's record says whether a layer was turning, and each module checks its screens every tick (`pg_quads`).
- 12 simulator sessions with 5-14 twists each, gaps chosen to hit the copy: no restart, always all eight modules at the same tick.

## Tuning (frame rate not read on the cube since)

Emulator, self test, frames in 66 s on the four quarters: 1048 1013 997 1009 before, 1104 1062 1046 1068 after (+5 %, about 16 fps; 20 is the
ceiling, one frame per input tick). Same game state on every tic.
- Links cost time even when they bring nothing. Half of the frames were done by link 50 of 120. `pg_fit()` hides the links between the need of the
  last redraw + 12 and the last one, which paints. Simulator: 3,385 of 3,385 redraws drew exactly the planned links, 52 on average.
- 104 links instead of 120: the sprites' memory is worth more as page cache. 90 is about equal, 124 worse.
- `port/cube/mem.c`: the kit's weak `memcpy` / `memset` go byte by byte and took 12 % of the processor time.
- Did not help: `-O2` for more files. The code grows and every KB is a page of cache less. Profile: `cubeemu.py --hot FILE`.

Controls, measured with the bot (`tools/bot.c`, env `BOT_HELP`, `BOT_CLUMSY`, `BOT_GAP`). Exits of E1M1 when its aim is up to 6 degrees off:
| ticks between taps | no help (800 games) | aim (2,000) | aim + waiting taps (2,000) |
|---|---|---|---|
| 3-8 | 48.5 % | 55.0 % | 57.1 % |
| 9-13 | 39.2 % | 44.1 % | 47.9 % |
| 14-18 | 24.2 % | 30.5 % | 32.6 % |
- `trigger()`: the engine looks at the trigger only between two shots, so a tap during a shot was lost. It now waits up to 16 tics. 40 tics, or waiting
  for a quite ready weapon (more accurate, slower), was worse.
- `aim()`: when a shot begins that would miss, the player turns to the nearest target within 7 degrees.
- After death a tap starts the level again only when the view has reached the floor (1 s).
- `assets/demo/e1m1-tilt.txt` is a new run (759 ticks), as the old one plays differently with these rules.

## Changing the weapon with a twist (works on the cube)

A turn of the bottom layer changes the weapon: its front edge to the right = next, to the left = previous. A turn of the top layer
counts too, as it is the same move of the two halves (id clockwise = next for both). Side twists do nothing. The sides show the weapon's name.
- `swap_weapon()` puts the change into the input 4 ticks after the twist's `apply_tick`, when all modules know of it; `swap()` in `glue.c` picks a weapon
  the player has and can fire. Simulator: every change on 8 modules at the same tick; a bottom twist moves neither the picture nor the cube's axes.
- A twist in the last 5 ticks before a copy goes along in the leader's record. One during the copy ("SYNCING") or up to 5 ticks after it is lost.
- **Fault found and fixed, in all versions so far**: a twist between the stop of the engines (8 ticks before a copy) and the copy moved the copy but left
  the engines stopped. Twists about 1.9 s apart froze the game (11 s seen, one quarter black). `ce->rest` now follows the time of the copy.

## Music

- Track: Freedoom's D_E1M1, "Stanky Leg Specialist" by Lola "BlueWorrior" Harvey, a MIDI file of 130.6 s. `tools/mkmusic.py` plays it on emulated
  AdLib chips (Nuked OPL3 in `build/opl`) with Freedoom's GENMIDI instruments, 1 % slower, and cuts it into 33 pieces of 80 ticks (545 KB) that fade into
  each other. Checked by numbers, never by ear: the joined pieces against the track 15 dB, the notes against the score. The pack grows to 1.98 MB.
- `play_music()`: nothing can stop or loop a sound, so the pieces follow each other by the system's ticks, which go on during a copy. The far modules play;
  a module that a twist brings there joins in with the next piece. A piece due during "SYNCING" comes up to half a second late.
- Effects have 4 voices per module now, the music 1-2. `mkimage.py` packs the pieces listed in `build/cube/music.json`; without it there is no music.
- Simulator with silent pieces, 4 sessions with twists: every piece on 4 modules at the same tick, none twice (`tools/simmusic.py`).

## Other WADs, and nine levels (works on the cube)

`tools/build.sh --wad FILE` makes a second app from a WAD of your own. Tried with id Software's shareware `doom1.wad` 1.9; its data is not free, so nothing of it is here.
E1M1 there is much smaller (116 things against Freedoom's 253, a third of the walls): 20 fps in the emulator, which is every tick, against 16-17. All nine levels with their
music are 7.9 MB and 1,982 assets of the 2,048 that older firmware takes. Freedoom's whole episode is too big for that limit.

- An exit leads to the next level with weapons and health; E1M3's secret exit to E1M9 and back to E1M4; after E1M8 a new game. `cube_play_tic()`, `cube_stats_t.map, map_at, skip`.
- The game waits 60 ticks at a new level (30 after death), counted in input ticks, so all modules load without playing blind. Inside the pause the leader's record is copied to all.
- A module that is not in the leader's level when a copy arrives loads that level first (`cube_engine_t.jump`).
- Before the start a twist of the bottom chooses the level (`first`). The level of the last copy is remembered: `on_init` sends the leader's record head to all (`first_level()`).
  The app starts there with a pistol, as only the level is remembered.
- Music: a track per level in pieces of 5.5-6 s; the new one starts when the old piece ends.
- Skill: E1M1 "Hurt me plenty", the others easy (20-50 monsters). On medium the bot died in E1M5 in 40 of 40 runs, after 16 s on average.
- Checks: `tools/usecheck.py` (all 231 doors, switches and lifts work without a "use" key; facing away 11 do); every level on the ARM emulator equal to the Mac engine, 19-20 fps;
  exits, late modules, remembered level on the emulator; 5 whole-cube sessions with level changes and twists, no restart.
  Not done: a bot that walks every level to its exit (`tools/bot_route.py` plans keys, switches and lifts, but the bot loses its way on lifts).
