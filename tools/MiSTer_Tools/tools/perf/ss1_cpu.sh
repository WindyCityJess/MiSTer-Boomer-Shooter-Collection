#!/bin/sh
# ss1_cpu.sh [MHz|status|off]: the MiSTer's ARM clock for everything (menu, FPGA cores' Main, hybrid ports, Pinedra
# games), set once at start-up. Default 1000. Uses MiSTer's own frequency driver (module socfpga-cpufreq, kernel 6.18
# on: steps 400 / 800, behind "boost" 1000 / 1200) with the file order Pinedra's driver uses (catallo/pinedra-gpu,
# driver/src/cpu_clock.h, LGPL-3.0: governor userspace, boost on, highest clock allowed, sync, then the clock).
# 1200 froze this board (SuperStation one) both times it was tried: only 800 and 1000 are taken here.
#
# Guard: a marker on the SD card is written before the clock is raised and removed 60 s later. A start-up that finds
# the marker (the board froze or was switched off within that minute) leaves the clock alone and says so in the log;
# delete the marker to try again.
#
# Installed as /media/fat/Scripts/.ss1tool/cpu/ss1_cpu.sh, started from /media/fat/linux/user-startup.sh.
# MiSTer_Tools, WindyCityJess 2026-12-21. Developed with the assistance of AI.
D=/media/fat/Scripts/.ss1tool/cpu
P=/sys/devices/system/cpu/cpu0/cpufreq
B=/sys/devices/system/cpu/cpufreq/boost
LOG=/tmp/ss1_cpu.log
say() { echo "$(date '+%H:%M:%S') $*" | tee -a "$LOG"; }
now() { cat $P/cpuinfo_cur_freq 2>/dev/null; }

case "${1:-1000}" in
status) echo "clock $(now) kHz, governor $(cat $P/scaling_governor 2>/dev/null), boost $(cat $B 2>/dev/null), limit $(cat $P/scaling_max_freq 2>/dev/null)"; [ -e $D/trying ] && echo "marker present: the last try did not finish"; exit 0;;
off|800) want=800000;;
1000) want=1000000;;
*) echo "ss1_cpu.sh: 800, 1000, status or off"; exit 2;;
esac

[ -e $P/scaling_governor ] || modprobe -q socfpga-cpufreq
i=0; while [ ! -e $P/scaling_governor ] && [ $i -lt 50 ]; do usleep 10000; i=$((i + 1)); done
[ -e $P/scaling_governor ] || { say "no frequency driver (socfpga-cpufreq): the clock stays as it is"; exit 1; }
# a running Pinedra program owns the clock while it runs (its note): leave it
if [ -s /tmp/pinedra-cpu ]; then
    read base pid start < /tmp/pinedra-cpu
    [ -d "/proc/$pid" ] && { say "a Pinedra program (process $pid) holds the clock: left as it is"; exit 0; }
fi
cur=$(now)
[ "$cur" = "$want" ] && [ "$(cat $P/scaling_max_freq)" = "$want" ] && { say "already at $((want / 1000)) MHz"; exit 0; }

echo userspace > $P/scaling_governor
[ "$(cat $P/scaling_governor)" = userspace ] || { say "the governor userspace cannot be set"; exit 1; }
echo "$(now)" > $P/scaling_setspeed
if [ "$want" -gt 800000 ]; then
    if [ -e $D/trying ]; then say "marker $D/trying present: the last try at $((want / 1000)) MHz did not finish; the clock stays"; exit 1; fi
    mkdir -p $D; echo "$want $(date)" > $D/trying; sync
    echo 1 > $B
    echo $want > $P/scaling_max_freq
    i=0; while [ "$(cat $P/scaling_max_freq)" != "$want" ] && [ $i -lt 50 ]; do usleep 10000; i=$((i + 1)); done
    [ "$(cat $P/scaling_max_freq)" = "$want" ] || { echo 0 > $B; rm -f $D/trying; say "the limit could not be set"; exit 1; }
    sync
    echo $want > $P/scaling_setspeed
    (sleep 60; rm -f $D/trying; sync) > /dev/null 2>&1 &
else
    echo $want > $P/scaling_setspeed
    echo 0 > $B
    echo $want > $P/scaling_max_freq
fi
say "clock $(now) kHz (asked for $want)"
