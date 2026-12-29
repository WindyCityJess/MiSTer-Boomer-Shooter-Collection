#!/bin/sh
# Blood (Monolith's shooter of 1997) on the Pinedra GPU: the daemon starts this when Pinedra's core is loaded as
# "p_Blood" (pinedra/cores.txt). The program is NBlood with Polymost on fixed-function OpenGL 1.x, WindyCityJess's
# port; it comes from its release when the game is installed (source.txt), beside this script. Arguments go to the
# engine.
#
# The data folder (settings.sh's pnd_data, /media/fat/games/pinedra/blood unless Pinedra Collection moved it):
#   BLOOD.RFF, SOUNDS.RFF, GUI.RFF, SURFACE.DAT, BLOOD.INI, TILES000.ART to TILES017.ART
#                 the player's own files (One Unit Whole Blood: GOG's or the CD's)
#   blood02.ogg to blood09.ogg   not needed: the CD's music, a file a track; without them the game plays its MIDI music
#   cryptic/      Cryptic Passage's files (cryptic.sh)
#   pinedra/      what the game writes: nblood.cfg, its saved games, its screenshots (pinedra-cp/ for Cryptic Passage)
cd "$(dirname "$0")"
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_GAME:-blood}"
PKG=$PWD
D=${pnd_data:-$PWD/data}
[ "${pnd_data_ok-1}" ] || exit 1
[ -x "$PKG/nblood" ] || { echo "run.sh: the game's program is not installed ($PKG/nblood)"; exit 1; }
[ -f "$D/BLOOD.RFF" ] || [ -f "$D/blood.rff" ] ||
    { echo "run.sh: no game files in $D (BLOOD.RFF and the other files of One Unit Whole Blood)"; exit 1; }
# Cryptic Passage (cryptic.sh): its files from cryptic/ before the game's, its own episode list, its own saved games
HOME_DIR=pinedra
if [ "${PND_GAME:-blood}" = cryptic ]; then
    [ -f "$D/cryptic/CRYPTIC.INI" ] || [ -f "$D/cryptic/cryptic.ini" ] ||
        { echo "run.sh: no Cryptic Passage files in $D/cryptic (CRYPTIC.INI and the other files of the add-on)"; exit 1; }
    set -- "-j=$D/cryptic" -ini CRYPTIC.INI "$@"
    HOME_DIR=pinedra-cp
fi
# what the game writes goes into a folder of its own in the data folder, so that Move takes it along
S=$D/${BLOOD_HOME:-$HOME_DIR}
mkdir -p "$S" && cd "$S" || exit 1
# the game writes its own sound through SDL: the library's audio thread stays off; any pad plays; no intro of the
# library's own (the start animation is the driver's, and the player's choice in Pinedra Collection)
export MISTER_HYBRID_PND_AUDIO=off
export MISTER_HYBRID_PND_ANYPAD=1
export MISTER_HYBRID_NOINTRO=1
# the size Polymost draws at, Pinedra Collection's at every start (640 x 480 without), 32 bits a pixel (8 would be
# the software renderer), as a window: on the Pinedra GPU a window is the screen
W=${pnd_w:-640}
H=${pnd_h:-480}
export PND_MODE=${W}x$H
CFG=nblood.cfg
[ -f $CFG ] || printf '[Screen Setup]\nScreenBPP = 32\nScreenHeight = %s\nScreenMode = 0\nScreenWidth = %s\n' "$H" "$W" > $CFG
sed -i -e "s/^ScreenWidth = .*/ScreenWidth = $W/" -e "s/^ScreenHeight = .*/ScreenHeight = $H/" \
    -e "s/^ScreenBPP = .*/ScreenBPP = 32/" -e "s/^ScreenMode = .*/ScreenMode = 0/" $CFG
# the renderer's settings at every start: nearest texels as the game was drawn, nothing loaded ahead and no texture
# cache on the card (memory, and the card's wear), no voxel models unless BLOOD_VOXELS=1
cat > autoexec.cfg << EOF
r_texfilter 0
r_precache 0
r_usetileshades 0
r_texcache 0
r_detailmapping 0
r_glowmapping 0
r_voxels ${BLOOD_VOXELS:-0}
r_useindexedcolortextures 0
EOF
[ -z "$pnd_fps" ] || echo "r_showfps $pnd_fps" >> autoexec.cfg
[ -z "$PND_VSYNC" ] || echo "r_swapinterval $PND_VSYNC" >> autoexec.cfg
[ -z "$PND_HZ" ] || echo "r_maxfps 0" >> autoexec.cfg
# the engine looks for its files in the data folder and in the package's (nblood.pk3), and writes into this one.
# Without HOME it keeps nothing outside the data folder
exec env -u HOME -u XDG_DATA_HOME "$PKG/nblood" -usecwd "-j=$D" "-j=$PKG" ${BLOOD_ARGS:-} "$@"
