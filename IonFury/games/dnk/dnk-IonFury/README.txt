Ion Fury for MiSTer (unofficial, untested on hardware)
=====================================================

An add-on to ItsDanik's EDuke32 hybrid port for MiSTer FPGA:
  https://github.com/ItsDanik/EDuke32_MiSTer

It is the same EDuke32 source (branch "mister", commit e32bc37) built with
FURY=1, plus a patch (ionfury-mister.patch in this folder; test_pathcache.cpp is
the test of its file lookup cache). The game
runs on the MiSTer's ARM CPU with the Build engine's classic software
renderer; picture, sound and input go through the EDuke32 FPGA core, which
is used unchanged.

STATUS: the ARM program was cross-compiled and its start-up was checked on a
PC (the ARM program itself under QEMU's Cortex-A9) against the port's fake
core, without the real game data. It has NOT been run on a MiSTer, and not
with the real Ion Fury files. Ion Fury is far
heavier than Duke Nukem 3D: expect low frame rates, long loading, and
possibly running out of memory.

You need
  1. The EDuke32 hybrid port installed and working (release 20261101 or
     later): this add-on uses its core, _Other/dnk/dnk-EDuke32_*.rbf, and
     its launcher, Scripts/danik_hybrid_ports.sh (run it once).
  2. Your own copy of Ion Fury (Steam, GOG or 3D Realms' own release).

Install
  1. Copy the folders of this zip to the root of the SD card (/media/fat/):
       _Other/dnk-Ion Fury.mgl
       games/dnk/EDuke32_FURY/
  2. Copy from your Ion Fury folder into /media/fat/games/dnk/EDuke32_FURY/:
       fury.grp  fury.grpinfo  fury.def
     (and anything else next to them; files the port does not use do no harm)
  3. Load "dnk-Ion Fury" from the Other menu.

  If the program is not executable after copying (over a Windows share it
  usually stays so on the exFAT card), run:
       chmod +x /media/fat/games/dnk/EDuke32_FURY/fury \
                /media/fat/games/dnk/EDuke32_FURY/mh_message

Settings
  Start with the OSD's Resolution at 320x200. Settings and saved games stay
  in this folder (fury.cfg, settings.cfg, save*.esv), apart from Duke's.

File lookup cache
  Every file the game opens (a sound, a map, an art file) was first searched
  for on the SD card, in several folders and spellings, before it was taken
  from fury.grp: four or more failed lookups an open, the same names again
  and again. This build remembers the answer for a name and forgets all of
  them whenever the game itself writes a file (a saved game, settings, a
  screenshot) or loads a level. The game's log says at its end how many
  lookups the cache answered. fury.grp's own directory is hashed in 4096
  chains instead of 256.
  It shortens loading and the pauses when something is loaded for the first
  time; it does not make the picture's drawing faster.
  To measure it on your MiSTer (over SSH, with the Ion Fury entry loaded and
  the game stopped: touch /tmp/fury_nolaunch before loading the entry):
       cd /media/fat/games/dnk/EDuke32_FURY
       export MISTER_HYBRID_CORE=EDuke32 MISTER_HYBRID_SET=EDuke32_FURY
       MISTER_HYBRID_VFSBENCH=200 MISTER_HYBRID_PATHCACHE=0 ./fury -usecwd -nosetup
       MISTER_HYBRID_VFSBENCH=200 ./fury -usecwd -nosetup
  Each prints "VFS benchmark: ... us each": without the cache, then with it.
  MISTER_HYBRID_PATHCACHE=0 (an export line in danik_hybrid_launch.sh)
  switches the cache off for play, if you suspect it of anything.

If something is wrong
  The log is /media/fat/logs/dnk/EDuke32_FURY/fury.log (the run before:
  fury.prev.log). "Out of memory" or "Killed" (exit code 137) there means
  the game did not fit in the MiSTer's memory.

Not an official release. Do not report problems with it to the EDuke32 port
or to Voidpoint. EDuke32 is GPL-2.0 with the Build licence (BUILDLIC.TXT);
the licences are in this folder.

Memory (2026-11-17, the fury binary md5 6f31176fd752, build-tools/patch_mapstate.py):
Ion Fury's CON runs savemapstate at every level start, and the engine kept that
snapshot's ~480 per-actor variables raw (64 KB each, nearly all zeros): 39 MB per
visited level on top of the 30 MB the live variables take. The snapshot copies are
now LZ4-packed in memory (~1 MB a level); savegames are unchanged (unpacked on
write, packed on read; quick-save and quick-load checked). Measured at the start
of level 1: resident 236 MB -> 201 MB, heap 79 MB -> 43 MB. What remains: the tile
cache (ashock.def cachesize 229376 = 224 MB, of which a level's precache uses
115-135 MB; the game asks for 256 MB), the live CON variables (30 MB) and the
engine's own tables. Two settings-only levers if memory is ever short again:
cachesize 196608 in ashock.def (192 MB; a level still fits) and r_precache 0 in
settings.cfg (-50 MB at level start, tiles then load as first seen).
