DukePlus 2.40 on the MiSTer (unofficial add-on to ItsDanik's EDuke32 hybrid port)

DukePlus240.zip is DeeperThought's package from http://fissile.duke4.net/dp/DukePlus240.zip
(the GitHub repository jrc-16/DukePlus only has a readme and custom maps).

games/dnk/EDuke32_DUKEPLUS/ mirrors the SS1 folder /media/fat/games/dnk/EDuke32_DUKEPLUS/:
  eduke32                 the Duke-engine build of the Ion Fury add-on's tree
  danik_hybrid_launch.sh  runs eduke32 with "-game_dir DukePlus -h dukeplus.def"
  DukePlus/               (not staged) the mod folder out of the zip, 255 MB
  duke3d.grp              (not staged) a copy of the Atomic Edition's GRP from
                          games/dnk/EDuke32/, which DukePlus needs
  logos/DN3D.mhl          the official Duke Nukem 3D start logo (the game picked
                          is Duke Nukem 3D with the mod)
Menu entry: _Other/dnk-DN3D DukePlus.mgl (set name EDuke32_DUKEPLUS). The mod's
settings and saves are kept in its DukePlus/ folder by EDuke32.
