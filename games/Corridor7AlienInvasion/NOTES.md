
2026-11-25 13:00: the ECWolf core's OSD Cheats page (build-tools/patch_ec7cheats.py, Danik's ecwolf block ported):
God Mode, Give Weapons/Ammo/Keys (all weapons and ammo + both keys), Next Level. Installed ec7wolf 027de86a (+ pk3).

2026-11-25 13:20 (WindyCityJess: "Corridor 7 is impossible to aim" -> "port the OSD sensitivity plus a response curve"):
build-tools/patch_ec7aim.py. The fork had neither of Danik's OSD sensitivity hooks, so Stick Sensitivity and Mouse
Sensitivity in the OSD did nothing and the stick turned at the engine's full rate (doubled while running). Now the
turn axis is squared over its full-deflection value (half the stick = a quarter of the turn, full deflection as
before) and scaled by the OSD's Stick Sensitivity; the mouse takes Mouse Sensitivity with its sub-unit remainder
kept. Lower Stick Sensitivity in the OSD (50%, 25%) for finer aim still.
