#!/bin/sh
# Carmageddon (Stainless, 1997) on the Pinedra GPU: the daemon starts this when Pinedra's core is loaded as
# "p_Carmageddon" (pinedra/cores.txt). The program is Dethrace, the open reimplementation of the game, with
# BRender's OpenGL driver drawing through fixed-function OpenGL 1.x in the game's 3dfx mode: WindyCityJess's port.
# It comes from its release when the game is installed (source.txt), beside this script.
#
# The data folder (settings.sh's pnd_data, /media/fat/games/pinedra/carmageddon unless Pinedra Collection moved it):
#   DATA/            the game's DATA folder, whole (GENERAL.TXT is in it); the game keeps its options and its saved
#                    games in it (DATA/OPTIONS.TXT, DATA/SAVEGAME)
#   MUSIC/           not needed: the CD's music as GOG has it, Track02.ogg to Track09.ogg
#   SPLATPAK/        the Splat Pack's DATA and MUSIC folders (splatpack.sh)
#   config/          Dethrace's own settings file
cd "$(dirname "$0")"
export LD_LIBRARY_PATH=/media/fat/pinedra/lib
[ -f /media/fat/pinedra/settings.sh ] && . /media/fat/pinedra/settings.sh "${PND_GAME:-carmageddon}"
PKG=$PWD
D=${pnd_data:-$PWD/data}
[ "${pnd_data_ok-1}" ] || exit 1
[ -x "$PKG/dethrace" ] || { echo "run.sh: the game's program is not installed ($PKG/dethrace)"; exit 1; }
# the Splat Pack (splatpack.sh) is a second game in a folder of its own, which the program takes by this name
if [ "${PND_GAME:-carmageddon}" = splatpack ]; then
    export DETHRACE_PND_GAME=SPLAT
    G=$D/SPLATPAK/DATA
    WHAT="the Splat Pack's DATA folder"
else
    export DETHRACE_PND_GAME=CARMA
    G=$D/DATA
    WHAT="Carmageddon's DATA folder"
fi
# what the game cannot start without, by name: the program ends with status 0 whatever went wrong, so a missing
# file would drop the player back into the menu without a word. PIXELMAP/SMOKE.PIX is of the 3dfx files, which the
# program draws with: a copy without them (the demo, a CD without the 3dfx patch) does not start
for f in GENERAL.TXT PIXELMAP/SMOKE.PIX RACES; do
    [ -e "$G/$f" ] || [ -e "$G/$(echo "$f" | tr 'A-Z' 'a-z')" ] ||
        { echo "run.sh: $f is missing in $G ($WHAT, whole, of the full game with its 3dfx files)"; exit 1; }
done
cd "$D" || exit 1
# the game says nothing when it cannot save: its folder for saved games is made where a copy came without it
mkdir -p config "$G/SAVEGAME"
# Dethrace keeps its settings below XDG_CONFIG_HOME: in the data folder, so that Move takes them along
export XDG_CONFIG_HOME="$D/config"
# the pad: the program puts Pinedra's buttons (A, B, X, Y, L, R, Select, Start, as MiSTer's own map has them) onto
# the game's: B accelerate, Y brake, A handbrake, X change view, L repair, R map, Select recover, Start pause. Any
# pad plays. The menus' buttons are an open point of the review: with MISTER_HYBRID_JN="B,Y,A,X,L,Select,R,Start"
# and DETHRACE_PND_PADMAP=0 (the reviewer's fix) a pad pressed through MiSTer's main program confirmed nothing in
# the menus on the SS1, and without them its first button confirmed; CARMAGEDDON_PAD=jn sets the two for a trial
if [ "${CARMAGEDDON_PAD:-}" = jn ]; then
    export MISTER_HYBRID_JN="B,Y,A,X,L,Select,R,Start"
    export DETHRACE_PND_PADMAP=0
fi
export MISTER_HYBRID_PND_ANYPAD=1
# Pinedra Collection's Show FPS
[ -z "$pnd_fps" ] || export MISTER_HYBRID_FPS=$pnd_fps
# vertical sync as the player set it in Pinedra Collection (on without a choice)
[ -z "$PND_VSYNC" ] || export DETHRACE_PND_VSYNC=$PND_VSYNC
# the 2D (HUD, pratcam, menus) from the game's 320 x 200 art over the 640 x 480 3D: 60 pictures a second in a race
# where the 640 x 480 art gives about 55. CARMAGEDDON_HUD=640 for the sharper 2D
case "${CARMAGEDDON_HUD:-320}" in 640) export DETHRACE_GL1_HUD_LOWRES=0 ;; *) export DETHRACE_GL1_HUD_LOWRES=1 ;; esac
exec env -u HOME -u XDG_DATA_HOME "$PKG/dethrace" --dir "$D" --opengl "$@"
