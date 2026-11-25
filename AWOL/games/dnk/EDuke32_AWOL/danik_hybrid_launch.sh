#!/bin/bash
#
# AWOL launcher (unofficial add-on to EDuke32_MiSTer). danik_hybrid_ports
# (Scripts/danik_hybrid_ports.sh) runs it when the EDuke32 core is loaded with
# the set name EDuke32_AWOL (the menu entry _Other/dnk-AWOL.mgl), because
# this folder is named after that set, and stops it, with SIGTERM to the
# process group, when another core is loaded. It is EDuke32's own launch
# script with the names changed: the core is still EDuke32, the program is
# "eduke32" (EDuke32 with the MiSTer changes of the Ion Fury add-on), and
# the game runs in games/dnk/EDuke32_AWOL/.
#
# Laid out after the per-core handlers of MiSTer Frontier by MiSTer Organize
# (https://github.com/MiSTerOrganize/MiSTer_Frontier, GPL-3.0), with thanks
# for the inspiration. Licensed under the GPL-3.0.

CORE="EDuke32"
SET="EDuke32_AWOL"
GAMEDIR="/media/fat/games/dnk/EDuke32_AWOL"
LOGDIR="/media/fat/logs/dnk/EDuke32_AWOL"
LOG="$LOGDIR/awol.log"
# The game's data, settings and saved games: games/dnk/EDuke32/ on a USB drive
# if the player put the folder there (the first of usb0..usb7 that has it,
# as Main_MiSTer looks for a core's games there before the SD card), else on
# the SD card. The game runs in that folder. Its programs stay in GAMEDIR on
# the SD card, where Downloader installs them: USB drives are mounted noexec.
DATADIR=$(for d in /media/usb[0-7]/games/dnk/EDuke32_AWOL "$GAMEDIR"; do [ -d "$d" ] && { echo "$d"; break; }; done)

cd "$DATADIR" || exit 1
# EDuke32 keeps its settings and saved games in the folder itself (-usecwd)
mkdir -p "$LOGDIR"

# Only once
exec 9> /tmp/awol.lock
flock -n 9 || exit 0

# Development: keep the core loaded without starting the game
[ -f /tmp/awol_nolaunch ] && exit 0

# FPGA settle after the core was just loaded
sleep 1

mv -f "$LOG" "$LOGDIR/awol.prev.log" 2>/dev/null
echo "Game data in $DATADIR" > "$LOG"

# What the game prints is kept in memory while it runs and goes to the log on
# the SD card when it has left. The card is mounted "sync": a line printed
# straight to it is a write that waits for the card, about 9ms in which the
# game stands still. (A game that is still running when the MiSTer is
# switched off leaves no log of that run.)
RUNLOG=/tmp/awol.log
: > "$RUNLOG"
savelog() {
    cat "$RUNLOG" >> "$LOG" 2>/dev/null
    : > "$RUNLOG"
}

# For the hybrid core drivers in the binary: which core to attach to and its
# default button mapping ("jn" in core/EDuke32.sv)
export MISTER_HYBRID_CORE="$CORE"
# the game to start, whatever was loaded: AWOL
export MISTER_HYBRID_SET="$SET"
# the set's eduke32_env.sh (MISTER_HYBRID_* switches) is read in the loop below, at every start
export MISTER_HYBRID_JN="R,B,A,L,Y,X,Select,Start"
# Everything the game writes stays in its folder
export HOME="$DATADIR"
export XDG_CONFIG_HOME="$DATADIR/config"
export XDG_DATA_HOME="$DATADIR/config"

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
# MiSTer: the USB controller interrupts ~8000 times a second (dwc2
# frame interrupts) and interrupts land on CPU0, the game's core. The USB, SD
# card and network interrupts go to CPU1 while the game runs (frame time
# 193 -> 164 ms measured) and back to both CPUs when this script ends.
mister_irqs=$(awk -F: '/dwc2|dw-mci|eth0/ {print $1+0}' /proc/interrupts)
mister_irq_cpus() { for i in $mister_irqs; do echo "$1" > "/proc/irq/$i/smp_affinity" 2>/dev/null; done; }
mister_irq_cpus 2
trap 'mister_irq_cpus 3' EXIT
# The GRP is a zip with its ART (tiles000.art, 347 MB) deflated: the game
# inflated the whole of it at every start (15 s of the 35 s start, 2026-11-18)
# and kept a compressed copy in memory. A loose tiles000.art in the game's
# folder comes before the GRP's entry and is read on demand instead: it is
# unpacked here once, when it is missing or older than the GRP (about a
# minute, with a message on the screen).
if [ ! -s "$DATADIR/tiles000.art" ] || [ "$DATADIR/awol.grp" -nt "$DATADIR/tiles000.art" ]; then
    "$GAMEDIR/mh_message" "Unpacking the game's tiles, once: about a minute..." >> "$LOG" 2>&1
    echo "unpacking tiles000.art from awol.grp" >> "$LOG"
    # into a folder of its own, then renamed: a half-written tiles000.art must never be seen
    rm -rf "$DATADIR/.unpack"; mkdir -p "$DATADIR/.unpack"
    if unzip -o -q "$DATADIR/awol.grp" tiles000.art -d "$DATADIR/.unpack" >> "$LOG" 2>&1        && mv -f "$DATADIR/.unpack/tiles000.art" "$DATADIR/tiles000.art"; then
        touch "$DATADIR/tiles000.art"
    else
        rm -f "$DATADIR/tiles000.art"
        echo "unpacking failed: the game inflates the ART at every start" >> "$LOG"
    fi
    rm -rf "$DATADIR/.unpack"
    "$GAMEDIR/mh_message" --clear >> "$LOG" 2>&1
fi
GAME=
RESET=
# The game must not outlive us: on SIGTERM it saves its settings and quits
trap '[ -n "$GAME" ] && kill "$GAME" 2>/dev/null && wait "$GAME"; savelog; exit 0' TERM INT
while :; do
    export MISTER_HYBRID_RESET="$RESET"
    # the set's switches, read at every start: a Reset or a reload from the
    # menu starts the game again in here and picks up an edit (2026-11-18)
    [ -f "$GAMEDIR/eduke32_env.sh" ] && . "$GAMEDIR/eduke32_env.sh"
    RESET=
    # The GRP files, settings (eduke32.cfg, settings.cfg) and saved games in
    # DATADIR, the current folder (-usecwd: not in $HOME/.config/eduke32)
    nice -n -20 taskset 0x03 "$GAMEDIR/eduke32" -usecwd -nosetup -mh mister/awol_mister.def >> "$RUNLOG" 2>&1 &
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
