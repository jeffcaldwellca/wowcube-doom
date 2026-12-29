#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Every line that wants the "use" key must work on the cube, which has none: usecheck.py <IWAD> <image.bin> (needs buildengine.py --mac)
Puts the player in front of each in turn, presses nothing and looks whether a door, lift or floor starts or the level ends."""
import struct, subprocess, sys
from pathlib import Path
root = Path(__file__).resolve().parent.parent; I = root / "build/cube/mac/src"; B = root / "build/cube"
USE = {1, 26, 27, 28, 31, 32, 33, 34, 117, 118, 7, 9, 11, 14, 15, 18, 20, 21, 23, 29, 41, 42, 43, 45, 49, 50, 51, 55, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 99, 101, 102, 103, 111, 112, 113, 114, 115, 116, 122, 123, 127, 131, 132, 133, 134, 135, 136, 137, 138, 139, 140}
w = Path(sys.argv[1]).read_bytes(); n, at = struct.unpack_from("<ii", w, 4); L = [struct.unpack_from("<ii8s", w, at + 16 * i) for i in range(n)]; jobs = []
for i, l in enumerate(L):
    m = l[2].rstrip(b"\0").decode()
    if len(m) == 4 and m[:3] == "E1M":
        lu = lambda k, f: list(struct.iter_unpack(f, w[L[i + k][0]:L[i + k][0] + L[i + k][1]])); li, ve = lu(2, "<HHHHHHH"), lu(4, "<hh")
        jobs += [(int(m[3]), k, q[3], *ve[q[0]], *ve[q[1]]) for k, q in enumerate(li) if q[3] in USE]
(B / "usecheck.txt").write_text("".join(" ".join(map(str, j)) + "\n" for j in jobs))
subprocess.run(["clang", "-O1", "-w", "-fwrapv", "-fsigned-char", "-std=gnu11", "-DDMC_FW", "-DDMC_SINE_L1", "-DR_FRAME_HOST=196608", "-DCUBE_ARENA=65536", *(f"-I{I / d}" for d in ("engine", "port/data", "port/render", "port/obj", "port/math", "port/game", "port/ovl", "platform", "gen", "cube")), root / "tools/usecheck.c", B / "mac/engine.dylib", "-o", B / "usecheck"], check=True)
sys.exit(subprocess.run([B / "usecheck", sys.argv[2], B / "usecheck.txt"]).returncode)
