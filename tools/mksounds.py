#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Freedoom's sound effects as the cube's MP3 (22,050 Hz mono, 32 kbit/s) in app_doomcube/sound/assets, before mkimage.py.
usage: build/venv/bin/python -I tools/mksounds.py <freedoom zip | IWAD>      needs ffmpeg
An encoder starts with about 50 ms of silence. The first frame (26 ms) holds nothing else and is cut off; that needs
frames that do not lean on earlier ones (no bit reservoir)."""
import json, re, struct, subprocess, sys, zipfile
from pathlib import Path
import numpy as np
root = Path(__file__).resolve().parent.parent; out = root / "app_doomcube/sound/assets"; out.mkdir(parents=True, exist_ok=True)
LATER = "plasma bfg cacsit cybsit spisit sklatk cacdth skldth cybdth spidth hoof metal".split()     # not in episode 1's levels
LONGEST = 2.5                             # seconds: a sound cannot be stopped and holds one of six voices
RATE = 22050
names = re.findall(r"^\s*sfx_(\w+)", (root / "vendor/dmc100-doom/engine/sounds.h").read_text(), re.M); assert names[0] == "None" and names[1] == "pistol"
b = Path(sys.argv[1]).read_bytes(); z = None if b[:4] == b"IWAD" else zipfile.ZipFile(sys.argv[1]); w = z.read(next(n for n in z.namelist() if n.endswith("/freedoom1.wad"))) if z else b
num, off = struct.unpack_from("<II", w, 4); lumps = {}
for i in range(num):
    p, n, name = struct.unpack_from("<II8s", w, off + 16 * i); lumps[name.rstrip(b"\0").decode("latin1").lower()] = w[p:p + n]
def samples(name):
    b = lumps["ds" + name]; fmt, rate, count = struct.unpack_from("<HHI", b); assert fmt == 3
    d = (np.frombuffer(b, np.uint8, min(count, len(b) - 8), 8).astype(np.float32) - 128) / 128
    loud = np.flatnonzero(np.abs(d) > 0.05)
    return d[max(0, loud[0] - rate // 250):], rate                 # starts 4 ms before the attack
def mp3(d, rate, longest):
    n = min(len(d), int(longest * rate)); d = d[:n].copy(); f = min(n, int((0.15 if n > rate // 2 else 0.04) * rate)); d[n - f:] *= np.linspace(1, 0, f)
    r = subprocess.run(["ffmpeg", "-v", "error", "-f", "f32le", "-ar", str(rate), "-ac", "1", "-i", "-", "-af", "highpass=f=100,alimiter=limit=0.9:level=0", "-ac", "1", "-ar", str(RATE),
        "-codec:a", "libmp3lame", "-b:a", "32k", "-reservoir", "0", "-write_xing", "0", "-map_metadata", "-1", "-id3v2_version", "0", "-f", "mp3", "-"], input=d.tobytes(), capture_output=True, check=True)
    m = r.stdout; frames = []; at = 0
    while at + 4 <= len(m):
        h = struct.unpack_from(">I", m, at)[0]; assert h >> 16 == 0xFFF3 and h >> 12 & 15 == 4 and h >> 10 & 3 == 0, hex(h)      # MPEG-2 layer 3, 32 kbit/s, 22,050 Hz
        size = 72 * 32000 // RATE + (h >> 9 & 1); frames.append(m[at:at + size]); at += size
    return b"".join(frames[1:]), n / rate
for f in out.glob("*.mp3"):
    if not f.name.startswith("music_"): f.unlink()              # tools/mkmusic.py
table = {}; total = 0
for i, name in enumerate(names):
    if name in LATER or name == "None": continue
    d = "pistol" if name == "chgun" else name                      # the chaingun: 8.75 short pistol shots a second
    if "ds" + d not in lumps: continue
    b, sec = mp3(*samples(d), 0.22 if name == "chgun" else LONGEST); (out / f"{name}.mp3").write_bytes(b); total += len(b)
    table[name] = [i, int(np.ceil(sec * 20)) + 1]
(root / "build/cube").mkdir(parents=True, exist_ok=True); (root / "build/cube/sounds.json").write_text(json.dumps({"count": len(names) - 1, "sounds": table}))
print(len(table), "sounds,", total, "bytes")
