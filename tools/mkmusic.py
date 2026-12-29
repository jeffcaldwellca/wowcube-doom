#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""A level's music as the cube's MP3 (22,050 Hz mono, 32 kbit/s) in app_doomcube/sound/assets/music_e1m1_NN.mp3. After mksounds.py, before mkimage.py.
usage: build/venv/bin/python -I tools/mkmusic.py <freedoom zip | IWAD> [D_E1M1] [--ticks=100-120]      needs ffmpeg, clang and build/opl/opl3.{c,h}
(https://github.com/nukeykt/Nuked-OPL3, used here only, not in the app). --info: only what is in the track.
The track (MIDI, or id's MUS) is played on an emulated AdLib chip with the instruments of the same WAD (GENMIDI), as Doom does it.
The cube cannot stop or loop a sound: the track is cut into pieces of 4 s that fade into each other,
or of the length between the two that changes the tempo least (--ticks, at 20 Hz)."""
import collections, json, struct, subprocess, sys, zipfile
from pathlib import Path
import numpy as np
root = Path(__file__).resolve().parent.parent; out = root / "app_doomcube/sound/assets"; tmp = root / "build/cube"
RATE, TICKS, FADE = 22050, 80, 1654         # samples per second; 20 Hz ticks per piece; samples of the fade between two (75 ms)
FRAME, DELAY = 576, 1105                    # samples per MP3 frame; encoder and decoder together
OPL = 49716
b = Path(sys.argv[1]).read_bytes(); z = None if b[:4] == b"IWAD" else zipfile.ZipFile(sys.argv[1]); w = z.read(next(n for n in z.namelist() if n.endswith("/freedoom1.wad"))) if z else b; lumps = {}
num, off = struct.unpack_from("<II", w, 4)
for i in range(num):
    p, n, name = struct.unpack_from("<II8s", w, off + 16 * i); lumps.setdefault(name.rstrip(b"\0").decode("latin1"), w[p:p + n])
args = [a for a in sys.argv[2:] if not a.startswith("--")]; song = args[0] if args else "D_E1M1"; mid = lumps[song]; gen = lumps["GENMIDI"]; tag = "music_" + song[2:].lower()

def events(b):
    """(seconds, status, data1, data2) of all tracks in order, the length, the texts"""
    assert b[:4] == b"MThd"; _, tracks, div = struct.unpack(">HHH", b[8:14]); at = 14; ev = []; text = []; end = 0
    for tr in range(tracks):
        assert b[at:at + 4] == b"MTrk"; n = struct.unpack(">I", b[at + 4:at + 8])[0]; p = at + 8; at = stop = p + n; t = 0; st = 0
        def var():
            nonlocal p; v = 0
            while True:
                c = b[p]; p += 1; v = v << 7 | c & 127
                if c < 128: return v
        while p < stop:
            t += var()
            if b[p] & 128: st = b[p]; p += 1
            if st == 0xFF:
                k = b[p]; p += 1; n = var(); d = b[p:p + n]; p += n
                if k == 0x51: ev.append((t, tr, 0xFF, int.from_bytes(d, "big"), 0))
                if k in (1, 2, 3): text.append(d.decode("latin1"))
                if k == 0x2F: break
            elif st in (0xF0, 0xF7): p += var()
            else:
                d1 = b[p]; two = st >> 4 not in (0xC, 0xD); d2 = b[p + 1] if two else 0; p += 1 + two; ev.append((t, tr, st, d1, d2))
        end = max(end, t)
    ev.sort(key=lambda e: e[:2]); r = []; tempo = 500000; last = 0; sec = 0.0
    for t, _, st, a, c in ev + [(end, 99, 0, 0, 0)]:
        sec += (t - last) * tempo / 1e6 / div; last = t
        if st == 0xFF: tempo = a
        elif st: r.append((sec, st, a, c))
    return r, sec, text
def mus(b):
    """The same for id's MUS format: 140 ticks a second, drums on channel 15, a note keeps its channel's last volume"""
    p = struct.unpack_from("<H", b, 6)[0]; t = 0; r = []; vel = [64] * 16; CC = {1: 0, 2: 1, 3: 7, 4: 10, 5: 11, 6: 91, 7: 93, 8: 64, 9: 67}; SYS = {10: 120, 11: 123, 12: 126, 13: 127, 14: 121}
    while True:
        h = b[p]; p += 1; k = h >> 4 & 7; c = {15: 9, 9: 15}.get(h & 15, h & 15)
        if k == 6: return r, t / 140, []
        if k == 0: r.append((t / 140, 0x80 | c, b[p] & 127, 0)); p += 1
        elif k == 1:
            n = b[p]; p += 1
            if n & 128: vel[c] = b[p] & 127; p += 1
            r.append((t / 140, 0x90 | c, n & 127, vel[c]))
        elif k == 2: v = b[p] * 64; p += 1; r.append((t / 140, 0xE0 | c, v & 127, v >> 7))
        elif k == 3: r.append((t / 140, 0xB0 | c, SYS[b[p]], 0)); p += 1
        elif k == 4: r.append((t / 140, 0xC0 | c, b[p + 1] & 127, 0) if b[p] == 0 else (t / 140, 0xB0 | c, CC[b[p]], b[p + 1] & 127)); p += 2
        else: assert k == 5, k
        if h & 128:
            d = 0
            while True:
                x = b[p]; p += 1; d = d << 7 | x & 127
                if x < 128: break
            t += d
ev, length, text = (mus if mid[:4] == b"MUS\x1a" else events)(mid)
if "--info" in sys.argv:
    print("texts:", text[:20]); print(f"{length:.2f} s, {len(ev)} events, controllers {dict(collections.Counter(e[2] for e in ev if e[1] >> 4 == 11))}")
    pr = collections.defaultdict(set); [pr[e[1] & 15].add(e[2]) for e in ev if e[1] >> 4 == 12]; print("programs", dict(pr), "bends", sum(e[1] >> 4 == 14 for e in ev))
    for i in sorted({x for v in pr.values() for x in v}): print(i, gen[8 + 175 * 36 + 32 * i:][:32].split(b"\0")[0], struct.unpack_from("<HBB", gen, 8 + 36 * i), "note offsets", struct.unpack_from("<h", gen, 8 + 36 * i + 18)[0], struct.unpack_from("<h", gen, 8 + 36 * i + 34)[0])
    on = 0; most = 0; held = set()
    for _, st, a, c in ev:
        if st >> 4 == 9 and c: held.add((st & 15, a))
        elif st >> 4 in (8, 9): held.discard((st & 15, a))
        most = max(most, len(held))
    print("most notes at once", most); sys.exit()

# ---- the player: every note gets its own voice (two for a double instrument), 18 on each of four chips
VOL = [0, 1, 3, 5, 6, 8, 10, 11, 13, 14, 16, 17, 19, 20, 22, 23, 25, 26, 27, 29, 30, 32, 33, 34, 36, 37, 39, 41, 43, 45, 47, 49, 50, 52, 54, 55, 57, 59, 60, 61, 63, 64, 66, 67, 68, 69, 71, 72, 73, 74, 75, 76, 77, 79, 80, 81, 82, 83, 84, 84, 85, 86, 87, 88,
       89, 90, 91, 92, 92, 93, 94, 95, 96, 96, 97, 98, 99, 99, 100, 101, 101, 102, 103, 103, 104, 105, 105, 106, 107, 107, 108, 109, 109, 110, 110, 111, 112, 112, 113, 113, 114, 114, 115, 115, 116, 117, 117, 118, 118, 119, 119, 120, 120, 121, 121, 122, 122, 123, 123, 123, 124, 124, 125, 125, 126, 126, 127, 127]
assert len(VOL) == 128                      # DMX's curve
OPS = [0, 1, 2, 8, 9, 10, 16, 17, 18]; writes = []; now = 0
free = [(c, v) for c in range(4) for v in range(18)]; playing = []     # free: longest silent first
ch = [dict(prog=0, vol=100, bend=0.0, range=2.0, rpn=(127, 127), data=0) for _ in range(16)]
def wr(c, reg, val): writes.append(struct.pack("<IBBH", now, c, val & 255, reg))
def regs(v): b = 0x100 if v >= 9 else 0; return b, OPS[v % 9], v % 9
def level(n):
    full = (VOL[n["vel"]] * 2 * (VOL[ch[n["ch"]]["vol"]] + 1)) >> 9; car = 0x3F - full; (c, v), i = n["voice"], n["ins"]; b, op, k = regs(v)
    wr(c, b + 0x43 + op, car | i[11])
    if i[6] & 1 and i[5] != 0x3F: wr(c, b + 0x40 + op, max(i[5], car) | i[4])
def pitch(n, on=1):
    (c, v) = n["voice"]; b, op, k = regs(v); f = 440 * 2 ** ((n["key"] + 12 - 69 + ch[n["ch"]]["bend"] * ch[n["ch"]]["range"] + n["fine"]) / 12); o = 0
    while f * 2 ** (20 - o) / OPL > 1023 and o < 7: o += 1
    x = min(1023, round(f * 2 ** (20 - o) / OPL)); wr(c, b + 0xA0 + k, x); wr(c, b + 0xB0 + k, on << 5 | o << 2 | x >> 8)
def off_(n): pitch(n, 0); playing.remove(n); free.append(n["voice"])
def on_(c, key, vel):
    i = ch[c]["prog"] if c != 9 else 128 + key - 35
    if not 0 <= i < 175: return
    flags, fine, fixed = struct.unpack_from("<HBB", gen, 8 + 36 * i)
    for v in range(2 if flags & 4 else 1):
        g = gen[8 + 36 * i + 4 + 16 * v:][:16]; shift = struct.unpack("<h", g[14:16])[0]; k = fixed if flags & 1 else 60 if c == 9 else key
        if not flags & 1: k += shift
        while k < 0: k += 12
        while k > 95: k -= 12
        if not free: off_(playing[0])
        n = dict(ch=c, note=key, vel=vel, key=k, fine=((fine >> 1) - 64) / 32 if v else 0, ins=g, voice=free.pop(0)); playing.append(n)
        cc, vv = n["voice"]; b, op, kk = regs(vv)
        for base, m, r in ((0, 0, 0), (3, 7, 0)):                   # modulator, carrier: tremolo.., attack, sustain, waveform, scale, level
            for reg, x in ((0x20, g[m]), (0x60, g[m + 1]), (0x80, g[m + 2]), (0xE0, g[m + 3])): wr(cc, b + reg + op + base, x)
        wr(cc, b + 0x40 + op, g[4] | g[5]); wr(cc, b + 0xC0 + kk, g[6] | 0x30); level(n); pitch(n)
span = [int(t) for t in next((a[8:].split("-") for a in sys.argv if a.startswith("--ticks=")), [TICKS])]; off = lambda t: abs(round(length * 20 / t) * t / 20 / length - 1)
TICKS = min(range(span[0], span[-1] + 1), key=lambda t: (max(off(t), 0.002), -t))                # long pieces, if the tempo changes by less than 0.2 %
pieces = max(1, round(length * 20 / TICKS)); fit = pieces * TICKS / 20 / length                 # the loop is a whole number of pieces
for turn in range(2):                       # twice: the second time starts with the end of the first still sounding
    for sec, st, a, c in ev:
        now = int((sec + turn * length) * fit * OPL); k = st >> 4; x = ch[st & 15]
        if k == 9 and c: [off_(n) for n in playing[:] if (n["ch"], n["note"]) == (st & 15, a)]; on_(st & 15, a, c)
        elif k in (8, 9): [off_(n) for n in playing[:] if (n["ch"], n["note"]) == (st & 15, a)]
        elif k == 12: x["prog"] = a
        elif k == 14: x["bend"] = ((c << 7 | a) - 8192) / 8192; [pitch(n) for n in playing if n["ch"] == st & 15]
        elif k == 11:
            if a == 7: x["vol"] = c; [level(n) for n in playing if n["ch"] == st & 15]
            elif a in (100, 101): x["rpn"] = (c, x["rpn"][1]) if a == 101 else (x["rpn"][0], c)
            elif a == 6 and x["rpn"] == (0, 0): x["range"] = float(c)
            elif a in (120, 123): [off_(n) for n in playing[:] if n["ch"] == st & 15]
total = pieces * TICKS * RATE // 20; have = int(2 * length * fit * OPL)
opl = root / "build/opl"; exe = opl / "oplrender"
if not exe.exists() or exe.stat().st_mtime < (root / "tools/oplrender.c").stat().st_mtime: subprocess.run(["clang", "-O2", "-w", f"-I{opl}", root / "tools/oplrender.c", opl / "opl3.c", "-lm", "-o", exe], check=True)
raw = subprocess.run([exe, str(have)], input=b"".join(writes), capture_output=True, check=True).stdout
# a small loudspeaker: nothing below 120 Hz; evened out, as the effects have to stand out against it
pcm = subprocess.run(["ffmpeg", "-v", "error", "-f", "f32le", "-ar", str(OPL), "-ac", "1", "-i", "-", "-af", "highpass=f=120,highpass=f=120,acompressor=threshold=0.08:ratio=3:attack=10:release=250,aresample=22050", "-ar", str(RATE), "-f", "f32le", "-"], input=raw, capture_output=True, check=True).stdout
x = np.frombuffer(pcm, np.float32); x = np.resize(x[-total:] if len(x) >= 2 * total else x[total:], total)
rms = float(np.sqrt(np.mean(x ** 2))); x = np.tanh(x * (0.14 / rms) / 0.9) * 0.9                # -17 dB, peaks rounded off
ramp = np.linspace(0, 1, FADE, dtype=np.float32); up = np.concatenate([np.zeros(FRAME, np.float32), ramp]); size = 0
for f in out.glob(f"{tag}_*.mp3"): f.unlink()
heard = np.zeros(total + 2 * FRAME + FADE, np.float32)
for i in range(pieces):
    a, b = i * TICKS * RATE // 20, (i + 1) * TICKS * RATE // 20; n = b - a + FRAME + FADE; at = np.arange(a, a + n)
    p = x[at % total].copy(); p[:len(up)] *= up; p[-FADE:] *= ramp[::-1]
    lead = 4 * FRAME - DELAY; d = np.concatenate([np.zeros(lead, np.float32), p, np.zeros(DELAY, np.float32)])      # sample 0 of p comes out first
    m = subprocess.run(["ffmpeg", "-v", "error", "-f", "f32le", "-ar", str(RATE), "-ac", "1", "-i", "-", "-codec:a", "libmp3lame", "-b:a", "32k", "-reservoir", "0", "-write_xing", "0", "-map_metadata", "-1", "-id3v2_version", "0", "-f", "mp3", "-"], input=d.tobytes(), capture_output=True, check=True).stdout
    frames = []; q = 0
    while q + 4 <= len(m):
        h = struct.unpack_from(">I", m, q)[0]; assert h >> 16 == 0xFFF3 and h >> 12 & 15 == 4 and h >> 10 & 3 == 0, hex(h)
        s = 72 * 32000 // RATE + (h >> 9 & 1); frames.append(m[q:q + s]); q += s
    m = b"".join(frames[4:4 + -(-(n + 200) // FRAME)]); (out / f"{tag}_{i:02d}.mp3").write_bytes(m); size += len(m)
    y = np.frombuffer(subprocess.run(["ffmpeg", "-v", "error", "-f", "mp3", "-i", "-", "-f", "f32le", "-ac", "1", "-"], input=m, capture_output=True, check=True).stdout, np.float32)
    if i == 1: lag = max(range(-1300, 1301), key=lambda s: float(np.dot(p[20000:40000], y[20000 + s:40000 + s])))
    y = y[:n]; e = a + np.arange(len(y)); np.add.at(heard, e % total, y)
heard = heard[:total]; err = heard - x; seams = np.concatenate([np.arange(i * TICKS * RATE // 20, i * TICKS * RATE // 20 + FRAME + FADE) for i in range(pieces)]); db = lambda s, e: 10 * np.log10(float(np.mean(s ** 2) / np.mean(e ** 2)))
(tmp / f"{tag}.json").write_text(json.dumps({"pieces": pieces, "ticks": TICKS}))
(tmp / f"{tag}.f32").write_bytes(x.tobytes()); (tmp / f"{tag}_heard.f32").write_bytes(heard.tobytes())
print(f"{song}: {length:.2f} s, tempo x{1 / fit:.4f}, {pieces} pieces of {TICKS / 20} s, {size} bytes; peak {np.abs(x).max():.2f}; decoded piece is {lag} samples late")
print(f"joined pieces against the original: signal/difference {db(x, err):.1f} dB overall, {db(x[seams], err[seams]):.1f} dB in the seams")
