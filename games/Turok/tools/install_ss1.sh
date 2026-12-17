#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# Install the jfSW_TUROK test set on the SS1 from the staging folder (Git Bash on the PC, with the askpass
# ssh of this project). Only when the MiSTer is at the menu: a loaded core means Jess is playing.
# usage: tools/install_ss1.sh            (the set: turok, mh_message, launcher, switches, menu entry, lists)
#        tools/install_ss1.sh binary     (only turok, as turok.new swapped in at MENU; .prev kept)
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
SETDIR="$HERE/../games/dnk/jfSW_TUROK"
export SSH_ASKPASS="$USERPROFILE/.ssh/ss1_askpass.cmd" SSH_ASKPASS_REQUIRE=force DISPLAY=x
SSH="/c/Windows/System32/OpenSSH/ssh.exe -o StrictHostKeyChecking=no -o ConnectTimeout=8"
SCP="/c/Windows/System32/OpenSSH/scp.exe -o StrictHostKeyChecking=no"
H=root@$SS1_HOST
R=/media/fat/games/dnk/jfSW_TUROK

core=$($SSH $H 'cat /tmp/CORENAME 2>/dev/null')
[ "$core" = MENU ] || { echo "the SS1 is not at the menu (CORENAME=$core): not installing" >&2; exit 1; }

if [ "${1:-set}" = binary ]; then
    $SCP "$SETDIR/turok" "$H:$R/turok.new"
    $SSH $H "cd $R && [ -f turok ] && cp -f turok turok.prev; mv -f turok.new turok && chmod +x turok && md5sum turok"
    exit 0
fi
$SSH $H "mkdir -p $R /media/fat/logs/dnk/jfSW_TUROK"
$SCP "$SETDIR/turok" "$SETDIR/mh_message" "$SETDIR/danik_hybrid_launch.sh" "$SETDIR/eduke32_env.sh" "$H:$R/"
$SCP "$HERE/../_Other/dnk-Turok.mgl" "$H:/media/fat/_Other/dnk-Turok.mgl"
$SSH $H "chmod +x $R/turok $R/mh_message $R/danik_hybrid_launch.sh
  grep -qx 'TUROK|Turok' /media/fat/games/dnk/jfSW/games.txt 2>/dev/null || echo 'TUROK|Turok' >> /media/fat/games/dnk/jfSW/games.txt
  C=/media/fat/Scripts/.danik_hybrid_ports/catalogue.txt
  [ -f \$C ] && { grep -qx 'jfSW|TUROK|Turok' \$C || echo 'jfSW|TUROK|Turok' >> \$C; }
  ls -la $R; ls $R/*.z64 2>/dev/null || echo 'NO ROM in $R: copy baserom.us.v12.z64 there'; md5sum $R/turok"
