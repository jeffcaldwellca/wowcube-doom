#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Jeff Caldwell
"""Draws the emulator's pictures on a cube, as a player sees it: cubeview.py <dir> <start> <step> <count> <out.gif|out.png> [width]
<dir> holds what tools/cubeemu.py --shots wrote for the quarters 0-3 at start, start + step, ... seconds."""
import math, sys
from pathlib import Path
import numpy as np
from PIL import Image
d = Path(sys.argv[1]); start, step, count, out = float(sys.argv[2]), float(sys.argv[3]), int(sys.argv[4]), sys.argv[5]; W = int(sys.argv[6]) if len(sys.argv) > 6 else 560
SS = 2; BG = (24, 24, 28); GAP = 14; SIDE = 2 * 240 + 3 * GAP      # a face: two by two displays of 240 pixels
AT = {0: (1, 0), 1: (0, 0), 2: (0, 1), 3: (1, 1)}               # XSIGN, YSIGN of a screen quad
def load(n): return Image.open(d / n).convert("RGB").resize((240, 240), Image.NEAREST)
def face(tiles):
    f = Image.new("RGB", (SIDE, SIDE), (58, 58, 64))
    for (x, y), t in tiles.items(): f.paste(t, (GAP + x * (240 + GAP), GAP + y * (240 + GAP)))
    return f
yaw, down, far = math.radians(-15), math.radians(58), 8
def project(p):
    x, y, z = p; x, y = x * math.cos(yaw) - y * math.sin(yaw), x * math.sin(yaw) + y * math.cos(yaw)       # y away from the player, z up
    u, v = z * math.cos(down) + y * math.sin(down), z * math.sin(down) - y * math.cos(down)
    k = far / (far - v); return x * k, -u * k
FACES = {"top": [(-1, 1, 1), (1, 1, 1), (1, -1, 1), (-1, -1, 1)], "front": [(-1, -1, 1), (1, -1, 1), (1, -1, -1), (-1, -1, -1)],
         "left": [(-1, 1, 1), (-1, -1, 1), (-1, -1, -1), (-1, 1, -1)], "right": [(1, -1, 1), (1, 1, 1), (1, 1, -1), (1, -1, -1)]}
seen = ["front", "right" if yaw < 0 else "left", "top"]
pts = [project(c) for n in seen for c in FACES[n]]; x0, x1 = min(p[0] for p in pts), max(p[0] for p in pts); y0, y1 = min(p[1] for p in pts), max(p[1] for p in pts)
k = (W - 40) * SS / (x1 - x0); H = int((y1 - y0) * k / SS) + 40
def paste(img, f, quad):
    q = [((x - x0) * k + 20 * SS, (y - y0) * k + 20 * SS) for x, y in (project(c) for c in quad)]; s = [(0, 0), (SIDE, 0), (SIDE, SIDE), (0, SIDE)]
    a = []; b = []
    for (X, Y), (u, v) in zip(q, s): a += [[X, Y, 1, 0, 0, 0, -u * X, -u * Y], [0, 0, 0, X, Y, 1, -v * X, -v * Y]]; b += [u, v]
    c = np.linalg.solve(np.array(a), np.array(b)); t = f.convert("RGBA").transform(img.size, Image.PERSPECTIVE, tuple(c), Image.BILINEAR, fillcolor=(0, 0, 0, 0)); img.paste(t, (0, 0), t)
frames = []
for i in range(count):
    t = "%g" % round(start + i * step, 4); img = Image.new("RGB", (W * SS, H * SS), BG); s = load(f"s0_{t}.ppm"); low = s.copy(); low.paste((0, 0, 0), (0, 196, 240, 240))       # the lower modules show no fps
    shade = {"front": 0.92, "right": 0.7, "left": 0.7}
    for n in seen[:2]: paste(img, face({(x, y): low if y else s for x in (0, 1) for y in (0, 1)}).point(lambda v, m=shade[n]: int(v * m)), FACES[n])
    paste(img, face({AT[q]: load(f"q{q}_{t}.ppm") for q in range(4)}), FACES["top"]); frames.append(img.resize((W, H), Image.LANCZOS))
if out.endswith(".gif"):
    strip = Image.new("RGB", (W, H * min(8, count))); [strip.paste(frames[j * count // min(8, count)], (0, j * H)) for j in range(min(8, count))]
    pal = strip.quantize(112, Image.Quantize.MEDIANCUT); g = [f.quantize(palette=pal, dither=Image.Dither.NONE) for f in frames]
    g[0].save(out, save_all=True, append_images=g[1:], duration=int(step * 1000), loop=0, optimize=False)
else: frames[0].save(out, optimize=True)
print(out, frames[0].size, Path(out).stat().st_size, "bytes")
