# SPDX-License-Identifier: GPL-2.0-or-later
"""Joins the emulator's quarter pictures: shots.py <dir> <time,time,..> <out.png>"""
import sys
from pathlib import Path
from PIL import Image
d = Path(sys.argv[1]); ts = sys.argv[2].split(","); im = Image.new("RGB", (250 * len(ts) + 250, 240), (60, 0, 60))
at = {0: (120, 0), 1: (0, 0), 2: (0, 120), 3: (120, 120)}                 # XSIGN, YSIGN of a screen quad
for i, t in enumerate(ts):
    for q, (x, y) in at.items(): im.paste(Image.open(d / f"q{q}_{t}.ppm"), (i * 250 + x, y))
im.paste(Image.open(d / "text0.ppm"), (250 * len(ts), 0)); im.resize((im.width * 2, im.height * 2), 0).save(sys.argv[3])
