#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Runs the Doom app on the kit's simulator, hidden: eight modules, each with its own copy of the engine.
# usage: simcube.sh <out dir> <seconds> [simctl command ...]     needs buildengine.py --mac and mkimage.py
# SIMDEF="-DX=1" passes defines to the app. NOBUILD=1 runs what the last call built, 0 seconds only builds: several runs at the same time
set -euo pipefail
cd "$(dirname "$0")/.."; R=$PWD; M=$R/build/cube/mac; OUT=$1; S=$2; shift 2; KIT=$R/vendor/wowcube-create/tools/sim
if [ -z "${NOBUILD:-}" ]; then
for i in $(seq 0 23); do cp $M/engine.dylib $M/engine$i.dylib; install_name_tool -id $M/engine$i.dylib $M/engine$i.dylib 2>/dev/null; codesign -f -s - $M/engine$i.dylib 2>/dev/null; done
clang -c -O1 -fPIC $M/src/platform/font8x8.c -o $M/font.o
printf '#!/bin/sh\nexec c++ -I%s/port/cube "-DCUBE_ENGINE_DIR=\\"%s\\"" "$@" %s %s/font.o\n' "$R" "$M" "${SIMDEF:-}" "$M" > $M/cxx; chmod +x $M/cxx
CXX=$M/cxx bash $KIT/build_game.sh app_doomcube --no-device-check | tail -3
fi; [ "$S" -gt 0 ] || exit 0
rm -rf "$OUT"
[ $# -eq 0 ] || { (python3 tools/simctl.py "$OUT/run_info.json" "$@" > "$OUT.ctl" 2>&1) & }
bash $KIT/run_hidden.sh app_doomcube --seconds $S --every-ms 1000 --out-dir "$OUT" --allow-drops > "$OUT.log" 2>&1 || echo "run_hidden exit $?"
wait; grep -h 'DOOM\|ENGINE\|ERROR' "$OUT/stdout.txt" | tail -12
