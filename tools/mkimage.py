#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Packs the game data and the demo recording into 1 KB page sprites (see app_doomcube/src/pager.h).
usage: mkimage.py <DOOM.DAT> <demo.lmp> <demo tics> <demo state hash>   (the last two: tools/hostbuild.sh engine)"""
import json, sys
from pathlib import Path
import numpy as np
root = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(root / "vendor/wowcube-create/scripts"))
import pack_beta as pb
from badge import badge                   # tools/badge.py: the launcher icon
W, H, PAGE = 32, 16, 1024
game = Path(sys.argv[1]).read_bytes(); demo = Path(sys.argv[2]).read_bytes()
img = game + b"\0" * (-len(game) % 16) + demo; off = len(img) - len(demo)
img += b"\0" * (-len(img) % PAGE); n = len(img) // PAGE
app = root / "app_doomcube"; out = app / "art/packed"; out.mkdir(parents=True, exist_ok=True)
for f in out.glob("*.raw"): f.unlink()
pb.emit_beta_layout(app, "app_doomcube", sounds=[], **badge())
recs = [tuple(r) for r in pb.read_index_bin(app / "index.bin")]; cal = len(recs)
names = ["cal"]
sj = json.loads((root / "build/cube/sounds.json").read_text()); snd = list(sj["sounds"])      # tools/mksounds.py
asset, ticks = [0] * (sj["count"] + 1), []
for k, x in enumerate(snd): asset[sj["sounds"][x][0]] = k + 1; ticks.append(sj["sounds"][x][1])
maps = list(json.loads((Path(sys.argv[1]).parent / "report.json").read_text())["maps"]); assert maps == [f"E1M{i + 1}" for i in range(len(maps))], maps
mus, first, count, length = [], [], [], []
for m in maps:                           # tools/mkmusic.py
    f = root / f"build/cube/music_{m.lower()}.json"; mj = json.loads(f.read_text()) if f.exists() else {"pieces": 0, "ticks": 80}
    first.append(len(mus)); count.append(max(1, mj["pieces"])); length.append(mj["ticks"]); mus += [f"music_{m.lower()}_{i:02d}" for i in range(mj["pieces"])]
if cal + 1 + n + len(snd) + len(mus) > pb.ASSETS_CAP_OLD_FIRMWARE: sys.exit(f"{n} pages, {len(snd)} sounds, {len(mus)} pieces of music do not fit in {pb.ASSETS_CAP_OLD_FIRMWARE} assets")
def tile(name, data): pb._write_raw(out / f"{name}.raw", pb.build_raw565_sprite(data, W, H, flags=0))
tile("cal", np.arange(1, W * H + 1, dtype="<u2").tobytes())
for i in range(n): tile(f"p{i}", img[i * PAGE:(i + 1) * PAGE]); names.append(f"p{i}")
(app / "index.bin").write_bytes(pb.build_index_bin(recs + [(pb.KIND_SPRITE, x) for x in names] + [(pb.KIND_SOUND, x) for x in snd + mus]))
(app / "src/app_doomcube_ids.h").write_text(f"""#pragma once
#define BMP_CAL {cal}
#define BMP_PAGE0 {cal + 1}
#define IMG_PAGES {n}
#define DEMO_OFF {off}u
#define DEMO_SIZE {len(demo)}u
#define DEMO_TICS {sys.argv[3]}u
#define DEMO_CHAIN {sys.argv[4]}u
#define SND_ASSET0 {cal + 1 + n}
#define LEVELS {len(maps)}
#define MUSIC_PIECES {len(mus)}                  // of all tracks, 0 = no music
static const uint16_t MUSIC_FIRST[LEVELS] = {{{", ".join(str(cal + 1 + n + len(snd) + x) for x in first)}}}, MUSIC_COUNT[LEVELS] = {{{", ".join(map(str, count))}}};
static const uint16_t MUSIC_TICKS[LEVELS] = {{{", ".join(map(str, length))}}};      // from one piece to the next, at 20 Hz
#define SFX_COUNT {len(asset)}
#define SFX_CHGUN {sj["sounds"]["chgun"][0]}
static const uint8_t SFX_SOUND[SFX_COUNT] = {{{", ".join(map(str, asset))}}};     // engine sound -> 1 + asset - SND_ASSET0, 0 = none
static const uint8_t SFX_TICKS[{len(ticks)}] = {{{", ".join(map(str, ticks))}}};     // length at 20 Hz
""")
(root / "build/cube").mkdir(parents=True, exist_ok=True); (root / "build/cube/image.bin").write_bytes(img)
print(f"{len(img)} bytes, {n} pages, {cal + 1 + n + len(snd) + len(mus)} assets, {len(snd)} sounds, {len(mus)} pieces of music")
