#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Jeff Caldwell
# Builds the speed tests for a real cube: dist/speed_{timing,pagertest,tiletest,onescreen}.oct. After tools/build.sh. Results: docs/notes.md
#   timing: the save area   pagertest: 2 KB pages through sprites   tiletest: where a page's time goes   onescreen: one screen changes, two rest
set -uo pipefail
cd "$(dirname "$0")/.." || exit 1; py=$PWD/build/venv/bin/python; kit=$PWD/vendor/wowcube-create/scripts; mkdir -p dist
"$py" -c 'import numpy, PIL' 2>/dev/null || { echo "run tools/build.sh first"; exit 1; }
command -v cmake >/dev/null && command -v ninja >/dev/null || { echo "missing: brew install cmake ninja"; exit 1; }
[ $# -gt 0 ] || set -- timing pagertest tiletest onescreen
for p in "$@"; do
    o=$PWD/dist/speed_$p.oct; a=$PWD/probe/app_$p; rm -f "$o"
    "$py" "probe/make_$p.py" > "build/probe_$p.log" 2>&1 || { tail -5 "build/probe_$p.log"; exit 1; }
    PATH="$PWD/build/venv/bin:$PATH" bash "$kit/build_device.sh" --app-dir "$a" --out "$o" >> "build/probe_$p.log" 2>&1
    # its exit code can be wrong on a Mac when the build takes less than a second, so the file itself is checked
    "$py" "$kit/pack_beta.py" --verify-oct "$o" --app-dir "$a" --code "$a/out/app_$p.bin" >> "build/probe_$p.log" 2>&1 || { tail -8 "build/probe_$p.log"; echo "FAILED: $p"; exit 1; }
    echo "ok    ${o#"$PWD"/}"
done
