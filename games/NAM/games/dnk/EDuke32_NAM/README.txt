NAM on the MiSTer (unofficial add-on to ItsDanik's EDuke32 hybrid port)

This folder mirrors /media/fat/games/dnk/EDuke32_NAM/ on the SS1. The game
runs on the EDuke32 core (the Duke Nukem 3D port) through a menu entry with
the set name EDuke32_NAM (_Other/dnk-NAM.mgl, in ../../../_Other/).

Files
  eduke32                 EDuke32 built from the patched tree of the Ion Fury
                          add-on (render thread, tick pacing, on-demand ART)
                          without FURY=1; NAM, WWII GI and Platoon Leader are
                          entries of its game table (build-tools/patch_games.py)
  danik_hybrid_launch.sh  Ion Fury's launch script with the names changed
                          (build-tools/gen_launchers.py)
  eduke32_env.sh          sourced by the launch script: MISTER_HYBRID_MAXTICS=auto
  mh_message              copy of the core's message tool (not staged here;
                          copied on the SS1 from EDuke32_FURY)

Game data (not staged here): NAM.GRP, NAM.CON, NAM.RTS from the game's folder.
Settings and saved games are written next to them on the SS1 (eduke32.cfg,
settings.cfg, NAM/ for the saves). Logs: logs/dnk/EDuke32_NAM/nam.log.

Build: ../../../../Ion Fury/games/dnk/EDuke32_FURY/build-tools/wsl_duke.sh release
Test:  build-tools/gametest.ps1 -Set NAM [-Binary <eduke32>]

Help pages from RTCM (2026-12-04)
  The main menu's Help (or F1) shows the game's own pages, then 18 pages of RTCM's field guide; left / right turn them.
  Facts (in our own words) and pictures come from the RTCM Knowledge Base, NAM page by Corvin:
  https://rtcmsite.neocities.org/knowledge-base/build-games/nam
  The pages are help/rtcm_NN.pg, made by MiSTer_Tools/tools/rtcm_help/make_help_pages.py.
