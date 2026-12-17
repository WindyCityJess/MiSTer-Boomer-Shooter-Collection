#!/bin/sh
# Carmageddon: Splat Pack on the Pinedra GPU core: the Carmageddon entry's script with the Splat Pack's data
# (games/dnk/Dethrace/SPLATPAK). Installed as games/dnk/Dethrace/pinedra/run_splat.sh; its line in
# pinedra/cores.d/boomer_shooter_collection.txt is "Carmageddon Splat (Pinedra)" (a longer name did not start). WindyCityJess, 2026-12-16.
export DETHRACE_PND_GAME=SPLAT
exec /bin/sh /media/fat/games/dnk/Dethrace/pinedra/run.sh
