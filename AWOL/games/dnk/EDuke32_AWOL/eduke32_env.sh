# A.W.O.L. on the MiSTer: the engine's switches, read by danik_hybrid_launch.sh at every start
# (also after a Reset). MISTER_HYBRID_* names are documented in the EDuke32_MiSTer README.
export MISTER_HYBRID_MAXTICS=auto
# the startup videos are skipped; drop the line to see them
export MISTER_HYBRID_NOINTRO=1
# the 3D view is drawn by the game's thread (the render thread flashed in this game)
export MISTER_HYBRID_RENDERTHREAD=1   # back on 2026-11-24 (perf goal): the 3D view on CPU1 as in every other set; was 0 as a flashing test
# the comic captions (tiles 12000-12199, drawn larger to be readable) are kept on the screen
export MISTER_HYBRID_2DCLAMP=12000-12199
# cheats work at the top skill too (the game refuses them at Damn I'm Good; patch_anyskill.py, 2026-11-19)
export MISTER_HYBRID_CHEATS_ANYSKILL=1
export MISTER_HYBRID_PACE=1   # frame pacing to the log every 300 frames (perf goal, 2026-11-24)

# A.W.O.L. has its own aim down sights (R2): the MiSTer build's R3 aim down the barrel is off here (2026-12-04)
export MISTER_NO_ADS=1
