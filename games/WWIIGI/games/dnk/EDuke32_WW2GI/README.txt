World War II GI and Platoon Leader on the MiSTer (unofficial add-on to
ItsDanik's EDuke32 hybrid port)

This folder mirrors /media/fat/games/dnk/EDuke32_WW2GI/ on the SS1. Both games
run on the EDuke32 core through menu entries with set names (in
../../../_Other/):
  dnk-WWII GI.mgl                  set EDuke32_WW2GI    -> this folder
  dnk-WWII GI Platoon Leader.mgl   set EDuke32_PLATOONL -> ../EDuke32_PLATOONL/
                                   holds only a launch script that runs the
                                   game in this folder with the Platoon Leader
                                   add-on picked (its saves go to PLATOONL/)

Files
  eduke32                 EDuke32 built from the patched tree of the Ion Fury
                          add-on without FURY=1 (see the NAM README)
  danik_hybrid_launch.sh  Ion Fury's launch script with the names changed
  eduke32_env.sh          sourced by the launch script: MISTER_HYBRID_MAXTICS=auto
  mh_message              copied on the SS1 from EDuke32_FURY

Game data (not staged here): WW2GI.GRP, WW2GI.RTS, PLATOONL.DAT, PLATOONL.DEF
from the game's folder. The loose GAME.CON, XDEFS.CON, XUSER.CON and
ENHANCE.CON in the game's folder are the same as the copies inside WW2GI.GRP
and are not needed; USER.CON is not used by the game.
Logs: logs/dnk/EDuke32_WW2GI/ww2gi.log and platoonl.log.

Knife (2026-11-19): the quick kick on L2 is the knife; while it plays the gun is
not drawn (IonFury build-tools/patch_ww2knife.py), as WindyCityJess asked for Platoon
Leader. D-pad: walks and strafes (ControllerButton13/14 = Strafe_Left/Right in
eduke32.cfg; the engine default too, patch_dpadstrafe.py).

Help pages from RTCM (2026-12-04)
  The main menu's Help (or F1) shows the game's own pages, then 18 pages of RTCM's field guide; left / right turn them.
  Facts (in our own words) and pictures come from the RTCM Knowledge Base, WWII GI page by Corvin:
  https://rtcmsite.neocities.org/knowledge-base/build-games/wwii-gi
  The pages are help/rtcm_NN.pg, made by MiSTer_Tools/tools/rtcm_help/make_help_pages.py.
