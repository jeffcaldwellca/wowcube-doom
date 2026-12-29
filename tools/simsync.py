#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compares the SYNC lines (game state hash every 350 tics) of the eight modules in a simulator run: simsync.py <out dir>"""
import re, sys, collections
g = collections.defaultdict(lambda: collections.defaultdict(set)); copies = collections.Counter(); res = collections.Counter(); bad = 0
for l in open(sys.argv[1] + "/stdout.txt", errors="replace"):
    if m := re.search(r"(\d)\|SYNC tic=(\d+) chain=(\w+) frames=\d+ bad=(\d+)", l): g[int(m[2])][m[3]].add(m[1]); bad += int(m[4])
    if m := re.search(r"(\d)\|COPY tick=(\d+) map=\d+ tics=(\d+) write=(-?\d+) sync=(-?\d+)", l): copies[f"at {m[2]}" + (" busy" if m[3] == "0" else "") + (f" write {m[4]} sync {m[5]}" if m[4] + m[5] != "00" else "")] += 1
    if m := re.search(r"COPIED result=(-?\d+) ok=(\d)", l): res[f"result {m[1]} ok {m[2]}"] += 1
ok = bool(g) and not bad
for t in sorted(g):
    n = sum(map(len, g[t].values())); same = len(g[t]) == 1; ok &= same or t == max(g) and n < 8 and same
    print(f"tic {t}: {n} modules", "equal" if same else "DIFFERENT " + " ".join("".join(sorted(v)) for v in g[t].values()))
print("copies asked:", dict(copies), "| ended:", dict(res), "| bad", bad); sys.exit(not ok)
