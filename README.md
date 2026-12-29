<h1 align="center"><img src="docs/images/title.png" width="700" alt="Doom on a WOWCube"></h1>

[![Build and test](https://github.com/jeffcaldwellca/wowcube-doom/actions/workflows/build.yml/badge.svg)](https://github.com/jeffcaldwellca/wowcube-doom/actions/workflows/build.yml)
[![Licence: GPL v2 or later](https://img.shields.io/badge/licence-GPL--2.0--or--later-blue)](COPYING)

**The real Doom engine on a [WOWCube](https://wowcube.com): eight little computers, 24 screens, and the shooter from 1993.** Tilt to walk, tap to shoot, twist to change the weapon.

<p align="center"><img src="docs/images/play.gif" width="420" alt="Doom running on a cube: the top face shows the game across four screens, the sides show health, ammunition, weapon and kills"></p>
<p align="center"><em>The cube's own program, running in this project's emulator and drawn on a cube.</em></p>

- **It is Doom, not a lookalike.** A recorded run through the level ends every one of its 2,276 game tics in the same state as the original engine. The tests check that.
- **About 15 frames a second** on a real cube (15.4 measured, before the sound and some later tuning went in), with sound effects and music.
- **Free game data**: the first level of [Freedoom](https://freedoom.github.io/). With a WAD of your own you get all nine levels of episode 1.

> **A hobby project, unofficial.** Not made or endorsed by id Software or WowCube. It has run on one cube, a Rubik's Founders Edition with OctaviOS, and has been built on one kind of
> computer, a Mac with Apple silicon. Older "WOWCube 1.0" cubes with CubiOS cannot run it.

[How to play](#how-to-play) | [Build it](#build-it) | [Put it on your cube](#put-it-on-your-cube) | [Your own WAD](#your-own-wad) | [How it works](#how-it-works) | [Credits](CREDITS.md)

## How to play

| Do this | and |
|---|---|
| Hold the cube comfortably and **tap** | the game starts. The way you hold it now means "stand still" |
| **Tilt** forward, back, left, right | you walk and turn. More tilt is faster |
| **Tap** | you shoot |
| **Twist the bottom layer** | you change the weapon: one way the next, the other way the previous |
| Walk up to a door or switch | it opens by itself |

The game is on the face that points up. The sides show health, ammunition, armour, weapon and kills. You may twist any layer: the picture puts itself together again, and the game
stands still for about a second ("SYNCING") while the eight modules agree on where they are. When you die, tap to try again. Shaking the cube leaves the game, as in every app.

## Build it

You need a Mac and [Homebrew](https://brew.sh).

```bash
brew install llvm arm-none-eabi-gcc ffmpeg
git clone https://github.com/jeffcaldwellca/wowcube-doom
cd wowcube-doom
tools/build.sh
```

That takes about a minute and ends with `dist/doom_cube.oct`. The script fetches Freedoom, the engine and WowCube's kit in fixed versions and checks them. There is no finished file
to download; [here is why](CREDITS.md#what-is-not-here).

`tools/test.sh` then plays the cube's program in an emulator, in twelve positions, and compares it with the original engine. It takes less than a minute and needs no cube.

## Put it on your cube

From the Mac over Bluetooth, with [wowcube-mac-installer](https://github.com/jeffcaldwellca/wowcube-mac-installer) (it needs Docker, and its README tells how to pair the cube):

```bash
git clone https://github.com/jeffcaldwellca/wowcube-mac-installer ../wowcube-mac-installer
../wowcube-mac-installer/cube-install dist/doom_cube.oct --kit vendor/wowcube-create
```

The 2 MB take about a minute. The app is called "Doom Cube".

## Your own WAD

```bash
tools/build.sh --wad ~/Downloads/doom1.wad
```

This makes `dist/doom_own_wad.oct`, a second app with all nine levels of episode 1 and their music. Before the start, a twist of the bottom layer chooses the level; an exit leads to
the next one. It was made and tried with the shareware `doom1.wad` 1.9. Other WADs may be too big or not work. **The file holds the data of your WAD: do not pass it on.**

## How it works

A WOWCube is eight separate modules. Each has its own processor (Cortex-M4F), three screens, and **256 KB for program and memory together**. A game may only call the system's
functions, and none of them reads a file. Doom wants megabytes. So:

1. **Every module runs the whole game** and draws the quarter of the picture that is on its screen. All get the same input for the same tic, so the eight games stay equal.
2. **The engine is [DMC100-Doom](https://github.com/ArturBieniek4/DMC100-Doom)**, which Artur Bieniek made for a clamp meter with 32 KB of memory. It draws strips instead of whole
   pictures and reads the level bit by bit from storage.
3. **The game data is disguised as pictures.** The level is packed as about a thousand tiny sprites of 1 KB. To read a page, the app lets the system draw that sprite and copies the
   pixels out of the drawing buffer before anyone sees them: up to 103 pages during one redraw, while the engine waits in the middle of whatever it was doing.
4. **After a twist the modules disagree**, because some of them miss a few reports of the motion. So one module sends its inputs and the state of its game, 12 KB, to the other seven.
5. **The four modules on the far side** have no picture to draw. They play the sound.

```mermaid
flowchart LR
    W[Freedoom's WAD] -->|tools/build.sh| P[1 KB sprites in the app]
    P -->|the system draws them| B[drawing buffer]
    B -->|copied out before you see it| C[page cache, 76 KB]
    C --> E[Doom engine]
    T[tilt, tap, twist] --> E
    E --> Q[a quarter of the picture]
```

The [engineering notes](docs/notes.md) have the measurements, the dead ends and the faults that were found. If you make something for the cube yourself, the speeds in there may
save you days, and `probe/` has the four small apps that measured them.

| Folder | What is in it |
|---|---|
| `app_doomcube/` | the app: input, text, sound, twists (`app_doomcube.h`), reading data (`pager.h`) |
| `port/cube/` | what connects the engine to the app |
| `tools/` | build, tests, the emulator of one module (`cubeemu.c`), a bot that plays Doom (`bot.c`) |
| `probe/` | speed tests for a real cube, built with `probe/build.sh` |
| `vendor/` | links to DMC100-Doom and WowCube's kit |

## Known limits

- Freedoom has one level here: its whole episode does not fit into the number of files an app may have on older cube software.
- There are no saved games and no menu. The app remembers only the level.
- The four quarters are drawn by four modules that do not wait for each other, so in fast turns they can be a frame apart.
- How loud and how even it sounds has not been measured on the cube.

Ideas, faults and "it runs on mine" are welcome: see [CONTRIBUTING](CONTRIBUTING.md).

## Licence

[GPL-2.0-or-later](COPYING), like Doom itself. Who made what is in [CREDITS](CREDITS.md).
