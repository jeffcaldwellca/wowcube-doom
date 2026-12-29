#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Records a bot's walk through a map as a demo: walk.sh <map> <stops> <skill> <max tics> <out.lmp>. Needs buildengine.py --mac. walk.sh --build only compiles the bot.
set -euo pipefail
cd "$(dirname "$0")/.."; I=build/cube/mac/src; B=build/cube
if [ tools/bot.c -nt $B/bot ] || [ $B/mac/engine.dylib -nt $B/bot ]; then
  clang -O2 -w -fwrapv -fsigned-char -std=gnu11 -DDMC_FW -DDMC_SINE_L1 -DR_FRAME_HOST=196608 -DCUBE_ARENA=65536 -I$I/engine -I$I/port/{data,render,obj,math,game,ovl} -I$I/platform -I$I/gen -I$I/cube tools/bot.c $B/mac/engine.dylib -o $B/bot
fi
[ "${1:-}" != --build ] || exit 0      # only the bot
build/venv/bin/python -I tools/bot_plan.py ${WAD:-build/dmc/dl/freedoom-0.13.0.zip} E1M$1 $B/plan$1.txt $2
$B/bot ${IMAGE:-$B/image.bin} $B/plan$1.txt $5 $1 $3 $4
