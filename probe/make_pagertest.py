# SPDX-License-Identifier: GPL-2.0-or-later
"""Assets of the page speed test: launcher icon first (it must be among the first 512), then 1000 pages (2 MB)."""
import sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw
root = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(root / "vendor/wowcube-create/scripts"))
import pack_beta as pb
im = Image.new("RGB", (160, 160), (0, 0, 24)); d = ImageDraw.Draw(im)
d.ellipse((20, 20, 140, 140), outline=(60, 140, 255), width=10); d.line((80, 80, 115, 45), fill=(255, 200, 0), width=8)
app = root / "probe/app_pagertest"; pb.emit_beta_layout(app, "app_pagertest", icon=im)
recs = [tuple(r) for r in pb.read_index_bin(app / "index.bin")]; out = app / "art/packed"; first = len(recs); N = 1000
w = np.arange(N * 512, dtype=np.uint64); M = np.uint64(0xFFFFFFFF)
w = w * np.uint64(2654435761) & M; w ^= w >> np.uint64(15); w = w * np.uint64(2246822519) & M; w ^= w >> np.uint64(13); img = w.astype("<u4").tobytes()
def tile(name, data): pb._write_raw(out / f"{name}.raw", pb.build_raw565_sprite(data, 32, 32, flags=0)); recs.append((pb.KIND_SPRITE, name))
tile("cal", np.arange(1, 1025, dtype="<u2").tobytes())
for i in range(N): tile(f"p{i}", img[i * 2048:(i + 1) * 2048])
(app / "index.bin").write_bytes(pb.build_index_bin(recs))
(app / "src/app_pagertest_ids.h").write_text(f"#pragma once\n#define BMP_CAL {first}\n#define BMP_PAGE0 {first + 1}\n#define IMG_PAGES {N}\n")
print(recs[:first + 1], N)
