Dark Forces on the MiSTer (ItsDanik's TheForceEngine core): WindyCityJess's build

The set is Danik's (/media/fat/games/dnk/TheForceEngine); only the engine binary changes here.
Source: ~/ionfury/third/TFE_MiSTer (WSL), https://github.com/ItsDanik/TheForceEngine_MiSTer with
submodule theforceengine (https://github.com/ItsDanik/TheForceEngine, branch mister) on
https://github.com/TheForceEngine/TheForceEngine. Built by build-tools/tfe_build.sh.

Changes (build-tools/patch_tfe_quickdet.py, 2026-11-24):
  L2 = the quick thermal detonator. Press: the detonator comes up armed; hold: it charges (the longer,
  the harder the throw, as the game does for Fire); release: the throw, and the weapon you had comes back
  three quarters of a second later. A tap on L2 lobs harder than a tap on Fire (least charge 75 of 116
  instead of 58). Alt Fire stays on L1.
games/dnk/TheForceEngine/TheForceEngine = the installed binary (stripped); symbols in
~/ionfury/third/TFE_MiSTer/build/mister/theforceengine.quickdet.sym.
