#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Jeff Caldwell
# Builds Doom for the WOWCube from nothing: dist/doom_cube.oct (level E1M1 of Freedoom, free data).
#   tools/build.sh               fetches what is missing, checks it, builds everything (about 3 minutes the first time)
#   tools/build.sh --app         only the app and the engine again, after a change in app_doomcube/ or port/
#   tools/build.sh --wad FILE    all nine levels of episode 1 of your own WAD instead: dist/doom_own_wad.oct, a second app on the cube.
#                                Tried with the shareware doom1.wad 1.9. The result holds id Software's data: do not pass it on
set -euo pipefail
cd "$(dirname "$0")/.."; root=$PWD
step() { printf '\n== %s\n' "$*"; }
die() { echo "ERROR: $*" >&2; exit 1; }
wad=''; only=''
while [ $# -gt 0 ]; do case "$1" in
    --wad) [ -f "${2:-}" ] || die "no such WAD: ${2:-}"; wad="$(cd "$(dirname "$2")" && pwd)/$(basename "$2")"; shift 2;;
    --app) only=1; shift;;
    -h|--help) sed -n '4,9s/^# *//p' "$0"; exit 0;;
    *) die "unknown option $1 (see --help)";;
esac; done

step "Tools"
[ "$(uname -s)" = Darwin ] || die "this build has only been made to work on macOS"
command -v brew >/dev/null || [ -n "${LLVM_BIN:-}" ] || die "Homebrew is missing: https://brew.sh"
export LLVM_BIN="${LLVM_BIN:-$(brew --prefix llvm 2>/dev/null)/bin}"
missing=''
[ -x "$LLVM_BIN/llvm-nm" ] || missing="$missing llvm"
command -v ffmpeg >/dev/null || missing="$missing ffmpeg"
command -v arm-none-eabi-g++ >/dev/null || missing="$missing arm-none-eabi-gcc"
[ -z "$missing" ] || die "missing. Install with: brew install$missing"
py=$root/build/venv/bin/python
if ! "$py" -c 'import numpy, PIL, unicorn' 2>/dev/null; then
    python3 -c 'import sys; sys.exit(sys.version_info < (3, 10))' || die "Python 3.10 or newer is needed: brew install python"
    python3 -m venv build/venv; "$py" -m pip install -q --disable-pip-version-check -r tools/requirements.txt
fi
echo "llvm $("$LLVM_BIN/clang" -dumpversion), arm-none-eabi-gcc $(arm-none-eabi-gcc -dumpversion), $("$py" --version)"

if [ -n "$wad" ]; then                       # a copy of the sources in build/wad, with its own name on the cube
    "$py" -c 'import sys; sys.exit(open(sys.argv[1], "rb").read(4) != b"IWAD")' "$wad" || die "$wad is not a game WAD (IWAD)"
    mkdir -p build/wad/build; rsync -a --delete --exclude out --exclude packed --exclude index.bin --exclude sound/assets --exclude app_doomcube_ids.h app_doomcube port tools assets build/wad/
    ln -sfn "$root/vendor" build/wad/vendor; ln -sfn "$root/build/venv" build/wad/build/venv; [ ! -d build/opl ] || ln -sfn "$root/build/opl" build/wad/build/opl
    sed -i '' -e 's/^#define APP_GUID1 .*/#define APP_GUID1 0x0F9EA0311FC68C89ULL/' -e 's/^#define APP_TITLE .*/#define APP_TITLE "Doom Own WAD"/' build/wad/app_doomcube/src/app_metadata.h
    OWN_WAD=$wad build/wad/tools/build.sh ${only:+--app}
    mkdir -p dist; cp build/wad/dist/doom_cube.oct dist/doom_own_wad.oct; echo; echo "This one is yours: dist/doom_own_wad.oct. It holds the data of your WAD, so keep it to yourself."; exit 0
fi
wad=${OWN_WAD:-}; levels=1; pack=CUBE1; [ -z "$wad" ] || { levels=9; pack=CUBE9; }

if [ -z "$only" ]; then
    step "Sources: DMC100-Doom and WowCube's kit"
    if [ -z "$wad" ]; then git submodule update --init --depth 1 2>&1 | tail -2; fi
    [ -f vendor/dmc100-doom/COPYING ] && [ -f vendor/wowcube-create/scripts/pack_beta.py ] || die "vendor/ is empty: git submodule update --init"

    step "Game data"
    if [ ! -d build/dmc/tools ]; then        # a copy, because the converter writes into its own folder
        mkdir -p build/dmc; (cd vendor/dmc100-doom && tar cf - --exclude .git .) | tar xf - -C build/dmc
    fi
    "$py" -I - build/dmc/tools/conv/upstream.py <<'P'
import sys                                   # on macOS the names of C functions begin with an underscore
p = sys.argv[1]; s = open(p).read(); old, new = r'r"\b(A_\w+)"', r'r"\b_?(A_\w+)"'
if new not in s: assert s.count(old) == 1; open(p, "w").write(s.replace(old, new))
P
    sh build/dmc/oracle/fetch.sh             # doomgeneric at a fixed commit, for the engine's tables
    (cd build/dmc && PATH="$LLVM_BIN:$PATH" HOSTCC=clang "$py" ../../tools/cubepack.py ${wad:+--wad "$wad"} --out ../cubepacks --packs $pack all)
    data=${wad:-build/dmc/dl/freedoom-0.13.0.zip}

    step "Sound effects"
    "$py" -I tools/mksounds.py "$data"

    step "Music"
    if [ ! -f build/opl/opl3.c ]; then       # an AdLib chip in software, used here only
        c=267ec689abd2792469698a85bec1ebb4d57254ce; rm -rf build/opl.tmp; mkdir -p build/opl.tmp
        curl -fsSL "https://codeload.github.com/nukeykt/Nuked-OPL3/tar.gz/$c" | tar xz -C build/opl.tmp --strip-components 1
        [ "$(cat build/opl.tmp/opl3.c build/opl.tmp/opl3.h | shasum -a 256 | cut -c1-64)" = bd5d3476ba990c55e37daa7168faaebe1f106d5b5de79c7867521010931f2fa5 ] || die "Nuked-OPL3 is not what was expected"
        mv build/opl.tmp build/opl
    fi
    "$py" -I tools/mkmusic.py "$data" D_E1M1 "--ticks=$([ $levels = 1 ] && echo 80-80 || echo 100-120)"
    [ $levels = 1 ] || seq 2 $levels | xargs -P 4 -I{} "$py" -I tools/mkmusic.py "$data" D_E1M{} --ticks=100-120

    step "Pages"
    "$py" tools/mkimage.py build/cubepacks/$pack/DOOM.DAT assets/demo/e1m1.lmp 2276 3107330834
fi
[ -f build/cube/image.bin ] || die "nothing to build on yet: run tools/build.sh without --app"

step "Engine and app"
if [ $levels = 1 ]; then "$py" tools/buildengine.py; else "$py" tools/buildengine.py -D 'CUBE_SKILL(m)=(m == 1 ? sk_medium : sk_easy)'; fi
"$py" tools/buildcube.py
[ -n "$wad" ] || { echo; echo "Done: dist/doom_cube.oct"; }
