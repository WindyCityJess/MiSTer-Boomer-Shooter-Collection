#!/bin/sh
# memsurvey.sh <prog> : the program's memory by mapping, the box's biggest processes, free memory
P=$(pidof $1); [ -z "$P" ] && { echo "$1 not running"; exit 1; }
echo "== $1 pid $P"
/tmp/memmap.sh $P
echo "== processes by RSS (kB)"
for p in /proc/[0-9]*; do
  r=$(awk '/VmRSS/{print $2}' $p/status 2>/dev/null)
  [ -n "$r" ] && echo "$r $(cat $p/comm)"
done | sort -rn | head -8
echo "== free"
free -m
echo "== launcher args"
grep -n 'fury\b\|ARGS\|env.sh\|exec \|taskset' /media/fat/games/dnk/EDuke32_FURY/danik_hybrid_launch.sh | head -12
echo "== def cachesize"
grep -n -i 'cachesize' /media/fat/games/dnk/EDuke32_FURY/*.def 2>/dev/null | head
ls -la /media/fat/games/dnk/EDuke32_FURY/fury.grp
