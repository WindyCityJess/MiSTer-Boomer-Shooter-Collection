#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# Install the jfSW_UT test set on the SS1 from the staging folder (Git Bash on the PC, with the askpass
# ssh of this project). Only when the MiSTer is at the menu: a loaded core means Jess is playing.
# usage: tools/install_ss1.sh            (the set: surrealengine, the pk3, mh_message, launcher, switches,
#                                         menu entry, lists)
#        tools/install_ss1.sh binary     (only surrealengine, as surrealengine.new swapped in at MENU; .prev kept)
#        tools/install_ss1.sh data       (the game's folders System, Maps, Textures, Sounds, Music from
#                                         UnrealTournament/UnrealTournament/, the copy Jess made; ~900 MB)
#        tools/install_ss1.sh test       (run build/mister/softwarerendertest in /tmp on the SS1 and show its result)
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
SETDIR="$HERE/../games/dnk/jfSW_UT"
DATA="$HERE/../UnrealTournament"
export SSH_ASKPASS="$USERPROFILE/.ssh/ss1_askpass.cmd" SSH_ASKPASS_REQUIRE=force DISPLAY=x
SSH="/c/Windows/System32/OpenSSH/ssh.exe -o StrictHostKeyChecking=no -o ConnectTimeout=8"
SCP="/c/Windows/System32/OpenSSH/scp.exe -o StrictHostKeyChecking=no"
H=root@$SS1_HOST
R=/media/fat/games/dnk/jfSW_UT

core=$($SSH $H 'cat /tmp/CORENAME 2>/dev/null')
[ "$core" = MENU ] || { echo "the SS1 is not at the menu (CORENAME=$core): not installing" >&2; exit 1; }

case "${1:-set}" in
binary)
    $SCP "$SETDIR/surrealengine" "$H:$R/surrealengine.new"
    $SSH $H "cd $R && [ -f surrealengine ] && cp -f surrealengine surrealengine.prev; mv -f surrealengine.new surrealengine && chmod +x surrealengine && md5sum surrealengine"
    ;;
data)
    for d in System Maps Textures Sounds Music; do
        [ -d "$DATA/$d" ] || { echo "missing $DATA/$d" >&2; exit 1; }
    done
    $SSH $H "mkdir -p $R"
    $SCP -r "$DATA/System" "$DATA/Maps" "$DATA/Textures" "$DATA/Sounds" "$DATA/Music" "$H:$R/"
    $SSH $H "du -sh $R/System $R/Maps $R/Textures $R/Sounds $R/Music; ls $R/System/*.u | wc -l; sync"
    ;;
test)
    $SCP "$HERE/../build/mister/softwarerendertest" "$H:/tmp/softwarerendertest"
    $SSH $H 'grep -qx MENU /tmp/CORENAME || exit 1; cd /tmp && chmod +x softwarerendertest && ./softwarerendertest 2>&1 | tail -n 30; ls -la /tmp/*.ppm 2>/dev/null; rm -f softwarerendertest'
    ;;
set)
    $SSH $H "mkdir -p $R /media/fat/logs/dnk/jfSW_UT"
    $SCP "$SETDIR/surrealengine" "$SETDIR/SurrealEngine.pk3" "$SETDIR/mh_message" "$SETDIR/danik_hybrid_launch.sh" "$SETDIR/eduke32_env.sh" "$H:$R/"
    $SCP "$HERE/../_Other/dnk-Unreal Tournament.mgl" "$H:/media/fat/_Other/"
    $SSH $H "chmod +x $R/surrealengine $R/mh_message $R/danik_hybrid_launch.sh
      grep -qx 'UT|Unreal Tournament' /media/fat/games/dnk/jfSW/games.txt 2>/dev/null || echo 'UT|Unreal Tournament' >> /media/fat/games/dnk/jfSW/games.txt
      C=/media/fat/Scripts/.danik_hybrid_ports/catalogue.txt
      [ -f \$C ] && { grep -qx 'jfSW|UT|Unreal Tournament' \$C || echo 'jfSW|UT|Unreal Tournament' >> \$C; }
      ls -la $R | head -n 20; [ -d $R/System ] || echo 'NO GAME DATA in $R yet: tools/install_ss1.sh data'; md5sum $R/surrealengine"
    ;;
*) echo "usage: $0 [set|binary|data|test]" >&2; exit 2;;
esac
