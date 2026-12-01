Crispy Doom on the MiSTer (ItsDanik/CrispyDoom_MiSTer) rebuilt 2026-11-19 with one change,
build-tools/patch_doomdpad.py: the d-pad walks and strafes (WindyCityJess's pad rule) in Doom and Doom II
instead of walking and turning. Heretic, Hexen and Strife keep Danik's binaries and d-pad
(inventory, fly up, jump, mission objectives): their change was rolled back the same day
(the rebuilt binaries stay on the SS1 as *.dpad next to them). Build: the crispy-doom mister branch (submodule of
CrispyDoom_MiSTer, cloned to ~/ionfury/third) with the EDuke32_MiSTer hybrid toolchain and SDL
prefix (same hybrid commit 96756c8): cmake -DMISTER_HYBRID=ON, targets crispy-doom/-heretic/
-hexen/-strife. Files here: the four binaries; on the SS1 in games/dnk/CrispyDoom (Danik's
originals kept as *.prev).
