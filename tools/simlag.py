#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""How many ticks each module was held longer than module 0 in a simulator run, after each copy. simlag.py <out dir>
Module 0 calls a module stalled when it stays behind, and starts the app again: the lag must stay near 0."""
import re, sys
start = {}; held = [0] * 8; n = 0; last = None
for l in open(sys.argv[1] + "/stdout.txt", errors="replace"):
    if m := re.search(r"\[M(\d) mono=(\d+)us\].*game hold (\d+) -> (\d+) at tick (\d+)", l):
        i, t, a, b, k = map(int, m.groups())
        if b == 4: start[i] = k
        elif a == 4 and i in start: held[i] += k - start.pop(i); n += 1
        if a == 4 and not start:
            lag = [h - held[0] for h in held]
            if lag != last or "-v" in sys.argv: print(f"{t/1e6:6.2f} s  held longer than module 0:", lag)
            last = lag
    if m := re.search(r"\[M0 mono=(\d+)us\].*cube split.*stalled mask=(\d+)", l):
        print(f"{int(m[1])/1e6:6.2f} s  RESTART, stalled modules", [i for i in range(8) if int(m[2]) >> i & 1]); held = [0] * 8; start = {}; last = None
