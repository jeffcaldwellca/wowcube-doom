# SPDX-License-Identifier: GPL-2.0-or-later
"""Square 160x160 launcher picture from Freedoom art (tools/wadart.py): mkicon.py <art dir> <out.png>.
The kit's icon_badge.py cuts the hexagon (x 8..151, y 15..144) out of it."""
import sys
from pathlib import Path
from PIL import Image
art, out = Path(sys.argv[1]), Path(sys.argv[2])
def get(n): return Image.open(art / f"{n}.png").convert("RGBA")
# The marine of the title picture, between the logo above and "PHASE 1" below.
get("TITLEPIC").crop((116, 58, 213, 155)).resize((160, 160), Image.LANCZOS).convert("RGB").save(out)
