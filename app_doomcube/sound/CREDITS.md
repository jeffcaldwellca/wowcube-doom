# Sounds

All sound effects come from Freedoom 0.13.0 (`freedoom1.wad`), https://freedoom.github.io, by the contributors to the Freedoom project,
under its BSD-style license (`COPYING.txt` in the Freedoom download; authors in `CREDITS.txt`). `tools/mksounds.py` trims them, removes what is below
100 Hz, limits the peaks and encodes them as MP3. `chgun` is a shortened `pistol`. No sound comes from the original Doom.

# Music

"Stanky Leg Specialist" by Lola "BlueWorrior" Harvey, the music of Freedoom's E1M1, played with Freedoom's AdLib instruments (GENMIDI, by Matt Cadirao
and others), same license. `tools/mkmusic.py` renders it with Nuked OPL3 by Nuke.YKT (LGPL 2.1), which is not part of the app.
