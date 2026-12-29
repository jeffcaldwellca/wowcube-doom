# SPDX-License-Identifier: GPL-2.0-or-later
"""Assets of the one-screen test: launcher icon, calibration tile, 200 pages, one still picture."""
import sys
from pathlib import Path
import numpy as np
root = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(root / "vendor/wowcube-create/scripts"))
import pack_beta as pb
sys.path.insert(0, str(root / "tools"))
from badge import badge
app = root / "probe/app_onescreen"; pb.emit_beta_layout(app, "app_onescreen", **badge())
recs = [tuple(r) for r in pb.read_index_bin(app / "index.bin")]; out = app / "art/packed"; ids = ["#pragma once"]
M = np.uint64(0xFFFFFFFF)
def tile(name, side, data): pb._write_raw(out / f"{name}.raw", pb.build_raw565_sprite(data, side, side, flags=0)); recs.append((pb.KIND_SPRITE, name))
ids.append(f"#define BMP_CAL {len(recs)}"); tile("cal", 32, np.arange(1, 1025, dtype="<u2").tobytes())
for key, side, n in (("S", 32, 200), ("STILL", 120, 1)):
    ids += [f"#define BMP_{key} {len(recs)}", f"#define N_{key} {n}"]
    for i in range(n):
        w = (np.uint64(len(recs) * 14400) + np.arange(side * side, dtype=np.uint64)) & M
        w = w * np.uint64(2654435761) & M; w ^= w >> np.uint64(15); w = w * np.uint64(2246822519) & M; w ^= w >> np.uint64(13)
        tile(f"{key.lower()}{i}", side, (w & np.uint64(0xFFFF)).astype("<u2").tobytes())
(app / "index.bin").write_bytes(pb.build_index_bin(recs)); (app / "src/app_onescreen_ids.h").write_text("\n".join(ids) + "\n")
print(len(recs), "assets")
