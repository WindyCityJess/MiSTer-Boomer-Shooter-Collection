#!/bin/bash
#
# Smash T.V. launcher (unofficial add-on to jfSW_MiSTer): danik_hybrid_ports
# (Scripts/danik_hybrid_ports.sh) runs it when the jfSW core is loaded with the
# set name jfSW_SMASHTV (the menu entry _Other/dnk-Smash TV.mgl), because this
# folder is named after that set, and stops it, with SIGTERM to the process
# group, when another core is loaded. It is jfSW's own launch script with the
# names changed: the core is still jfSW, the program is smashtv (Smash T.V.
# Enhanced by Meathax, https://github.com/meathax/smashport, built by the player
# from their own retail L8 ROM set; MiSTer front end by WindyCityJess with AI
# assistance), in a folder of its own.
#
# Laid out after the per-core handlers of MiSTer Frontier by MiSTer Organize
# (https://github.com/MiSTerOrganize/MiSTer_Frontier, GPL-3.0), with thanks
# for the inspiration. Licensed under the GPL-3.0.

CORE="jfSW"
SET="jfSW_SMASHTV"
GAMEDIR="/media/fat/games/dnk/$SET"
LOGDIR="/media/fat/logs/dnk/$SET"
LOG="$LOGDIR/smashtv.log"

cd "$GAMEDIR" || exit 1
mkdir -p "$LOGDIR" data

# Only once
exec 9> /tmp/smashtv.lock
flock -n 9 || exit 0

# Development: keep the core loaded without starting the game
[ -f /tmp/smashtv_nolaunch ] && exit 0

# FPGA settle after the core was just loaded
sleep 1

mv -f "$LOG" "$LOGDIR/smashtv.prev.log" 2>/dev/null
: > "$LOG"

# No program or no ROM set: say how to get them
if [ ! -x "$GAMEDIR/smashtv" ] || [ ! -f "$GAMEDIR/smashtv.zip" ]; then
    "$GAMEDIR/mh_message" --error "Smash T.V. is not set up.\nBuild the program from your own retail L8 ROM set with the port's\nbuild-tools/build_stv.sh and copy smashtv and smashtv.zip to\n${GAMEDIR#/media/fat/}/." >> "$LOG" 2>&1
    "$GAMEDIR/mh_message" --wait-reset >> "$LOG" 2>&1
    exit 0
fi

# What the game prints is kept in memory while it runs and goes to the log on the SD card when it has left (the card
# is mounted "sync": a line printed straight to it makes the game stand still while the card writes).
RUNLOG=/tmp/smashtv.log
: > "$RUNLOG"
savelog() {
    cat "$RUNLOG" >> "$LOG" 2>/dev/null
    : > "$RUNLOG"
}

export MISTER_HYBRID_CORE="$CORE"
export MISTER_HYBRID_SET="$SET"
export MISTER_HYBRID_JN="R,B,A,L,Y,X,Select,Start"
export HOME="$GAMEDIR"

# Exit code 43: the core was loaded again while the game ran; 44: the player reset the game.
# smashtv_env.sh (optional) may set STV_ARGS (--classic for the 4:3 arcade original) and the STV_* switches.
GAME=
RESET=
trap '[ -n "$GAME" ] && kill "$GAME" 2>/dev/null && wait "$GAME"; savelog; exit 0' TERM INT
while :; do
    export MISTER_HYBRID_RESET="$RESET"
    STV_ARGS=
    [ -f "$GAMEDIR/smashtv_env.sh" ] && . "$GAMEDIR/smashtv_env.sh"
    RESET=
    nice -n -20 taskset 0x03 "$GAMEDIR/smashtv" --rom="$GAMEDIR/smashtv.zip" --data="$GAMEDIR/data" $STV_ARGS >> "$RUNLOG" 2>&1 &
    GAME=$!
    wait "$GAME"
    RC=$?
    GAME=
    savelog
    grep -q "^$SET" /tmp/CORENAME 2>/dev/null || break
    if [ $RC -eq 44 ]; then
        RESET=1
        continue
    elif [ $RC -eq 43 ]; then
        sleep 1
        grep -q "^$SET" /tmp/CORENAME 2>/dev/null || break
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
