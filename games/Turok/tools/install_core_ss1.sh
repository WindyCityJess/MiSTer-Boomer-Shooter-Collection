#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# The Turok core of its own on the SS1 (Git Bash on the PC, with the askpass ssh of this project). Only when
# the MiSTer is at the menu: a loaded core means Jess is playing.
# usage: tools/install_core_ss1.sh set    the set games/dnk/Turok: turok (from the jfSW_TUROK staging folder),
#                                         mh_message, the package launcher and switches, the ROM copied from
#                                         games/dnk/jfSW_TUROK on the SS1, logs folder
#        tools/install_core_ss1.sh rbf    core/output_files/Turok.rbf -> _Other/Turok_YYYYMMDD.rbf (older
#                                         Turok_*.rbf moved to _Other/old/)
#        tools/install_core_ss1.sh load   load the core (only at MENU; Jess asked for the test), wait, show
#                                         CORENAME and the log
#        tools/install_core_ss1.sh menu   back to the MiSTer menu
#        tools/install_core_ss1.sh log    the log
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
SETDIR="$HERE/../games/dnk/jfSW_TUROK"
PKG="$HERE/../package/games/Turok"
export SSH_ASKPASS="$USERPROFILE/.ssh/ss1_askpass.cmd" SSH_ASKPASS_REQUIRE=force DISPLAY=x
SSH="/c/Windows/System32/OpenSSH/ssh.exe -o StrictHostKeyChecking=no -o ConnectTimeout=8"
SCP="/c/Windows/System32/OpenSSH/scp.exe -o StrictHostKeyChecking=no"
H=root@$SS1_HOST
R=/media/fat/games/dnk/Turok
STAMP=$(date +%Y%m%d)

atmenu() {
    core=$($SSH $H 'cat /tmp/CORENAME 2>/dev/null')
    [ "$core" = MENU ] || { echo "the SS1 is not at the menu (CORENAME=$core): not doing it" >&2; exit 1; }
}

case "${1:-}" in
set)
    atmenu
    $SSH $H "mkdir -p $R /media/fat/logs/dnk/Turok"
    $SCP "$SETDIR/turok" "$SETDIR/mh_message" "$PKG/danik_hybrid_launch.sh" "$PKG/eduke32_env.sh" "$H:$R/"
    $SSH $H "chmod +x $R/turok $R/mh_message $R/danik_hybrid_launch.sh
      [ -f $R/baserom.us.v12.z64 ] || cp /media/fat/games/dnk/jfSW_TUROK/baserom.us.v12.z64 $R/
      ls -la $R; md5sum $R/turok $R/baserom.us.v12.z64"
    ;;
rbf)
    atmenu
    RBF="$HERE/../core/output_files/Turok.rbf"
    [ -f "$RBF" ] || { echo "no $RBF" >&2; exit 1; }
    $SSH $H "mkdir -p /media/fat/_Other/old; for f in /media/fat/_Other/Turok_*.rbf; do [ -f \"\$f\" ] && mv -f \"\$f\" /media/fat/_Other/old/; done; true"
    $SCP "$RBF" "$H:/media/fat/_Other/Turok_$STAMP.rbf"
    $SSH $H "sync; ls -la /media/fat/_Other/Turok_*.rbf"
    ;;
load)
    atmenu
    $SSH $H "echo 'load_core /media/fat/_Other/Turok_$STAMP.rbf' > /dev/MiSTer_cmd; sleep 25; echo CORENAME=\$(cat /tmp/CORENAME); echo RBFNAME=\$(cat /tmp/RBFNAME 2>/dev/null); echo '--- processes:'; ps | grep -i '[t]urok\|[d]anik_hybrid' | head; echo '--- launcher daemon log:'; tail -n 8 /tmp/danik_hybrid_ports.log 2>/dev/null; echo '--- game log:'; cat /tmp/turok.log 2>/dev/null | head -n 40; tail -n 20 /media/fat/logs/dnk/Turok/turok.log 2>/dev/null"
    ;;
menu)
    $SSH $H "echo 'load_core /media/fat/menu.rbf' > /dev/MiSTer_cmd; sleep 3; cat /tmp/CORENAME"
    ;;
log)
    $SSH $H "cat /tmp/turok.log 2>/dev/null | tail -n 60; echo '--- saved log:'; tail -n 60 /media/fat/logs/dnk/Turok/turok.log 2>/dev/null"
    ;;
*) echo "usage: $0 set|rbf|load|menu|log" >&2; exit 2;;
esac
