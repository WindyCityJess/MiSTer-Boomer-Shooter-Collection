#!/bin/bash
#
# Alien Trilogy launcher (unofficial add-on to jfSW_MiSTer): danik_hybrid_ports
# (Scripts/danik_hybrid_ports.sh) runs it when the jfSW core is loaded with the
# set name jfSW_ALIENTRI (the menu entry _Other/dnk-Alien Trilogy.mgl), because this
# folder is named after that set, and stops it, with SIGTERM to the process
# group, when another core is loaded. It is jfSW's own launch script with the
# names changed: the core is still jfSW, the program is alientrilogy (Alien Trilogy:
# Atlantean98 Enhanced Version by Atlantean / NobleElite,
# https://github.com/Atlantean98/Alien-Trilogy-Remastered, MIT, ported to the MiSTer by
# WindyCityJess with AI assistance), in a folder of its own.
#
# Laid out after the per-core handlers of MiSTer Frontier by MiSTer Organize
# (https://github.com/MiSTerOrganize/MiSTer_Frontier, GPL-3.0), with thanks
# for the inspiration. Licensed under the GPL-3.0.

CORE="jfSW"
SET="jfSW_ALIENTRI"
GAMEDIR="/media/fat/games/dnk/$SET"
LOGDIR="/media/fat/logs/dnk/$SET"
LOG="$LOGDIR/alientrilogy.log"
# The game's data (GameData/, from the player's PlayStation disc), settings and saved games: games/dnk/jfSW_ALIENTRI/
# on a USB drive if the player put the folder there (the first of usb0..usb7 that has it), else on the SD card. The
# game runs in that folder. Its program stays in GAMEDIR on the SD card: USB drives are mounted noexec.
DATADIR=$(for d in /media/usb[0-7]/games/dnk/"$SET" "$GAMEDIR"; do [ -d "$d/GameData" ] && { echo "$d"; break; }; done)
[ -n "$DATADIR" ] || DATADIR="$GAMEDIR"

cd "$DATADIR" || exit 1
mkdir -p "$LOGDIR" decompilation/user decompilation/reports

# Only once
exec 9> /tmp/alientrilogy.lock
flock -n 9 || exit 0

# Development: keep the core loaded without starting the game
[ -f /tmp/alientrilogy_nolaunch ] && exit 0

# FPGA settle after the core was just loaded
sleep 1

mv -f "$LOG" "$LOGDIR/alientrilogy.prev.log" 2>/dev/null
echo "Game data in $DATADIR" > "$LOG"

# No game data: say how to get it
if [ ! -f "$DATADIR/GameData/PS1/CD/SECT11/L111LEV.MAP" ]; then
    "$GAMEDIR/mh_message" --error "Alien Trilogy's game data was not found.\nImport your PlayStation disc (USA, SLUS-00007) with the port's\ntools/import_pc_ps1.py and copy GameData/ to\n${DATADIR#/media/fat/}/." >> "$LOG" 2>&1
    "$GAMEDIR/mh_message" --wait-reset >> "$LOG" 2>&1
    exit 0
fi

# What the game prints is kept in memory while it runs and goes to the log on the SD card when it has left (the card
# is mounted "sync": a line printed straight to it makes the game stand still while the card writes).
RUNLOG=/tmp/alientrilogy.log
: > "$RUNLOG"
savelog() {
    cat "$RUNLOG" >> "$LOG" 2>/dev/null
    : > "$RUNLOG"
}

export MISTER_HYBRID_CORE="$CORE"
export MISTER_HYBRID_SET="$SET"
export MISTER_HYBRID_JN="R,B,A,L,Y,X,Select,Start"
export HOME="$DATADIR"
export XDG_CONFIG_HOME="$DATADIR/config"
export XDG_DATA_HOME="$DATADIR/config"
export AT_ROOT="$DATADIR"

# Exit code 43: the core was loaded again while the game ran; 44: the player reset the game.
GAME=
RESET=
trap '[ -n "$GAME" ] && kill "$GAME" 2>/dev/null && wait "$GAME"; savelog; exit 0' TERM INT
while :; do
    export MISTER_HYBRID_RESET="$RESET"
    [ -f "$GAMEDIR/alientrilogy_env.sh" ] && . "$GAMEDIR/alientrilogy_env.sh"
    RESET=
    nice -n -20 taskset 0x03 "$GAMEDIR/alientrilogy" $AT_ARGS >> "$RUNLOG" 2>&1 &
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
