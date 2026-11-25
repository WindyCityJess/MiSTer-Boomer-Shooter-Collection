"""AWOL on the MiSTer (2026-11-18 22:10, Jess: "remove the game cover indicator if it's
only a dark strip, it doesn't make sense if there is no HUD"): the player script draws a
translucent dark strip (HUD_COVER_HORIZONTAL) at the foot of the view every frame, rising
with the cover value. This writes <set>/data/awol_player.con, a copy of the GRP's where the
strip is drawn only while PLAYER_COVER_SHADOW_TIME is above 0 (the player is in cover).
A loose data/ file overrides the GRP entry.
usage: patch_cover_strip.py <awol.grp> <set folder>  (idempotent)"""
import os, sys, zipfile
grp, setdir = sys.argv[1], sys.argv[2]
z = zipfile.ZipFile(grp)
name = [n for n in z.namelist() if n.lower() == 'data/awol_player.con'][0]
s = z.read(name).decode('latin1')
nl = '\r\n' if '\r\n' in s else '\n'
old = '\trotatespritea 0 PLAYER_HIT_CALC_1 65536 0 HUD_COVER_HORIZONTAL 0 65 1040 -64 windowx1 windowy1 windowx2 windowy2'
assert s.count(old) == 1, 'cover strip draw not found'
s = s.replace(old, '\tifg PLAYER_COVER_SHADOW_TIME 0 // MiSTer: the cover strip only while in cover (build-tools/patch_cover_strip.py)' + nl + old)
head = ('// MiSTer: a copy of the GRP\'s data/awol_player.con with the cover strip at the foot of the view' + nl +
        '// drawn only while the player is in cover (build-tools/patch_cover_strip.py, 2026-11-18).' + nl)
out = os.path.join(setdir, 'data'); os.makedirs(out, exist_ok=True)
open(os.path.join(out, 'awol_player.con'), 'w', encoding='latin1', newline='').write(head + s)
print('wrote', os.path.join(out, 'awol_player.con'))
