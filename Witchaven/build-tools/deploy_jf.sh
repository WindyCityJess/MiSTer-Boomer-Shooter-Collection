#!/bin/bash
# Build both jfSW-core ports (q_padkeys.sh), and only when that succeeds copy
# them to the SS1 and run the Witchaven 640x200 check (q_wide_test.sh).
S="/c/Users/Jess/AppData/Local/Temp/claude/d3c88340bd34ded3/877f9e48-85c9-4030-aad6-fabad4d7e72d/scratchpad"
export SSH_ASKPASS=~/.ssh/ss1_askpass.cmd SSH_ASKPASS_REQUIRE=force DISPLAY=:0
H=root@192.168.1.111
wsl -e bash -c 'bash /mnt/c/Users/Jess/AppData/Local/Temp/claude/d3c88340bd34ded3/877f9e48-85c9-4030-aad6-fabad4d7e72d/scratchpad/q_padkeys.sh' > "$S/deploy_jf.log" 2>&1
tail -6 "$S/deploy_jf.log"
grep -q "BUILD OK" "$S/deploy_jf.log" || { echo "build failed: nothing deployed"; exit 1; }
scp -q -o StrictHostKeyChecking=no "$S/tier2/tekwar/jftekwar" $H:/media/fat/games/dnk/jfSW_TEKWAR/jftekwar.new 2>/dev/null
scp -q -o StrictHostKeyChecking=no "$S/tier2/whaven/jfwhaven" $H:/media/fat/games/dnk/jfSW_WHAVEN/jfwhaven.new 2>/dev/null
scp -q -o StrictHostKeyChecking=no "$S/q_wide_test.sh" $H:/tmp/ 2>/dev/null
ssh -o StrictHostKeyChecking=no $H 'bash /tmp/q_wide_test.sh' 2>/dev/null
f=$(ssh -o StrictHostKeyChecking=no $H 'ls -t /media/fat/screenshots/jfSW | head -1' 2>/dev/null)
scp -q -o StrictHostKeyChecking=no "$H:/media/fat/screenshots/jfSW/$f" "$S/diag/wh640c.png" 2>/dev/null
python -I -c "
from PIL import Image; im=Image.open(r'C:\Users\Jess\AppData\Local\Temp\claude\d3c88340bd34ded3\877f9e48-85c9-4030-aad6-fabad4d7e72d\scratchpad\diag\wh640c.png').convert('RGB'); im.save(r'C:\Users\Jess\AppData\Local\Temp\claude\d3c88340bd34ded3\877f9e48-85c9-4030-aad6-fabad4d7e72d\scratchpad\diag\wh640c_rgb.png'); print(im.size)"
E="/c/Users/Jess/Desktop/EDUKE32"
cp "$S/tier2/tekwar/jftekwar" "$E/TEKWAR/games/dnk/jfSW_TEKWAR/"; cp "$S/tier2/whaven/jfwhaven" "$E/Witchaven/games/dnk/jfSW_WHAVEN/"
cp "$S/tier2/patch_wide.py" "$S/tier2/patch_tekpad.py" "$S/q_padkeys.sh" "$S/deploy_jf.sh" "$E/TekWar/build-tools/"; cp "$S/tier2/patch_wide.py" "$S/tier2/patch_whpad.py" "$E/Witchaven/build-tools/"
echo "deployed and staged"
