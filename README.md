<h1 align="center"><img src="docs/images/title.png" width="700" alt="Doom on a WOWCube"></h1>

[![Build and test](https://github.com/jeffcaldwellca/wowcube-doom/actions/workflows/build.yml/badge.svg)](https://github.com/jeffcaldwellca/wowcube-doom/actions/workflows/build.yml)
[![Licence: GPL v2 or later](https://img.shields.io/badge/licence-GPL--2.0--or--later-blue)](COPYING)

Doom for the [WOWCube](https://wowcube.com), a 2x2x2 twisty cube with 24 small screens. It uses the original engine, by way of
[DMC100-Doom](https://github.com/ArturBieniek4/DMC100-Doom), and comes with the first level of [Freedoom](https://freedoom.github.io/).

<p align="center"><img src="docs/images/play.gif" width="420" alt="Doom running on a cube: the top face shows the game across four screens, the sides show health, ammunition, weapon and kills"></p>
<p align="center"><em>Recorded in the emulator and drawn onto a cube.</em></p>

It ran at 15.4 fps on a real cube before sound and some later tuning were added. I haven't measured it since.

So far it has only been run on one cube, a Rubik's Founders Edition with OctaviOS, and built on Macs with Apple silicon. It won't run on the older "WOWCube 1.0" cubes with CubiOS.
This is a hobby project and has nothing to do with id Software or WowCube.

## How to play

| Control | Action |
|---|---|
| Tap | Start the game, then shoot |
| Tilt | Walk and turn; tilting further goes faster |
| Twist the bottom layer | Next or previous weapon, depending on the direction |

However you're holding the cube when you tap to start counts as level. Doors and switches work when you walk into them.

The game is on the top face, and the sides show your health, ammo, armour, weapon and kills. You can twist any layer. The game pauses for about a second and shows "SYNCING" while
the modules catch up with each other. If you die, tap to restart. Shaking the cube quits, same as any other app.

## Build it

You need a Mac and [Homebrew](https://brew.sh).

```bash
brew install llvm arm-none-eabi-gcc ffmpeg
git clone https://github.com/jeffcaldwellca/wowcube-doom
cd wowcube-doom
tools/build.sh
```

This takes about a minute and writes `dist/doom_cube.oct`. It downloads Freedoom, the engine and WowCube's kit as it goes. I don't provide a prebuilt file, for
[licence reasons](CREDITS.md#what-is-not-here).

`tools/test.sh` runs the cube's program in an emulator and compares it with the original engine, tic by tic, over a recorded playthrough of the level. You don't need a cube for that.

## Put it on your cube

Use [wowcube-mac-installer](https://github.com/jeffcaldwellca/wowcube-mac-installer), which installs over Bluetooth. It needs Docker; pairing is covered in its README.

```bash
git clone https://github.com/jeffcaldwellca/wowcube-mac-installer ../wowcube-mac-installer
../wowcube-mac-installer/cube-install dist/doom_cube.oct --kit vendor/wowcube-create
```

It takes about a minute, and the app shows up as "Doom Cube".

## Your own WAD

```bash
tools/build.sh --wad ~/Downloads/doom1.wad
```

This builds a separate app, `dist/doom_own_wad.oct`, with all nine levels of episode 1 and their music. Twist the bottom layer before starting to pick a level.

I've only tried it with the shareware `doom1.wad`, version 1.9. Other WADs may be too big or may not work at all. The finished file contains your WAD's data, so don't share it.

## How it works

The cube is made of eight modules. Each one has a Cortex-M4F, three screens, and 256 KB to hold both the program and its memory. Apps can't read files, and Doom's data runs to
megabytes, so most of the work was finding a way around that.

They can draw sprites, though, so the game data is stored as about a thousand 1 KB sprites. To read one, the app has the system draw it, then copies the pixels back out of the
drawing buffer before they reach the screen. It can do this up to 103 times in one redraw.

Each module runs its own full copy of the game and draws a quarter of the top face. They all get the same input on the same tic, which keeps the copies in step. The four modules on
the bottom have nothing to draw, so they play the sound.

The engine is Artur Bieniek's DMC100-Doom, written for a clamp meter with 32 KB of RAM. It already drew the screen in strips and read the level in small pieces, which is what the
cube needed too.

Modules can miss some motion reports during a twist and drift apart. After each twist, one module sends its inputs and game state (12 KB) to the other seven.

```mermaid
flowchart LR
    W[Freedoom WAD] -->|tools/build.sh| P[1 KB sprites in the app]
    P -->|the system draws them| B[drawing buffer]
    B -->|copied back out| C[page cache, 76 KB]
    C --> E[Doom engine]
    T[tilt, tap, twist] --> E
    E --> Q[a quarter of the picture]
```

The [engineering notes](docs/notes.md) have the measurements and the things that didn't work.

| Folder | What is in it |
|---|---|
| `app_doomcube/` | the app: input, text, sound, twists (`app_doomcube.h`), reading data (`pager.h`) |
| `port/cube/` | what connects the engine to the app |
| `tools/` | build, tests, the emulator of one module (`cubeemu.c`), a bot that plays Doom (`bot.c`) |
| `probe/` | speed tests for a real cube, built with `probe/build.sh` |
| `vendor/` | links to DMC100-Doom and WowCube's kit |

## Known limits

- Only one Freedoom level. The full episode needs more files than older cube firmware allows in one app.
- No menu or saved games, but it remembers which level you were on.
- The four quarters can be a frame apart when you turn quickly.
- I haven't checked sound levels or timing on the cube.

If you try it on your cube, [let me know how it goes](https://github.com/jeffcaldwellca/wowcube-doom/issues/new/choose).

## Licence

[GPL-2.0-or-later](COPYING), same as Doom. See [CREDITS](CREDITS.md) for everyone else's work.
