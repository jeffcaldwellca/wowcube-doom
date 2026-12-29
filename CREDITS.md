# Credits and licences

This port is free software under the GNU General Public License, version 2 or (at your option) any later version: see [COPYING](COPYING). Doom's own source is under the
GPL, so everything built on it is too. Files written for this port are Copyright (C) 2026 Jeff Caldwell.

Other people's work used here:

| What | By | Licence | Where |
|---|---|---|---|
| Doom | id Software, 1993-1996 | GPL-2.0-or-later | in DMC100-Doom |
| Chocolate Doom and doomgeneric | Simon Howard and contributors; ozkl | GPL-2.0-or-later | in DMC100-Doom, and fetched by the build |
| [DMC100-Doom](https://github.com/ArturBieniek4/DMC100-Doom), Doom in 32 KB of memory for a clamp meter, which this port is built on | Artur Bieniek | GPL-2.0-or-later | `vendor/dmc100-doom` (submodule) |
| [Freedoom](https://freedoom.github.io/) 0.13.0: level, monsters, textures, sounds, music | contributors to the Freedoom project | BSD 3-clause, [text](assets/icon/FREEDOOM-COPYING.txt) | fetched by the build; the pictures in `assets/icon` and `docs/images`, and the letters of the title |
| "Stanky Leg Specialist", the music of Freedoom's E1M1 | Lola "BlueWorrior" Harvey | as Freedoom | fetched by the build |
| [Nuked OPL3](https://github.com/nukeykt/Nuked-OPL3), the AdLib chip that plays the music while building | Nuke.YKT | LGPL-2.1 | fetched by the build, not in the app |
| [Unicorn](https://www.unicorn-engine.org/), the processor of `tools/cubeemu.c` | Nguyen Anh Quynh and Dang Hoang Vu | GPL-2.0 | fetched by the build, not in the app |

The recordings in `assets/demo` were played by a program of this project.

## What is not here

- Game data from id Software. The build uses Freedoom. If you build from your own WAD, the result contains that WAD's data, so don't share it.
- [WowCube's kit](https://github.com/wowcube/wowcube-create). `vendor/wowcube-create` is a link to their repository, which has no licence.
- A prebuilt `.oct` file. It would combine GPL code with parts of that unlicensed kit, so I can't distribute one with complete source as the GPL requires.

## Trademarks

Not affiliated with, endorsed or sponsored by id Software, ZeniMax Media, Microsoft, WowCube, Rubik's or the Freedoom project. DOOM is a registered trademark of id Software LLC,
a ZeniMax Media company. WOWCube and Rubik's are trademarks of their owners.
