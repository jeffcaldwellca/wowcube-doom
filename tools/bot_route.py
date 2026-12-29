#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Plans a way to the exit for tools/bot.c through keys, switches, remote doors, lifts and moving floors:
bot_route.py <IWAD> <E1M1> <out.txt> [secret]     Greedy: while the exit is out of reach, go to the nearest trigger or key not used yet."""
import heapq, struct, sys
from pathlib import Path
w = Path(sys.argv[1]).read_bytes(); n, at = struct.unpack_from("<ii", w, 4); L = [struct.unpack_from("<ii8s", w, at + 16 * i) for i in range(n)]
i = next(k for k, l in enumerate(L) if l[2].rstrip(b"\0") == sys.argv[2].encode())
def lump(k, f): o, s, _ = L[i + k]; return list(struct.iter_unpack(f, w[o:o + s]))
things, lines, sides, verts, sectors = lump(1, "<hhhhh"), lump(2, "<HHHHHHH"), lump(3, "<hh8s8s8sH"), lump(4, "<hh"), lump(8, "<hh8s8shhh")
G = 16; lo = [s[0] for s in sectors]; hi = lo[:]; ceil = [s[1] for s in sectors]; sec = lambda l, s: None if l[5 + s] == 65535 else sides[l[5 + s]][5]
nb = [set() for _ in sectors]
for l in lines:
    a, b = sec(l, 0), sec(l, 1)
    if a is not None and b is not None and a != b: nb[a].add(b); nb[b].add(a)
MANUAL = {1: 0, 31: 0, 117: 0, 118: 0, 26: 5, 32: 5, 27: 6, 34: 6, 28: 13, 33: 13}; KEY = {5: 5, 40: 5, 6: 6, 39: 6, 13: 13, 38: 13}
need = {}; manual = {}                     # door sector -> key; -> its lines that open it, from their front only
for l in lines:
    if l[3] in MANUAL and sec(l, 1) is not None: ceil[sec(l, 1)] = 9999; need[sec(l, 1)] = MANUAL[l[3]]; manual.setdefault(sec(l, 1), []).append(l)
DOOR, LIFT = {2, 4, 86, 90, 103, 61, 63, 29, 105, 109, 46}, {10, 21, 62, 88, 120, 121, 122, 123}
LOWEST, HIGHEST, NEXT, CEIL = {23, 38, 82, 37, 60, 84}, {36, 70, 71, 98, 19, 83, 102, 45}, {18, 20, 22, 95, 68, 119, 69, 47}, {5, 91, 24, 64, 101}
SWITCH = {103, 61, 63, 29, 21, 62, 23, 60, 70, 71, 102, 45, 18, 20, 68, 69, 64, 101, 7, 9, 14, 15}; ALL = DOOR | LIFT | LOWEST | HIGHEST | NEXT | CEIL | {7, 8, 9, 14, 15, 30, 58, 97, 39}
def effect(l):
    k, tag = l[3], l[4]
    for s in [s for s, q in enumerate(sectors) if q[6] == tag]:
        N = nb[s]; f = hi[s]
        if k in DOOR: ceil[s] = 9999; need[s] = 0; manual.pop(s, None)
        elif k in LIFT: lo[s] = min([lo[s]] + [lo[x] for x in N])
        elif k in LOWEST: lo[s] = hi[s] = min([f] + [lo[x] for x in N])
        elif k in HIGHEST: lo[s] = hi[s] = min(f, max([lo[x] for x in N] or [f]))
        elif k in NEXT: lo[s] = hi[s] = min([hi[x] for x in N if hi[x] > f] or [f])
        elif k in CEIL: hi[s] = max(f, min([sectors[s][1]] + [ceil[x] for x in N if ceil[x] > f]))
        elif k in (14, 15, 58, 30): hi[s] = lo[s] = f + (32 if k == 14 else 24)
        elif k in (7, 8):
            t = s; h = f; seen = set()
            while t is not None and t not in seen:
                seen.add(t); h += 8; lo[t] = hi[t] = h
                t = next((sec(m, 1) for m in lines if sec(m, 0) == t and sec(m, 1) not in seen | {None, t} and sectors[sec(m, 1)][2] == sectors[s][2]), None)
        elif k == 9:
            for x in N: lo[s] = hi[s] = min(lo[s], lo[x])
near = {}
for l in lines:
    (x1, y1), (x2, y2) = verts[l[0]], verts[l[1]]; m = max(abs(x2 - x1), abs(y2 - y1)) // 4 + 1; seen = set()
    for k in range(m + 1):
        x, y = x1 + (x2 - x1) * k / m, y1 + (y2 - y1) * k / m
        for gx in range(int((x - 17) // G), int((x + 17) // G) + 2):
            for gy in range(int((y - 17) // G), int((y + 17) // G) + 2):
                if abs(gx * G - x) < 17 and abs(gy * G - y) < 17: seen.add((gx, gy))
    for c in seen: near.setdefault(c, []).append(l)
def sector_at(x, y):
    best = None
    for l in lines:
        (x1, y1), (x2, y2) = verts[l[0]], verts[l[1]]
        if (x1 <= x) == (x2 <= x): continue
        yy = y1 + (y2 - y1) * (x - x1) / (x2 - x1)
        if yy > y and (best is None or yy < best[0]): best = (yy, l, x2 > x1)
    return None if best is None else sec(best[1], 0 if best[2] else 1)
at_cell = {}; have = {0}
def cell(c):                               # (lowest, highest floor) of what a player there touches, or None
    if c not in at_cell:
        s = sector_at(c[0] * G + .37, c[1] * G + .41); t = None
        if s is not None and not any(l[6] == 65535 or l[2] & 1 for l in near.get(c, ())): t = {s} | {sec(l, k) for l in near.get(c, ()) for k in (0, 1)}
        at_cell[c] = t
    t = at_cell[c]
    if t is None or any(need.get(s, 0) not in have for s in t): return None
    a, b = max(lo[s] for s in t), max(hi[s] for s in t)
    return (a, b) if min(ceil[s] for s in t) - a >= 56 else None
def shut(c, e):                            # from c into the closed door at e: is there a line to open it with?
    for s in (at_cell[e] or set()) - (at_cell.get(c) or set()):
        if s in manual and not any(l in near.get(e, ()) and (lambda a, b: (b[0] - a[0]) * (c[1] * G - a[1]) - (b[1] - a[1]) * (c[0] * G - a[0]) < 0)(verts[l[0]], verts[l[1]]) for l in manual[s]): return True
    return False
def reach(src):
    D = {src: 0}; P = {}; H = [(0, src)]; C = {}
    def ce(c):
        if c not in C: C[c] = cell(c)
        return C[c]
    while H:
        d, c = heapq.heappop(H)
        if d > D[c]: continue
        f = ce(c) or (0, 9999)
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)):
            e = (c[0] + dx, c[1] + dy); q = ce(e)
            if q is None or q[0] - f[1] > 24 or (dx and dy and (ce((c[0] + dx, c[1])) is None or ce((c[0], c[1] + dy)) is None)): continue
            if shut(c, e): continue
            nd = d + (1.414 if dx and dy else 1) + .7 * sum(ce((e[0] + a, e[1] + b)) is None for a, b in ((2, 0), (-2, 0), (0, 2), (0, -2)))
            if nd < D.get(e, 1e9): D[e] = nd; P[e] = c; heapq.heappush(H, (nd, e))
    return D, P
def front(l, D):                           # cells from which a line is used or crossed, and the point to walk at
    (x1, y1), (x2, y2) = verts[l[0]], verts[l[1]]; mx, my = (x1 + x2) / 2, (y1 + y2) / 2; ln = ((x2 - x1) ** 2 + (y2 - y1) ** 2) ** .5; nx, ny = (y2 - y1) / ln, -(x2 - x1) / ln; r = []
    for off in (0, .25, -.25):
        px, py = mx + (x2 - x1) * off, my + (y2 - y1) * off
        for d in (24, 32, 40, 48):
            c = (round((px + nx * d) / G), round((py + ny * d) / G))
            if c in D: r.append((D[c] + d / 100, c, (round(px - nx * 40), round(py - ny * 40)) if l[3] not in SWITCH | {11, 51} else (round(px), round(py))))
    return min(r) if r else None
start = next(t for t in things if t[3] == 1); cur = min((c for c in [(round(start[0] / G) + a, round(start[1] / G) + b) for a in (0, 1, -1) for b in (0, 1, -1)] if cell(c)), key=lambda c: (c[0] * G - start[0]) ** 2 + (c[1] * G - start[1]) ** 2)
path = [(cur[0] * G, cur[1] * G)]; done = set(); goal = {51, 124} if len(sys.argv) > 4 else {11, 52}
def go(to, P):
    global cur
    q = [to]
    while q[-1] != cur: q.append(P[q[-1]])
    path.extend((x * G, y * G) for x, y in q[::-1][1:]); cur = to
for step in range(80):
    D, P = reach(cur); e = min([f for l in lines if l[3] in goal and (f := front(l, D))], default=None)
    if e: go(e[1], P); path += [e[2]] * 2; print(sys.argv[2], "exit after", step, "steps,", len(path), "waypoints"); break
    todo = [(D[c], c, None, ("key", t)) for t in things if t[3] in KEY and KEY[t[3]] not in have for c in [(round(t[0] / G), round(t[1] / G))] if c in D]
    todo += [(*f, ("line", k)) for k, l in enumerate(lines) if l[3] in ALL and (l[3], l[4]) not in done and (f := front(l, D))]
    if not todo: print(sys.argv[2], "NO WAY after", step, "steps;", len(D), "cells"); break
    d, c, p, (kind, v) = min(todo, key=lambda t: t[0]); go(c, P)
    if kind == "key": have.add(KEY[v[3]])
    else:
        l = lines[v]; done.add((l[3], l[4])); path.append(p); effect(l)
        if l[3] in (97, 39):
            t = next((t for t in things if t[3] == 14 and (s := sector_at(t[0] + .37, t[1] + .41)) is not None and sectors[s][6] == l[4]), None)
            if t: cur = (round(t[0] / G), round(t[1] / G)); path.append((t[0], t[1]))
    if "-v" in sys.argv: print("  ", kind, v if kind == "key" else (v, lines[v][3], lines[v][4]), "at", path[-1])
Path(sys.argv[3]).write_text("".join(f"{x} {y}\n" for x, y in path))
