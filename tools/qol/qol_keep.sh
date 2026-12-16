#!/bin/sh
# qol_keep.sh: settings a test changes are put back, whatever way the test ends (2026-12-16: a test left PowerSlave's
# OSD Game Speed at 200% once).
#   qol_keep.sh keep FILE...   save a copy of each file (once per test: a second keep of the same file is ignored)
#   qol_keep.sh restore        put every kept file back and forget them
# qol_run.sh and qol_step.sh call restore when they end (qol_run.sh also when it is interrupted). The copies are in
# /tmp/qol_keep, one per file, named by the file's path with / as %. MiSTer_Tools, WindyCityJess 2026-12-16.
# Developed with the assistance of AI.
K=/tmp/qol_keep
case "$1" in
keep)
    shift; mkdir -p $K
    for f in "$@"; do
        n=$K/$(echo "$f" | tr / %)
        [ -e "$n" ] && continue
        if [ -f "$f" ]; then cp -p "$f" "$n"; else : > "$n.absent"; fi
    done ;;
restore)
    [ -d $K ] || exit 0
    for n in $K/*; do
        [ -e "$n" ] || continue
        case "$n" in
        *.absent) f=$(basename "$n" .absent | tr % /); rm -f "$f" ;;
        *)        f=$(basename "$n" | tr % /); cp -p "$n" "$f" ;;
        esac
        echo "restored $f"; rm -f "$n"
    done ;;
*) echo "usage: qol_keep.sh keep FILE... | restore"; exit 2 ;;
esac
