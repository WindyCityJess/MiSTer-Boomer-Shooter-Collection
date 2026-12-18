#!/bin/sh
# pnd_multi.sh LIST "T1 T2 ...": for each entry name in the file LIST, load it and take a screenshot at each of the
# times T (seconds after the load), moved to pinedra/cores.d/pictures/_multi/SLUG_T.png (out of the screenshots folder),
# then back to the menu. Stops as soon as the SS1 is taken (ss1_busy.sh) or the frontend stops taking commands.
# Log: _multi/multi.log. WindyCityJess.
LIST=$1
TIMES=${2:-8 14 20 30 45 60 90}
ME=thumbs
P=/media/fat/pinedra/cores.d/pictures/_multi
BUSY=/media/fat/games/dnk/ss1_busy.sh
mkdir -p "$P"
LOG=$P/multi.log
log() { echo "$(date +%H:%M:%S) $*" | tee -a "$LOG"; }
slug() { echo "$1" | sed -e 's/ (Pinedra)$//' | tr 'A-Z' 'a-z' | sed -e 's/[^a-z0-9][^a-z0-9]*/_/g' -e 's/^_//' -e 's/_$//'; }
trap 'rm -f /tmp/ss1_inuse.$ME' EXIT
trap 'exit 1' INT TERM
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
cp "$LIST" /tmp/pnd_multi.list
while IFS= read -r name; do
    [ -n "$name" ] || continue
    mgl="/media/fat/_Other/$name.mgl"
    [ -f "$mgl" ] || { log "SKIP no shortcut: $name"; continue; }
    if why=$(PAD_SECONDS=10 "$BUSY" $ME); then log "STOP the SS1 is taken: $why"; exit 2; fi
    touch /tmp/ss1_inuse.$ME
    s=$(slug "$name")
    d="/media/fat/screenshots/$name"
    log "load $name ($s)"
    cmd "load_core $mgl"
    t0=$(date +%s)
    for t in $TIMES; do
        now=$(( $(date +%s) - t0 ))
        [ $now -lt $t ] && sleep $(( t - now ))
        ls "$d" 2> /dev/null > /tmp/pnd_multi.before
        cmd screenshot
        sleep 4
        new=$(ls -t "$d"/*.png 2> /dev/null | head -1)
        if [ -n "$new" ] && ! grep -qxF "$(basename "$new")" /tmp/pnd_multi.before; then
            mv "$new" "$P/${s}_$t.png" && log "  shot ${s}_$t.png"
        else
            log "  NO SHOT at $t"
        fi
    done
    cmd "load_core /media/fat/menu.rbf"
    sleep 8
    rm -f /tmp/ss1_inuse.$ME
done < /tmp/pnd_multi.list
log "done"
