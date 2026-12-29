# SPDX-License-Identifier: GPL-2.0-or-later
"""Asset container of the speed test: just a launcher icon."""
import sys
from pathlib import Path
from PIL import Image, ImageDraw
root = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(root / "vendor/wowcube-create/scripts"))
import pack_beta as pb
im = Image.new("RGB", (160, 160), (16, 0, 0)); d = ImageDraw.Draw(im)
d.ellipse((20, 20, 140, 140), outline=(220, 40, 20), width=10); d.line((80, 80, 115, 45), fill=(255, 200, 0), width=8)
app = root / "probe/app_timing"
pb.emit_beta_layout(app, "app_timing", icon=im)
