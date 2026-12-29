#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Checks the sounds of a simulator run built with SIMDEF=-DTEST_LOG=1: simsound.py <out dir>
All four far modules must play the same sounds at about the same tick, two on each side; the picture's modules none."""
import re, sys, collections
snd = collections.defaultdict(list); side = collections.defaultdict(dict); bad = 0; t = {}
for l in open(sys.argv[1] + "/stdout.txt", errors="replace"):
    if m := re.search(r"(\d)\|SND tick=(\d+) id=(\d+) vol=(\d+) side=(\d) ok=(\d)", l): snd[int(m[1])].append(tuple(map(int, m.groups()[1:])))
    if m := re.search(r"(\d)\|SIDE tick=(\d+) qx=(-?\d) side=(\d) field=(\d) turn=(\d)", l): side[int(m[2]), int(m[5]), int(m[6])][int(m[1])] = (int(m[3]), int(m[4]))
views = collections.Counter()
for (k, f, u), d in side.items():
    if len(d) < 8: continue
    ok = all(q == s for q, s in d.values() if q >= 0) and sorted(s for q, s in d.values() if q < 0) == [0, 0, 1, 1] and sum(q < 0 for q, _ in d.values()) == 4
    views[f, u, ok] += 1; bad += not ok
print("sides (face, turn, right?):", dict(views))
near = collections.defaultdict(list); starts = []
for m, v in snd.items():
    for x in v: starts.append((x[1], x[0], m, x[2], x[3]))
starts.sort(); groups = []
for id_, k, m, vol, s in starts:
    if groups and groups[-1][0] == id_ and k - groups[-1][1] <= 2 and m not in [g[1] for g in groups[-1][2]]: groups[-1][2].append((k, m, vol, s))
    else: groups.append((id_, k, [(k, m, vol, s)]))
print(len(groups), "sounds; modules playing each:", dict(collections.Counter(len(g[2]) for g in groups)), "; spread in ticks:", dict(collections.Counter(max(x[0] for x in g[2]) - min(x[0] for x in g[2]) for g in groups)))
for id_, k, v in sorted(groups, key=lambda g: g[1])[:int(sys.argv[2]) if len(sys.argv) > 2 else 12]:
    print(f"  tick {k} sound {id_}:", " ".join(f"M{m}{'LR'[s]}{vol}" + (f"+{a - k}" if a > k else "") for a, m, vol, s in sorted(v, key=lambda x: x[1])))
sys.exit(bad > 0)
