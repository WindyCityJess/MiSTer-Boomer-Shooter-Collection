#!/bin/bash
# gc_maps.sh [MAP...]: every map no other run reaches, loaded once on the SS1 through gc_test.sh: the demo levels
# (single player) and the multiplayer maps (+maxplayers 2). Per map: a screenshot at 40 s, "running at the end" or
# not, the log's crash and missing-file lines; a summary at the end. Results in the scratchpad given as GC_OUT.
# WindyCityJess, 2026-12-19. Written with the assistance of AI.
export SSH_ASKPASS="$USERPROFILE/.ssh/ss1_askpass.cmd" SSH_ASKPASS_REQUIRE=force DISPLAY=x
S=/c/Windows/System32/OpenSSH; H=root@192.168.1.111
HERE=$(cd "$(dirname "$0")" && pwd); R=$(cd "$HERE/../../.." && pwd)
OUT=${GC_OUT:?GC_OUT: a folder for the results}
SP="demo6 demo6a demo7 MAYAN0A MAYAN0B"
MP="frontier highnoon meltdown rusted takeoff amityhouse amusing amuspark command complex compound cowboy factory gallerys madhouse moon_sniper oneonone outlaw prkdeck pyramid shoot sports_center storm trap2"
MAPS=${*:-$SP $MP}
$S/scp.exe -q "$R/shared/Hybrid_MiSTer/pinedra/tests/ss1_busy.sh" "$HERE/gc_test.sh" $H:/tmp/
mkdir -p "$OUT"; : > "$OUT/summary.txt"
for m in $MAPS; do
    case " $SP " in *" $m "*) args="+map $m" ;; *) args="+maxplayers 2 +map $m" ;; esac
    $S/ssh.exe $H "sh /tmp/gc_test.sh map_$m \"40\" $args" > /dev/null 2>&1
    mkdir -p "$OUT/$m"; $S/scp.exe -q -r "$H:/tmp/gc/map_$m/*" "$OUT/$m/" 2> /dev/null
    log="$OUT/$m/xash3d_pinedra.log"
    run=$(grep -q "running at the end" "$OUT/$m/t.txt" 2> /dev/null && echo running || echo STOPPED)
    crash=$(sed 's/\x1b\[[0-9;]*m//g' "$log" 2> /dev/null | grep -c -i "Crash: signal\|Host_Error\|Sys_Error")
    miss=$(sed 's/\x1b\[[0-9;]*m//g' "$log" 2> /dev/null | grep -i "could not load\|couldn't\|missing" | grep -v -i "null.spr\|null.mdl\|save data file\|localize\|textures file" | sed 's/^\[[0-9:]*\] //' | sort -u | head -3 | tr '\n' ';')
    printf '%-14s %-8s crash:%s %s\n' "$m" "$run" "$crash" "$miss" | tee -a "$OUT/summary.txt"
done
