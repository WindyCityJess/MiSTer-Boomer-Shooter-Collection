#!/bin/bash
#
# Alien Resurrection launcher (unofficial add-on to jfSW_MiSTer): danik_hybrid_ports
# (Scripts/danik_hybrid_ports.sh) runs it when the jfSW core is loaded with the
# set name jfSW_ALIENRES (the menu entry _Other/dnk-AlienResurrection.mgl),
# because this folder is named after that set, and stops it, with SIGTERM to the
# process group, when another core is loaded. It is jfSW's own launch script with
# the names changed: the core is still jfSW, the program is alienres (the PS1
# game Alien Resurrection on DiegoDeDios/AlienReRecomp, MIT, with a MiSTer front
# end; WindyCityJess, developed with the assistance of AI), in a folder of its own.
#
# Laid out after the per-core handlers of MiSTer Frontier by MiSTer Organize
# (https://github.com/MiSTerOrganize/MiSTer_Frontier, GPL-3.0), with thanks
# for the inspiration. Licensed under the GPL-3.0.

CORE="jfSW"
SET="jfSW_ALIENRES"
GAMEDIR="/media/fat/games/dnk/$SET"
LOGDIR="/media/fat/logs/dnk/$SET"
LOG="$LOGDIR/alienres.log"
# The disc image, memory cards and the quick save: games/dnk/jfSW_ALIENRES/ on a
# USB drive if the player put the folder there, else on the SD card. The game
# runs in that folder; its program stays in GAMEDIR on the SD card (USB drives
# are mounted noexec).
DATADIR=$(for d in /media/usb[0-7]/games/dnk/"$SET" "$GAMEDIR"; do [ -d "$d" ] && { echo "$d"; break; }; done)

cd "$DATADIR" || exit 1
mkdir -p "$LOGDIR" saves

# Only once
exec 9> /tmp/alienres.lock
flock -n 9 || exit 0

# Development: keep the core loaded without starting the game
[ -f /tmp/alienres_nolaunch ] && exit 0

# FPGA settle after the core was just loaded
sleep 1

mv -f "$LOG" "$LOGDIR/alienres.prev.log" 2>/dev/null
echo "Game data in $DATADIR" > "$LOG"

# What the game prints is kept in memory while it runs and goes to the log on
# the SD card every 20 seconds and when it has left (the card is mounted
# "sync"; a power cut or reset loses at most the last 20 seconds).
RUNLOG=/tmp/alienres.log
: > "$RUNLOG"
savelog() {
    cat "$RUNLOG" >> "$LOG" 2>/dev/null
    : > "$RUNLOG"
}

export MISTER_HYBRID_CORE="$CORE"
export MISTER_HYBRID_SET="$SET"
export MISTER_HYBRID_JN="R,B,A,L,Y,X,Select,Start"
export HOME="$DATADIR"
export ALIENRES_SAVE_DIR="$DATADIR/saves"

# Exit codes: 42 start again (list), 43 the core was loaded again, 44 reset.
GAME=
RESET=
FLUSH=
trap '[ -n "$FLUSH" ] && kill "$FLUSH" 2>/dev/null; [ -n "$GAME" ] && kill "$GAME" 2>/dev/null && wait "$GAME"; savelog; exit 0' TERM INT
while :; do
    export MISTER_HYBRID_RESET="$RESET"
    # the set's switches (ALIENRES_ARGS e.g. "--skip-intro", ALIENRES_FPSLOG=1), read at every start
    [ -f "$GAMEDIR/alienres_env.sh" ] && . "$GAMEDIR/alienres_env.sh"
    RESET=
    [ -n "$ALIENRES_CORE" ] && ulimit -c unlimited
    nice -n -20 taskset 0x03 "$GAMEDIR/alienres" --disc "$DATADIR" $ALIENRES_ARGS >> "$RUNLOG" 2>&1 &
    GAME=$!
    ( while sleep 20; do savelog; done ) &
    FLUSH=$!
    wait "$GAME"
    RC=$?
    GAME=
    kill "$FLUSH" 2>/dev/null
    FLUSH=
    savelog
    grep -q "^$SET" /tmp/CORENAME 2>/dev/null || break
    if [ $RC -eq 44 ]; then
        RESET=1
        continue
    elif [ $RC -eq 43 ]; then
        sleep 1
        grep -q "^$SET" /tmp/CORENAME 2>/dev/null || break
        continue
    elif [ $RC -eq 42 ]; then
        continue
    fi
    if [ $RC -ne 0 ] && ! "$GAMEDIR/mh_message" --shown >> "$LOG" 2>&1; then
        "$GAMEDIR/mh_message" --error "The game stopped unexpectedly (exit code $RC).\nIts log: ${LOG#/media/fat/}" >> "$LOG" 2>&1
        sleep 0.1
    fi
    if "$GAMEDIR/mh_message" --shown >> "$LOG" 2>&1; then
        "$GAMEDIR/mh_message" --wait-reset >> "$LOG" 2>&1
        if [ $? -eq 44 ]; then
            RESET=1
            continue
        fi
    else
        echo "load_core /media/fat/menu.rbf" > /dev/MiSTer_cmd
    fi
    break
done
