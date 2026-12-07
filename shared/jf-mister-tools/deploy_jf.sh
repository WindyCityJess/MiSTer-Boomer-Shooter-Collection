#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# Build both jfSW-core ports (q_padkeys.sh), and only when that succeeds copy
# them to the SS1 and run the Witchaven 640x200 check (q_wide_test.sh).
S="$SCRATCH"
export SSH_ASKPASS=~/.ssh/ss1_askpass.cmd SSH_ASKPASS_REQUIRE=force DISPLAY=:0
H=root@$SS1_HOST
wsl -e bash -c 'bash $SCRATCH/q_padkeys.sh' > "$S/deploy_jf.log" 2>&1
tail -6 "$S/deploy_jf.log"
grep -q "BUILD OK" "$S/deploy_jf.log" || { echo "build failed: nothing deployed"; exit 1; }
scp -q -o StrictHostKeyChecking=no "$S/tier2/tekwar/jftekwar" $H:/media/fat/games/dnk/jfSW_TEKWAR/jftekwar.new 2>/dev/null
scp -q -o StrictHostKeyChecking=no "$S/tier2/whaven/jfwhaven" $H:/media/fat/games/dnk/jfSW_WHAVEN/jfwhaven.new 2>/dev/null
scp -q -o StrictHostKeyChecking=no "$S/q_wide_test.sh" $H:/tmp/ 2>/dev/null
ssh -o StrictHostKeyChecking=no $H 'bash /tmp/q_wide_test.sh' 2>/dev/null
f=$(ssh -o StrictHostKeyChecking=no $H 'ls -t /media/fat/screenshots/jfSW | head -1' 2>/dev/null)
scp -q -o StrictHostKeyChecking=no "$H:/media/fat/screenshots/jfSW/$f" "$S/diag/wh640c.png" 2>/dev/null
python -I -c "
from PIL import Image; im=Image.open(r'$(cygpath -w "$SCRATCH")\diag\wh640c.png').convert('RGB'); im.save(r'$(cygpath -w "$SCRATCH")\diag\wh640c_rgb.png'); print(im.size)"
E="$EDUKE32"
cp "$S/tier2/tekwar/jftekwar" "$E/games/TekWar/games/dnk/jfSW_TEKWAR/"; cp "$S/tier2/whaven/jfwhaven" "$E/games/Witchaven/games/dnk/jfSW_WHAVEN/"
cp "$S/tier2/patch_wide.py" "$S/tier2/patch_tekpad.py" "$S/q_padkeys.sh" "$S/deploy_jf.sh" "$E/games/TekWar/build-tools/"; cp "$S/tier2/patch_wide.py" "$S/tier2/patch_whpad.py" "$E/games/Witchaven/build-tools/"
echo "deployed and staged"
