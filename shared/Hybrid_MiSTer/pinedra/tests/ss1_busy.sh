#!/bin/sh
# ss1_busy.sh [own marker name]: is the SS1 taken? Exit 0 and one line saying why when it is, exit 1 when it is free.
#
# Taken means one of:
#   - WindyCityJess's file says so: /tmp/ss1_inuse.jess or /media/fat/ss1_inuse.jess whose text starts with "Yes" (any case).
#     The file may always be there: "No" (or anything else, or no file) means WindyCityJess is not using the SS1 (WindyCityJess,
#     2026-12-16). JESS_FILES replaces the two paths.
#   - another /tmp/ss1_inuse.<name> file exists (a test session's marker; the caller's own name is left out)
#   - a core other than the menu is loaded
#   - Update All or a downloader runs
#   - the real pad (not a virtual one) sent events in the last PAD_SECONDS seconds (default 10; 0 skips the check;
#     needs padwatch.py next to this script or as /tmp/padwatch.py)
# Test tool of the collection, WindyCityJess.
own=$1
for f in ${JESS_FILES:-/tmp/ss1_inuse.jess /media/fat/ss1_inuse.jess}; do
    [ -f "$f" ] || continue
    case "$(head -c 16 "$f" | tr -d ' \t\r\n' | tr 'A-Z' 'a-z')" in yes*) echo "WindyCityJess is using the SS1 ($f says Yes)"; exit 0 ;; esac
done
for f in /tmp/ss1_inuse.*; do
    [ -e "$f" ] || continue
    case "$f" in */ss1_inuse.jess) continue ;; esac
    [ -n "$own" ] && [ "$f" = "/tmp/ss1_inuse.$own" ] && continue
    echo "marker $f"; exit 0
done
grep -qx MENU /tmp/CORENAME 2> /dev/null || { echo "core $(cat /tmp/CORENAME 2> /dev/null)"; exit 0; }
ps | grep -v grep | grep -q -e update_all -e downloader -e ucf.py -e pinedra_setup && { echo "an update is running"; exit 0; }
secs=${PAD_SECONDS:-10}
if [ "$secs" != 0 ]; then
    pw=$(dirname "$0")/padwatch.py; [ -f "$pw" ] || pw=/tmp/padwatch.py
    if [ -f "$pw" ]; then
        n=$(python3 "$pw" "$secs" | awk '/ real events /{n += $NF} END{print n + 0}')
        [ "$n" -gt 4 ] && { echo "the real pad is in use ($n events in $secs s)"; exit 0; }
    fi
fi
exit 1
