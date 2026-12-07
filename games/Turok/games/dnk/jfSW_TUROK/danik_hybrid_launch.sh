#!/bin/bash
#
# Turok: Dinosaur Hunter launcher (unofficial add-on to jfSW_MiSTer): danik_hybrid_ports
# (Scripts/danik_hybrid_ports.sh) runs it when the jfSW core is loaded with the
# set name jfSW_TUROK (the menu entry _Other/dnk-Turok.mgl), because this
# folder is named after that set, and stops it, with SIGTERM to the process
# group, when another core is loaded. It is jfSW's own launch script with the
# names changed: the core is still jfSW, the program is turok (turok-port, the
# PC port of the Nintendo 64 engine source, with a software rasterizer for the
# hybrid SDL), in a folder of its own. The Turok core of its own (Turok/core)
# takes over once it is built with Quartus; until then the jfSW core hosts it.
#
# Laid out after the per-core handlers of MiSTer Frontier by MiSTer Organize
# (https://github.com/MiSTerOrganize/MiSTer_Frontier, GPL-3.0), with thanks
# for the inspiration. Licensed under the GPL-3.0.

CORE="jfSW"
SET="jfSW_TUROK"
GAMEDIR="/media/fat/games/dnk/$SET"
LOGDIR="/media/fat/logs/dnk/$SET"
LOG="$LOGDIR/turok.log"
# The game's data, settings and saved games: games/dnk/jfSW_TUROK/ on a USB drive
# if the player put the folder there (the first of usb0..usb7 that has it,
# as Main_MiSTer looks for a core's games there before the SD card), else on
# the SD card. The game runs in that folder. Its programs stay in GAMEDIR on
# the SD card, where Downloader installs them: USB drives are mounted noexec.
DATADIR=$(for d in /media/usb[0-7]/games/dnk/"$SET" "$GAMEDIR"; do [ -d "$d" ] && { echo "$d"; break; }; done)

cd "$DATADIR" || exit 1
mkdir -p "$LOGDIR" config saves

# Only once
exec 9> /tmp/turok.lock
flock -n 9 || exit 0

# Development: keep the core loaded without starting the game
[ -f /tmp/turok_nolaunch ] && exit 0

# FPGA settle after the core was just loaded
sleep 1

mv -f "$LOG" "$LOGDIR/turok.prev.log" 2>/dev/null
echo "Game data in $DATADIR" > "$LOG"

# What the game prints is kept in memory while it runs and goes to the log on
# the SD card when it has left. The card is mounted "sync": a line printed
# straight to it is a write that waits for the card, about 9ms in which the
# game stands still. (A game that is still running when the MiSTer is
# switched off leaves no log of that run.)
RUNLOG=/tmp/turok.log
: > "$RUNLOG"
savelog() {
    cat "$RUNLOG" >> "$LOG" 2>/dev/null
    : > "$RUNLOG"
}

# For the hybrid core drivers in the binary: which core to attach to and its
# default button mapping ("jn" in core/jfSW.sv; the game reads it to find the
# pad's A, B, X, Y, L, R, Select and Start among the core's buttons)
export MISTER_HYBRID_CORE="$CORE"
# the game to start, whatever was loaded: this folder has only Turok
export MISTER_HYBRID_SET="$SET"
# the set's eduke32_env.sh (MISTER_HYBRID_* and TUROK_* switches) is read in the loop below, at every start
export MISTER_HYBRID_JN="R,B,A,L,Y,X,Select,Start"
# Everything the game writes stays in its folder (turok.cfg, saves, the crash log)
export HOME="$DATADIR"
export XDG_CONFIG_HOME="$DATADIR/config"
export XDG_DATA_HOME="$DATADIR/config"

# The game's data is the retail Nintendo 64 ROM (Turok: Dinosaur Hunter, USA,
# version 1.2: baserom.us.v12.z64), in this folder. Without it the game would
# look for the developers' cartdata.dat and give up: say so on the core's
# picture instead (the hybrid ports' rule for missing files).
ROM=$(ls "$DATADIR"/*.z64 "$DATADIR"/*.n64 "$DATADIR"/*.v64 2>/dev/null | head -n 1)
if [ -z "$ROM" ]; then
    echo "No ROM in $DATADIR" >> "$LOG"
    "$GAMEDIR/mh_message" --error "Turok needs its Nintendo 64 ROM:\nbaserom.us.v12.z64 (USA, version 1.2)\nin games/dnk/jfSW_TUROK/" >> "$LOG" 2>&1
    "$GAMEDIR/mh_message" --wait-reset >> "$LOG" 2>&1
    echo "load_core /media/fat/menu.rbf" > /dev/MiSTer_cmd
    exit 0
fi
export TUROK_ROM="$ROM"
echo "ROM: $ROM" >> "$LOG"

# Both CPUs: the game takes CPU0 (better DDR3 bandwidth, Main_MiSTer lives on
# CPU1) and runs audio and the frame copy on CPU1. Everything else on the
# MiSTer (scripts, daemons, interrupts) lands on CPU0 as well: without the
# higher priority the game waits for it a quarter of the time and misses fields.
# Exit code 42: the player quit a game picked from a list (MH_UI_Menu), start
# again to show the list. Exit code 43: the core was loaded again while the
# game ran (MH_CoreReloaded), start again once it has settled, unless it was
# another core after all. Exit code 44: the player reset the game (the USER
# button or the OSD's Reset line, host version 18; MH_EXIT_RESET), start the
# same game again at once (MISTER_HYBRID_RESET: the library picks the game it
# picked before, from the list too).
GAME=
RESET=
# The game must not outlive us: on SIGTERM it saves its settings and quits
trap '[ -n "$GAME" ] && kill "$GAME" 2>/dev/null && wait "$GAME"; savelog; exit 0' TERM INT
while :; do
    export MISTER_HYBRID_RESET="$RESET"
    # the set's switches, read at every start: a Reset or a reload from the
    # menu starts the game again in here and picks up an edit
    [ -f "$GAMEDIR/eduke32_env.sh" ] && . "$GAMEDIR/eduke32_env.sh"
    RESET=
    # GAME: its command line (where it finds data, settings and saved games:
    # DATADIR, the current folder; what came with the port, libraries the game
    # loads among them: GAMEDIR)
    nice -n -20 taskset 0x03 "$GAMEDIR/turok" >> "$RUNLOG" 2>&1 &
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
    elif [ $RC -eq 42 ]; then
        continue
    fi
    # A game that left with an error (one that crashed: 128 + the signal) and
    # put no message up says so on the core's picture (./mh_message, host
    # version 13). A message stays there until the player leaves the core, or
    # resets the game, which starts it again. Else back to the MiSTer menu.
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
