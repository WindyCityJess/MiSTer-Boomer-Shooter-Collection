
2026-11-25 13:00: the ECWolf core's OSD Cheats page (build-tools/patch_ec7cheats.py, Danik's ecwolf block ported):
God Mode, Give Weapons/Ammo/Keys (all weapons and ammo + both keys), Next Level. Installed ec7wolf 027de86a (+ pk3).

2026-11-25 13:20 (WindyCityJess: "Corridor 7 is impossible to aim" -> "port the OSD sensitivity plus a response curve"):
build-tools/patch_ec7aim.py. The fork had neither of Danik's OSD sensitivity hooks, so Stick Sensitivity and Mouse
Sensitivity in the OSD did nothing and the stick turned at the engine's full rate (doubled while running). Now the
turn axis is squared over its full-deflection value (half the stick = a quarter of the turn, full deflection as
before) and scaled by the OSD's Stick Sensitivity; the mouse takes Mouse Sensitivity with its sub-unit remainder
kept. Lower Stick Sensitivity in the OSD (50%, 25%) for finer aim still.

2026-12-07 (Jess: "Corridor 7 menu text is unreadable", seen over HDMI on an LCD at 640x200):
build-tools/patch_ec7menutext.py. Text under 14 px (items, values, headers, hints) is drawn in the game's own pixel
fonts (SmallFont; BigFont for page headers) two pixels wide, in the menu's colors over a black shadow; the title
keeps its TrueType face. The column starts at 42% of the width with the art faded out before it; disabled items
(150,150,150); hints name the pad's buttons. A first try (the TrueType face larger and hard-edged) was worse, and
BigFont items ran off the screen. Installed ec7wolf 0436e8d7 (ec7wolf.prev_20261207 = 0ec40c5b). Jess: "Menu looks good".
