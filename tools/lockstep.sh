#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
# The ARM module, played with assets/demo/e1m1-tilt.txt in several places on the cube, must have the bot's game state.
cd "$(dirname "$0")/.."; P=build/cube/p; rm -rf $P; mkdir -p $P; F=${1:-assets/demo/e1m1-tilt.txt}; S=$(( $(wc -l < $F) / 20 + 2 ))
i=0; while read -r q o t u; do mkdir -p $P/$i
  python3 tools/cubeemu.py --seconds $S --quarter $q --ori $o --top $t --turn $u --script $F --shots 0.8,20,40 --out $P/$i > $P/r$i.log 2>&1 & i=$((i+1))
done <<< $'0 0 0 0\n1 1 0 0\n2 2 0 0\n3 3 0 0\n1 0 2 1\n2 1 5 2\n0 3 3 3'; wait
grep -o 'tic=[0-9]* chain=[0-9a-f]*' build/cube/bot.log > $P/want; N=$(grep -c . $P/want); r=0
for i in 0 1 2 3 4 5 6; do grep -o 'tic=[0-9]* chain=[0-9a-f]*' $P/r$i.log | head -n $N > $P/got
  if cmp -s $P/got $P/want && [ $N -gt 0 ]; then echo "run $i equal at $N marks: $(grep SYNC $P/r$i.log | tail -1 | cut -d' ' -f3-)$(grep 'end:' $P/r$i.log | cut -d, -f2-)"; else echo "run $i DIFFERENT"; r=1; fi
done; grep -h 'BAD\|EMU' $P/*.log && r=1; exit $r
