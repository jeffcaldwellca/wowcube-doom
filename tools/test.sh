#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Jeff Caldwell
# Plays the ARM code of the cube in an emulator and compares it with the original engine, without a cube. After tools/build.sh.
#   self test   a recorded run through E1M1 on five places of the cube: the state of the game must be right after every tic
#   lockstep    a run with the cube's own controls on seven places and turns of the cube, against the same engine built for this Mac
#   copy        a module that got other input for a while must play the same game again after a twist
set -uo pipefail
cd "$(dirname "$0")/.." || exit 1; root=$PWD; py=$root/build/venv/bin/python; bad=0
[ -f build/cube/image.bin ] && [ -f build/cube/engine.a ] || { echo "run tools/build.sh first"; exit 1; }
quiet() { "$@" > build/cube/test.log 2>&1 || { tail -20 build/cube/test.log; echo "FAILED: $*"; exit 1; }; }
quiet "$py" tools/buildengine.py --mac
quiet tools/walk.sh --build
build/cube/bot build/cube/image.bin replay assets/demo/e1m1-tilt.txt 1 > build/cube/bot.log || { echo "the reference run failed"; exit 1; }
[ "$(grep -c SYNC build/cube/bot.log)" -ge 3 ] || { echo "the reference run is too short"; exit 1; }

S=build/selftest; rm -rf $S; mkdir -p $S/build/cube $S/app_doomcube/src       # another program, so in a place of its own
quiet "$py" tools/buildcube.py -D SELFTEST=1 --no-oct
cp -R tools $S/; cp build/cube/app_doomcube.{elf,bin} build/cube/image.bin $S/build/cube/; cp app_doomcube/src/app_doomcube_ids.h $S/app_doomcube/src/
ln -s "$root/build/venv" $S/build/venv; ln -s "$root/vendor" $S/vendor
quiet "$py" tools/buildcube.py --no-oct
quiet python3 $S/tools/cubeemu.py --seconds 0.1 --out $S; quiet python3 tools/cubeemu.py --seconds 0.1 --out build/cube       # builds the emulator, before several want it
i=0; pids=''
for where in "--quarter 0 --ori 0" "--quarter 1 --ori 1" "--quarter 2 --ori 2" "--quarter 3 --ori 3" "--bottom"; do
    python3 $S/tools/cubeemu.py --seconds 67 $where --out $S > $S/$i.log 2>&1 & pids="$pids $!"; i=$((i + 1))
done; wait $pids
want=$(sed -n 's/^#define DEMO_CHAIN \([0-9]*\).*/\1/p' app_doomcube/src/app_doomcube_ids.h); tics=$(sed -n 's/^#define DEMO_TICS \([0-9]*\).*/\1/p' app_doomcube/src/app_doomcube_ids.h); want=$(printf 'tics=%d chain=%08x' "$tics" "$want")
for i in 0 1 2 3 4; do
    l=$(grep 'DOOM done' $S/$i.log)
    if [[ "$l" == *"$want"* && "$l" == *"bad=0"* ]] && ! grep -q 'BAD\|EMU' $S/$i.log; then echo "ok    self test, place $i: ${l#*done }"; else echo "WRONG self test, place $i: ${l:-never finished}"; tail -3 $S/$i.log; bad=1; fi
done
tools/lockstep.sh || bad=1
tools/copytest.sh || bad=1
if [ $bad = 0 ]; then echo "all fine"; else echo "something is wrong"; exit 1; fi
