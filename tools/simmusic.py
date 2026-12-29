#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Music in a simulator run built with SIMDEF=-DTEST_LOG=1: which modules begin each piece, and when. simmusic.py <out dir> <ticks per piece>"""
import collections, re, sys
g = collections.OrderedDict()
for l in open(sys.argv[1] + "/stdout.txt", errors="replace"):
    if m := re.search(r"^(\d)\|MUS tick=(\d+) piece=(\d+)", l): g.setdefault(int(m[3]), []).append((int(m[1]), int(m[2])))
last = None; bad = 0
for k, v in g.items():
    t = [x[1] for x in v]; gap = "" if last is None else f" {min(t) - last - int(sys.argv[2]):+d}"; last = min(t)
    dup = len({x[0] for x in v}) != len(v); bad += dup or max(t) - min(t) > 1; print(f"piece {k}: {len(v)} modules, spread {max(t) - min(t)}, late{gap or ' -'}" + (" TWICE" if dup else ""), end="; ")
print("\nBAD" if bad else "\nOK", len(g), "pieces"); sys.exit(bad > 0)
