#!/bin/bash
# A/B of the in-place sub-images on the SS1: Quake (QuakeSpasm) timedemo runs on the Pinedra core, without
# the vertical sync, alternating PND_SUB_INPLACE=0 (copy whole) and 1 (in place).
#   ss1_quake_ab.sh [DEMO] [ORDER] [EXTRA_CMDS]
# DEMO: demo1..demo3 (default demo3). ORDER: e.g. "0 1 1 0 0 1". EXTRA_CMDS: console commands run first.
# Output: /tmp/subcow/<n>_<mode>.log (the game's and the driver's lines) and .csv (PND_FRAMELOG).
# Run from the MiSTer menu only: it loads the Pinedra core under an unknown set name and goes back to the menu.
DEMO=${1:-demo3}
ORDER=${2:-0 1 1 0 0 1}
EXTRA=$3
MARK=/tmp/ss1_inuse.subcow
OUT=/tmp/subcow
Q=/media/fat/pinedra/quake

if /media/fat/games/dnk/ss1_busy.sh "$MARK"; then
    echo "SS1 busy, nothing started"
    exit 2
fi
: > "$MARK"
trap 'rm -f "$MARK"' EXIT
mkdir -p "$OUT"

cat > /tmp/p_subcow.mgl <<'EOF'
<mistergamedescription>
<rbf>pinedra/config/Pinedra Collection</rbf>
<setname>p_SubCow</setname>
</mistergamedescription>
EOF
echo "load_core /tmp/p_subcow.mgl" > /dev/MiSTer_cmd
for i in $(seq 1 30); do
    grep -qx p_SubCow /tmp/CORENAME && break
    sleep 1
done
if ! grep -qx p_SubCow /tmp/CORENAME; then
    echo "the Pinedra core did not load"
    exit 3
fi
sleep 6

n=0
for mode in $ORDER; do
    n=$((n + 1))
    tag=${n}_$mode
    rm -f "$OUT/$tag.csv"
    cd "$Q" || exit 4
    PND_VSYNC=0 PND_SUB_INPLACE=$mode PND_STATS=200 PND_SPLASH=0 PND_FRAMELOG="$OUT/$tag.csv" \
        ./run.sh ${EXTRA:+$EXTRA} +timedemo "$DEMO" > "$OUT/$tag.log" 2>&1 &
    pid=$!
    for i in $(seq 1 240); do
        grep -q 'frames .*seconds .*fps' "$OUT/$tag.log" && break
        kill -0 $pid 2>/dev/null || break
        sleep 1
    done
    sleep 1
    kill -TERM $pid 2>/dev/null
    for i in 1 2 3 4 5 6 7 8; do
        kill -0 $pid 2>/dev/null || break
        sleep 1
    done
    kill -KILL $pid 2>/dev/null
    wait $pid 2>/dev/null
    echo "run $tag: $(grep 'frames .*seconds .*fps' "$OUT/$tag.log" | tail -1)"
    sleep 2
done

echo "load_core /media/fat/menu.rbf" > /dev/MiSTer_cmd
sleep 4
echo "core now: $(cat /tmp/CORENAME)"
