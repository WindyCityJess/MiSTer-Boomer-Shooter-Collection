#!/bin/sh
# furylevel.sh "v l" ["v l" ...] : start Ion Fury at each volume/level (the core must be loaded,
# the launcher's game stopped) and print the level name and the cache / heap residency once the
# level's precache is done. The launcher's environment is reproduced from danik_hybrid_launch.sh.
GAMEDIR=/media/fat/games/dnk/EDuke32_FURY
cd "$GAMEDIR" || exit 1
export MISTER_HYBRID_CORE="EDuke32"
export MISTER_HYBRID_SET="EDuke32_FURY"
[ -f fury_env.sh ] && . ./fury_env.sh
export MISTER_HYBRID_JN="R,B,A,L,Y,X,Select,Start"
export HOME="$GAMEDIR" XDG_CONFIG_HOME="$GAMEDIR/config" XDG_DATA_HOME="$GAMEDIR/config"
for vl in "$@"; do
    set -- $vl
    L=/tmp/furylevel_$1_$2.log; : > $L
    nice -n -20 taskset 0x03 ${FURYBIN:-./fury} -usecwd -nosetup -v$1 -l$2 -s1 -q1 > $L 2>&1 &
    G=$!
    for i in $(seq 1 90); do sleep 1; grep -q 'Cache time' $L && break; kill -0 $G 2>/dev/null || break; done
    sleep 3
    echo "== v$1 l$2: $(grep -o 'Entering: .*' $L | head -1) ($(grep -o 'Cache time: [0-9]*ms' $L | head -1))"
    if kill -0 $G 2>/dev/null; then
        awk '/^[0-9a-f]+-[0-9a-f]+ /{ name=$6; if (name=="") name="[anon]"; cur=name } /^Rss:/{ rss[cur]+=$2 } /^Size:/{ size[cur]+=$2 }
             END { printf "   cache+anon rss %d kB (size %d kB), heap rss %d kB, total anon rss %d kB\n", rss["[anon]"], size["[anon]"], rss["[heap]"], rss["[anon]"]+rss["[heap]"] }' /proc/$G/smaps
        grep VmRSS /proc/$G/status | sed 's/^/   /'
        kill $G; wait $G 2>/dev/null
    else
        echo "   game ended early:"; tail -n 3 $L
    fi
    sleep 2
done
