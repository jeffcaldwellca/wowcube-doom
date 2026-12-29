# SPDX-License-Identifier: GPL-2.0-or-later
"""The launcher badge as emit_beta_layout wants it: pb.emit_beta_layout(app, name, **badge())."""
import sys
from pathlib import Path
root = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(root / "vendor/wowcube-create/scripts"))
def badge():
    import tempfile
    from PIL import Image
    from pack import _encode_palette_icon
    im = Image.open(root / "assets/icon/icon.png").convert("RGBA")
    # 250 colours the panel can show: within one palette, so the packer keeps them all instead of settling for 64
    p = im.quantize(250, Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE).convert("RGBA")
    p.putdata([(r & 248 | r >> 5, g & 252 | g >> 6, b & 248 | b >> 5, a) if a > 7 else (0, 0, 0, 0) for r, g, b, a in p.getdata()])
    with tempfile.TemporaryDirectory() as t:
        p.save(f"{t}/icon.png"); blob, pal = _encode_palette_icon(Path(t) / "icon.png", 160)
    return {"icon": blob, "icon_palette": pal}
