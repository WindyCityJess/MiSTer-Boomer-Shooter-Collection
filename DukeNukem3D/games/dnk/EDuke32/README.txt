Duke Nukem 3D on the MiSTer: autoload content for the base EDuke32 set
=======================================================================

autoload/dukexxx.zip   Duke Nukem 3D Nude Patch 0.91 by fgsfds (2020-05-03): the 129 PNG tile
                       replacements its DEF names (xxx/, xxx/vaca/, xxx/dc/, xxx/nw/) plus
                       duke3d.def -> dukegdx.def -> dukexxx.def. Every
                       tilefromtexture line carries an ifcrc guard, so a tile is replaced only
                       where the original Atomic Edition art is still in place (Duke Nukem 3D,
                       Duke It Out in D.C., Life's a Beach, Nuclear Winter; Duke!ZONE II and
                       Penthouse Paradise where they keep the original tiles).

How it loads
  EDuke32 runs from the set folder (-usecwd) and scans autoload/ for archives when
  NoAutoLoad = 0 in eduke32.cfg ([Setup]). The set's eduke32.cfg has NoAutoLoad = 0 since
  2026-11-20 (previous copy: eduke32.cfg.autoloadprev). The startup window that offers the
  checkbox is skipped (-nosetup), so the cfg line is the switch.

duke3d.def             Loose DEF in the set folder: EDuke32 reads loose files before archives, so this
                       is the one entry point (include dukexxx.def). Needed because gdxskyboxes.zip
                       and wtuncensor.zip (BuildGDX packs already in autoload/) each carry their own
                       duke3d.def/dukegdx.def; the skyboxes need the OpenGL renderer the MiSTer build
                       lacks and the uncensor pack's ifcrc guards match World Tour tiles only, so
                       neither applies here, but their DEF names collide with the nude pack's.

Turning it off
  Set NoAutoLoad = 1 in eduke32.cfg, or delete autoload/dukexxx.zip.

Not included
  The pack's xxx/todo folder (cinema tiles 1280-1288, screen tiles 3330-3340) holds unedited
  exports of the original tiles: checksums, sizes and offsets match, but the art is pixel for
  pixel the original, so there is nothing to load. They stay in the source folder (nude/xxx/todo)
  for anyone who wants to draw them. The pack's xxx/topless variant (17 tiles) and 963_a.png are
  not referenced by its DEF and are left in the source folder too.

Source: see ATTRIBUTION.md at the top of the EDUKE32 tree.
