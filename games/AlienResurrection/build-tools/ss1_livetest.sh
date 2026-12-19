#!/bin/sh
# Alien Resurrection's live pad test on the SS1 (WindyCityJess, 2026-12-12, developed with the assistance of AI):
# a virtual pad through Main_MiSTer (pad_mapping_test.py in /tmp) presses every face button, Select, the d-pad and
# Start in play, looks up with the right stick and presses R3; the game logs what reached it (ALIENRES_PADLOG) and
# writes a picture every 30 frames. Only on a free SS1: MENU, no other session's marker, no update running; our
# marker is set before anything else and removed at the end. Exit 2 = SS1 busy (nothing done).
G=/media/fat/games/dnk/jfSW_ALIENRES
grep -qx MENU /tmp/CORENAME || exit 2
ls /tmp/ss1_inuse.* >/dev/null 2>&1 && exit 2
ps w | grep -E "update_all|downloader|ucf\.py|update_all_check_first|pinedra_setup|pinedra_install" | grep -v grep >/dev/null && exit 2
touch /tmp/ss1_inuse.alienres
# a build staged in /tmp goes in now (the previous one kept as .prev)
if [ -f /tmp/alienres.new ]; then
    cp $G/alienres $G/alienres.prev
    mv /tmp/alienres.new $G/alienres
    chmod +x $G/alienres
fi
# the set's input map for the 8BitDo Pro 2 (D-input), staged in /tmp: Main_MiSTer reads it when the set loads
M=jfSW_ALIENRES_input_2dc8_6006_v3.map
if [ -f /tmp/$M ]; then
    mv /tmp/$M /media/fat/config/inputs/$M
fi
cat > $G/alienres_env.sh <<'EOF'
export ALIENRES_ARGS="--skip-intro"
export ALIENRES_PADLOG=1
export ALIENRES_SHOTEVERY=2300:30
export ALIENRES_PRESS="300:start,600:cross,900:cross,1200:cross,1500:cross,1800:cross,2100:cross"
EOF
rm -f /tmp/ar_*.ppm
echo "load_core /media/fat/_Other/dnk-AlienResurrection.mgl" > /dev/MiSTer_cmd
# the face buttons late in the run, each twice (a virtual pad's first presses after it appears can be lost)
python3 /tmp/pad_8bitdo_test.py "48000 rb 300" "49500 lb 300" "51000 rb 300" "52500 lb 300" \
    "54000 k130 300" "55500 k131 300" "57000 k133 300" "58500 k134 300" \
    "60000 k130 300" "61500 k131 300" "63000 k133 300" "64500 k134 300" > /tmp/padtest.log 2>&1
sleep 3
grep -q "^jfSW_ALIENRES" /tmp/CORENAME && echo "load_core /media/fat/menu.rbf" > /dev/MiSTer_cmd
cp /tmp/alienres.log /tmp/alienres_livetest.log
rm -f $G/alienres_env.sh
sleep 3
rm -f /tmp/ss1_inuse.alienres
echo "livetest done $(date +%T)"
exit 0
