#!/bin/sh
# pnd_titles.sh [WAIT] [name filter]: for each of our Pinedra entries (pinedra/cores.d/boomer_shooter_collection.txt), load it,
# wait WAIT seconds (default 30) for its title screen, take MiSTer's screenshot (pinedra_shot.py makes it the core's
# picture), copy it to pinedra/cores.d/pictures/_new/SLUG.png and go back to the menu. Stops as soon as the SS1 is taken
# (ss1_busy.sh). Log: /media/fat/pinedra/cores.d/pictures/_new/titles.log. WindyCityJess.
WAIT=${1:-30}
FILTER=${2:-}
ME=thumbs
P=/media/fat/pinedra/cores.d/pictures/_new
BUSY=/media/fat/games/dnk/ss1_busy.sh
mkdir -p "$P"
LOG=$P/titles.log
log() { echo "$(date +%H:%M:%S) $*" | tee -a "$LOG"; }
slug() { echo "$1" | sed -e 's/ (Pinedra)$//' | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//'; }
trap 'rm -f /tmp/ss1_inuse.$ME' EXIT
trap 'exit 1' INT TERM
# a command to the frontend; stops the run if nothing reads it within 15 s (the frontend is busy or gone)
cmd() {
    ( echo "$1" > /dev/MiSTer_cmd ) &
    c=$!
    for i in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15; do
        kill -0 $c 2> /dev/null || return 0
        sleep 1
    done
    kill $c 2> /dev/null
    log "STOP the frontend does not take commands ($1)"
    exit 3
}
grep -v '^#' /media/fat/pinedra/cores.d/boomer_shooter_collection.txt | cut -d'|' -f1 | grep . > /tmp/pnd_titles.list
while IFS= read -r name; do
    [ -n "$FILTER" ] && ! echo "$name" | grep -qi -- "$FILTER" && continue
    mgl="/media/fat/_Other/$name.mgl"
    [ -f "$mgl" ] || { log "SKIP no shortcut: $name"; continue; }
    if why=$(PAD_SECONDS=10 "$BUSY" $ME); then log "STOP the SS1 is taken: $why"; exit 2; fi
    touch /tmp/ss1_inuse.$ME
    s=$(slug "$name")
    d="/media/fat/screenshots/$name"
    before=$(ls "$d" 2> /dev/null | wc -l)
    log "load $name ($s)"
    cmd "load_core $mgl"
    sleep "$WAIT"
    cmd screenshot
    sleep 6
    new=$(ls -t "$d"/*.png 2> /dev/null | head -1)
    if [ -n "$new" ] && [ "$(ls "$d" | wc -l)" -gt "$before" ]; then
        cp "$new" "$P/$s.png" && log "  shot $s.png"
    else
        log "  NO SHOT for $name"
    fi
    cmd "load_core /media/fat/menu.rbf"
    sleep 8
    rm -f /tmp/ss1_inuse.$ME
done < /tmp/pnd_titles.list
log "done"
