# Contributing

If you run this on your cube, please [open an issue](https://github.com/jeffcaldwellca/wowcube-doom/issues/new/choose) and say how it went, even if it just worked. It has only been
tried on one so far.

## Code changes

Run `tools/build.sh` once. After changing something in `app_doomcube/` or `port/`, `tools/build.sh --app` is quicker. `tools/test.sh` should finish with "all fine"; it also runs on
pull requests.

- All eight modules have to do the same thing on the same tick, so don't let anything only one module knows affect the game. Comments in `app_doomcube.h` say what is safe to use.
- Memory is tight. Every extra KB of code takes a page from the cache and costs some frame rate. `buildcube.py` prints how many pages are left.
- Mention in the pull request whether you tried it on a real cube.

A Linux build would be useful, and so would keeping the four quarters in step.

Please don't add id Software's game data, including in screenshots, or files copied from WowCube's kit, which has no licence.

Contributions are under GPL-2.0-or-later.
