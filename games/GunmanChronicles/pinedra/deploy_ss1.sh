#!/bin/bash
# From the PC (Git Bash): the game data (data/rewolf, without the Windows-only intro videos and launcher) to the SS1's
# games/dnk/Xash3D/rewolf, then this folder's installer with the libraries build_gamelibs.sh made in WSL.
#   deploy_ss1.sh [--libs-only]
# WindyCityJess, 2026-12-18.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
G=$(cd "$HERE/.." && pwd)
H=${SS1:-root@192.168.1.111}
export SSH_ASKPASS="$USERPROFILE/.ssh/ss1_askpass.cmd" SSH_ASKPASS_REQUIRE=force DISPLAY=x
SSH=/c/Windows/System32/OpenSSH/ssh.exe; SCP=/c/Windows/System32/OpenSSH/scp.exe
ST=$(mktemp -d)
O=${GUNMAN_OUT:-//wsl.localhost/Ubuntu/home/jess/gunman-pinedra/out/rewolf}
cp "$O/cl_dlls/client_armv7hf.so" "$O/dlls/gunman_armv7hf.so" "$ST/"
cp "$HERE/gameinfo.txt" "$HERE/userconfig.cfg" "$HERE/install_on_ss1.sh" "$ST/"
if [ "$1" != "--libs-only" ]; then
    $SSH "$H" "mkdir -p /media/fat/games/dnk/Xash3D"
    (cd "$G/data" && tar -cf - --exclude='rewolf/media/*.avi' --exclude='rewolf/media/*.bik' --exclude='rewolf/media/*.exe' rewolf) |
        $SSH "$H" "cd /media/fat/games/dnk/Xash3D && tar -xof - && sync && du -sh rewolf"
fi
# the metal HUD sprites made from your TGAs (build-tools/make_metalhud_spr.py), also with --libs-only
if [ -f "$G/data/rewolf/sprites/metalhud_small.spr" ]; then
    $SCP -q "$G/data/rewolf/sprites/metalhud.spr" "$G/data/rewolf/sprites/metalhud_small.spr" "$G/data/rewolf/sprites/metalhud_back.spr" "$G/data/rewolf/sprites/metalhud_small_back.spr" "$H:/media/fat/games/dnk/Xash3D/rewolf/sprites/"
fi
$SSH "$H" "rm -rf /tmp/gc_inst && mkdir -p /tmp/gc_inst"
$SCP -q "$ST"/* "$H:/tmp/gc_inst/"
$SSH "$H" "sh /tmp/gc_inst/install_on_ss1.sh"
rm -rf "$ST"
