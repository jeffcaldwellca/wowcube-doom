#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
# A module whose input differed for a while (the "follower") must play the leader's game again after the copy of a twist.
# Needs assets/demo/e1m1-tilt.txt and the bot's log of it, build/cube/bot.log. The late twist is in a fight, the early one is not.
cd "$(dirname "$0")/.."; P=build/cube/c; rm -rf $P; mkdir -p $P; F=assets/demo/e1m1-tilt.txt; S=$(( $(wc -l < $F) / 20 + 4 )); r=0
grep -o 'tic=[0-9]* chain=[0-9a-f]*' build/cube/bot.log > $P/want
marks() { grep -o 'tic=[0-9]* chain=[0-9a-f]*' $1 | head -n $(grep -c . $P/want); }
for t in 140 340; do awk -v a=$((t-60)) -v b=$((t+4)) 'NR>a&&NR<=b{print 60,100,1;next}{print}' $F > $P/bad$t.txt
  ( python3 tools/cubeemu.py --seconds $S --twist $t --script $F --copy-out $P/copy$t --shots 30 --out $P > $P/lead$t.log 2>&1
    mkdir -p $P/f$t; python3 tools/cubeemu.py --seconds $S --quarter 3 --twist $t --script $P/bad$t.txt --copy-in $P/copy$t --shots 30 --out $P/f$t > $P/follow$t.log 2>&1 ) &
  python3 tools/cubeemu.py --seconds $S --quarter 3 --script $P/bad$t.txt --out $P > $P/alone$t.log 2>&1 &
done; wait
for t in 140 340; do n=$(( (t + 64) * 7 / 4 / 350 ))
  cmp -s <(marks $P/lead$t.log) $P/want && echo "twist at $t: leader equal" || { echo "twist at $t: leader DIFFERENT"; r=1; }
  cmp -s <(marks $P/alone$t.log | tail -n 1) <(tail -n 1 $P/want) && { echo "  the test is void: no difference without the copy"; r=1; }
  cmp -s <(marks $P/follow$t.log | tail -n +$((n+1))) <(tail -n +$((n+1)) $P/want) && echo "  follower equal from mark $((n+1))" || { echo "  follower DIFFERENT"; r=1; }
done; grep -h 'BAD\|EMU\|no copy' $P/*.log && r=1; grep -h 'COP' $P/lead*.log $P/follow*.log; exit $r
