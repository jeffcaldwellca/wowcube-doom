# Contributing

Thank you for helping. The most useful thing is to **run it on your cube and say how it went**, also when it worked: so far it has run on one. There is a
[form for that](https://github.com/jeffcaldwellca/wowcube-doom/issues/new/choose).

## Changing something

1. `tools/build.sh` once, then `tools/build.sh --app` after a change in `app_doomcube/` or `port/`.
2. `tools/test.sh` must end with "all fine". It also runs on every pull request, on a clean Mac.
3. All modules have to do the same thing at the same tick. What only one module knows must never change the game. The comments in `app_doomcube.h` say what is safe.
4. Memory is full: every KB of code is one page of cache less, and that costs frames. `buildcube.py` prints the pages.
5. Say in the pull request whether you tried it on a real cube.

Good first things to try: a build on Linux, the quarters in step, another free WAD.

## Firm rules

- **No game data that is not free**: no WADs, pictures or sounds of id Software, also not in issues or screenshots.
- **Nothing copied from WowCube's kit.** It states no licence. The build uses it from their own repository.

Contributions are under GPL-2.0-or-later, the licence of the project.
