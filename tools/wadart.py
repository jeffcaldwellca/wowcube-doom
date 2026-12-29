# SPDX-License-Identifier: GPL-2.0-or-later
"""Pictures out of a WAD inside a zip: wadart.py <zip> <member> <out dir> <lump> ... ("?PREFIX" lists lumps)."""
import struct, sys, zipfile
from pathlib import Path
from PIL import Image
def main():
    z, member, out, *names = sys.argv[1:]
    w = zipfile.ZipFile(z).read(member); n, at = struct.unpack_from("<ii", w, 4); L = {}
    for i in range(n):
        o, s, nm = struct.unpack_from("<ii8s", w, at + 16 * i); L[nm.rstrip(b"\0").decode("ascii", "replace")] = w[o:o + s]
    pal = L["PLAYPAL"][:768]
    for name in names:
        if name[0] == "?": print(" ".join(k for k in L if k.startswith(name[1:]))); continue
        d = L[name]; wd, ht = struct.unpack_from("<HH", d); im = Image.new("RGBA", (wd, ht)); px = im.load()
        for x in range(wd):
            p = struct.unpack_from("<I", d, 8 + 4 * x)[0]
            while d[p] != 255:
                for j in range(d[p + 1]):
                    y = d[p] + j
                    if y < ht: c = d[p + 3 + j] * 3; px[x, y] = (pal[c], pal[c + 1], pal[c + 2], 255)
                p += d[p + 1] + 4
        im.save(Path(out) / f"{name}.png"); print(name, im.size)
main()
