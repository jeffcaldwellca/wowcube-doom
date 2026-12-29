#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Plans a walk through a map for tools/bot.c: bot_plan.py <freedoom.zip | IWAD> <E1M1> <out.txt> [stops]
16-unit grid, the player's 32x32 box, steps up to 24, doors passable. Visits far places, then the exit."""
import heapq, re, struct, sys, zipfile
from pathlib import Path
b = Path(sys.argv[1]).read_bytes(); z = None if b[:4] == b"IWAD" else zipfile.ZipFile(sys.argv[1]); w = z.read(next(n for n in z.namelist() if n.endswith("/freedoom1.wad"))) if z else b
n, at = struct.unpack_from("<ii", w, 4); L = [struct.unpack_from("<ii8s", w, at + 16 * i) for i in range(n)]
i = next(k for k, l in enumerate(L) if l[2].rstrip(b"\0") == sys.argv[2].encode())
def lump(k, f): o, s, _ = L[i + k]; return list(struct.iter_unpack(f, w[o:o + s]))
things, lines, sides, verts, sectors = lump(1, "<hhhhh"), lump(2, "<HHHHHHH"), lump(3, "<hh8s8s8sH"), lump(4, "<hh"), lump(8, "<hh8s8shhh")
DOORS = {1, 31, 117, 118, 4, 90, 63, 61, 103, 29, 26, 27, 28, 32, 33, 34, 2, 86, 105, 109}; G = 16
near = {}
for l in lines:
    (x1, y1), (x2, y2) = verts[l[0]], verts[l[1]]
    m = max(abs(x2 - x1), abs(y2 - y1)) // 4 + 1; seen = set()
    for k in range(m + 1):
        x, y = x1 + (x2 - x1) * k / m, y1 + (y2 - y1) * k / m
        for gx in range(int((x - 17) // G), int((x + 17) // G) + 2):
            for gy in range(int((y - 17) // G), int((y + 17) // G) + 2):
                if abs(gx * G - x) < 17 and abs(gy * G - y) < 17: seen.add((gx, gy))
    for c in seen: near.setdefault(c, []).append(l)
door_sec = {sides[l[6]][5] for l in lines if l[3] in DOORS and l[6] != 65535} | {s for l in lines if l[3] in DOORS and l[4] for s, q in enumerate(sectors) if q[6] == l[4]}
KEYS = {5: (26, 32), 40: (26, 32), 6: (27, 34), 39: (27, 34), 13: (28, 33), 38: (28, 33)}   # key things and their doors
locked = {sides[l[6]][5]: l[3] for l in lines if l[3] in (26, 27, 28, 32, 33, 34) and l[6] != 65535}; have = set()
def sector_at(x, y):                      # the nearest line below decides (even-odd per nearest crossing upwards)
    best = None
    for l in lines:
        (x1, y1), (x2, y2) = verts[l[0]], verts[l[1]]
        if (x1 <= x) == (x2 <= x): continue
        yy = y1 + (y2 - y1) * (x - x1) / (x2 - x1)
        if yy > y and (best is None or yy < best[0]): best = (yy, l, x2 > x1)
    if best is None: return None
    _, l, right_going = best; s = l[5] if right_going else l[6]     # right side of a line going right is below it
    return None if s == 65535 else sides[s][5]
floor = {}
def cell(c):                              # (floor, wall contact) or None
    if c in floor: return floor[c]
    r = None; s = sector_at(c[0] * G + .37, c[1] * G + .41)
    if s is not None:
        f = sectors[s][0]; ok = True; cl = sectors[s][1] if s not in door_sec else 9999
        for l in near.get(c, ()):
            if l[6] == 65535 or l[2] & 1: ok = False; break
            for sd in (l[5], l[6]):
                q = sides[sd][5]; f = max(f, sectors[q][0])
                if q not in door_sec: cl = min(cl, sectors[q][1])
        if ok and cl - f >= 56: r = (f, len(near.get(c, ())))
    floor[c] = r; return r
def dijkstra(src):
    D = {src: 0}; P = {}; H = [(0, src)]
    while H:
        d, c = heapq.heappop(H)
        if d > D[c]: continue
        f = cell(c)[0]
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)):
            e = (c[0] + dx, c[1] + dy); q = cell(e)
            if q is None or q[0] - f > 24: continue
            if any(l[6] != 65535 and any(locked.get(sides[sd][5], 0) not in have | {0} for sd in (l[5], l[6])) for l in near.get(e, ())): continue
            if dx and dy and (cell((c[0] + dx, c[1])) is None or cell((c[0], c[1] + dy)) is None): continue
            tight = sum(cell((e[0] + a, e[1] + b)) is None for a, b in ((2, 0), (-2, 0), (0, 2), (0, -2)))
            nd = d + (1.414 if dx and dy else 1) + tight * .7 + (4 if q[1] else 0) * .2
            if nd < D.get(e, 1e9): D[e] = nd; P[e] = c; heapq.heappush(H, (nd, e))
    return D, P
start = next(t for t in things if t[3] == 1); cur = min(((round(start[0] / G) + a, round(start[1] / G) + b) for a in (0, 1, -1) for b in (0, 1, -1) if cell((round(start[0] / G) + a, round(start[1] / G) + b))))
exits = [l for l in lines if l[3] in (11, 52)]; stops = int(sys.argv[4]) if len(sys.argv) > 4 else 8
visited = [cur]; path = [cur]; dist = {}
def go(to, P):
    global cur
    q = [to]
    while q[-1] != cur: q.append(P[q[-1]])
    path.extend(q[::-1][1:]); cur = to
def fetch():                              # every key that can be reached, nearest first
    while True:
        D, P = dijkstra(cur); k = [(D[c], c, t) for t in things if t[3] in KEYS and not set(KEYS[t[3]]) <= have for c in [(round(t[0] / G), round(t[1] / G))] if c in D]
        if not k: return
        go(min(k)[1], P); have.update(KEYS[min(k)[2][3]]); print("key", min(k)[2])
fetch()
for k in range(stops):                    # farthest place from all the places seen
    D, P = dijkstra(cur)
    for c in D: dist[c] = min(dist.get(c, 1e9), min((c[0] - v[0]) ** 2 + (c[1] - v[1]) ** 2 for v in path[::8]))
    c = max((c for c in D if not cell(c)[1]), key=lambda c: dist[c]); go(c, P); visited.append(c); fetch()
D, P = dijkstra(cur); ex = []
for l in exits:
    mx, my = (verts[l[0]][0] + verts[l[1]][0]) / 2, (verts[l[0]][1] + verts[l[1]][1]) / 2
    c = min((c for c in D), key=lambda c: (c[0] * G - mx) ** 2 + (c[1] * G - my) ** 2); d = ((c[0] * G - mx) ** 2 + (c[1] * G - my) ** 2) ** .5; ex.append((d, c, mx, my))
print("cells", len(D), "exits", [(round(e[0]), e[2], e[3]) for e in ex], "stops", len(visited), "path units", len(path) * G)
if ex and min(ex)[0] < 64: go(min(ex)[1], P)
out = [(c[0] * G, c[1] * G) for c in path]; e = min(ex) if ex else None
Path(sys.argv[3]).write_text("".join(f"{x} {y}\n" for x, y in out) + (f"{int(e[2])} {int(e[3])}\n" if e and e[0] < 64 else ""))
