. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
J=$SCRATCH/dl/jf
mkdir -p ~/ionfury/tier2 && cd ~/ionfury/tier2
for g in jftekwar jfwhaven; do
  rm -rf $g; cp -r "$J/$g" $g; rm -rf $g/.git $g/jfbuild $g/jfaudiolib
  cp -r "$J/jfSW_MiSTer/jfsw/jfbuild" $g/jfbuild; cp -r "$J/jfSW_MiSTer/jfsw/jfaudiolib" $g/jfaudiolib
  rm -rf $g/jfbuild/.git $g/jfaudiolib/.git
  echo "$g: $(ls $g | tr '\n' ' ')"
done
echo "== jfsw mister jfaudiolib vs tekwar's upstream (files differing)"; diff -rq "$J/jfSW_MiSTer/jfsw/jfaudiolib/src" "$J/jftekwar/jfaudiolib/src" | head; diff -rq "$J/jfSW_MiSTer/jfsw/jfaudiolib/include" "$J/jftekwar/jfaudiolib/include" | head
echo "== mister_port.h of jfsw"; cat "$J/jfSW_MiSTer/jfsw/src/mister_port.h"
echo "== tekwar GAMEOBJS"; sed -n 80,120p "$J/jftekwar/Makefile"
echo "== whaven GAMEOBJS"; grep -n -A30 "^GAMEOBJS" "$J/jfwhaven/Makefile" | head -40
