#!/bin/sh
# Console Mode art (QOL.txt "Launcher GUI Game Screenshot Thumbnail"): one screenshot of each _Other/dnk-*.mgl entry
# after it has booted (title, menu or demo), listed in art66.list as "MGL<TAB>screenshot". Resumable: an entry in
# art66.list is skipped. Stops between entries if the SS1 is busy, a marker is set or the real pad is in use.
L=/media/fat/qol_test/art66.list; touch $L
idle() {
    grep -qx MENU /tmp/CORENAME || { echo "STOP: busy $(cat /tmp/CORENAME)"; return 1; }
    ls /tmp/ss1_inuse.* >/dev/null 2>&1 && { echo "STOP: marker $(ls /tmp/ss1_inuse.*)"; return 1; }
    python3 /tmp/padwatch.py 4 | grep " real " | grep -v "events 0$" >/dev/null && { echo "STOP: real pad in use"; return 1; }
    return 0
}
ls /media/fat/_Other/ | grep '^dnk-.*\.mgl$' | grep -v 'MIDI Player' | while read m; do
    grep -qF "$m	" $L && continue
    idle || exit 1
    case "$m" in *Half-Life*|*"HL "*|*SiN*|*Turok*|*Alien*) w=60 ;; *) w=40 ;; esac
    s=$(/media/fat/qol_test/qol_run.sh "/media/fat/_Other/$m" $w "shot" 2>&1 | grep 'screen.png' | tail -1)
    echo "$m	$s" >> $L; echo "$m -> $s"
    sleep 2
done
echo "capture done: $(wc -l < $L) entries"
