. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# Witchaven II port: fresh DOS sources + JonoF's modules + the port's transformations, then a build
S=$SCRATCH
E=$EDUKE32   # the repo: the tier-2 files live in each game's build-tools (the scratchpad of a session is gone, 2026-12-04)
export PATH=~/ionfury/bin:$PATH
T=~/ionfury/tier2/jfwhaven2; W2="$EDUKE32/games/Witchaven2/data/WHAVEN2/SRC"; JF=~/ionfury/tier2/jfwhaven/src
rm -rf $T && cp -r ~/ionfury/tier2/jfwhaven $T && rm -rf $T/build
for f in WHAVEN.C WHANI.C WHINP.C WHMENU.C WHOBJ.C WHPLR.C WHFX.C WHTAG.C READCFG.C PROFILE.C; do
  lc=$(echo $f | tr A-Z a-z); tr -d '\r' < "$W2/$f" | expand -t 4 > $T/src/$lc
done
for f in NAMES.H WHDEFS.H KEYDEFS.H JEFF.H LES.H RAF.H SNDNAMES.H WH2CNTRL.H PROFILE.H; do
  lc=$(echo $f | tr A-Z a-z); tr -d '\r' < "$W2/$f" | expand -t 4 > $T/src/$lc
done
for f in whsndmod.c whsmk.c whnet.c datascan.c datascan.h b5compat.c version.c version.h mister_port.c mister_port.h; do cp $JF/$f $T/src/$f; done
rm -f $T/src/whmsc.c $T/src/extern.h $T/src/3d.h $T/src/config.c $T/src/icorp.h
cp "$E/games/Witchaven2/build-tools/wh2/sos.h" "$E/games/Witchaven2/build-tools/wh2/sosm.h" $T/src/
# the sound header: JonoF's structures with the sequel's sound numbers
python3 - "$JF/sndmod.h" "$W2/SNDMOD.H" "$T/src/sndmod.h" <<'PY'
import sys, re
jf = open(sys.argv[1], encoding='latin1').read()
w2 = open(sys.argv[2], 'rb').read().decode('latin1').replace('\r\n', '\n')
w2s = [l for l in w2.split('\n') if re.match(r'#define\s+S_\w+', l)]
jf = re.sub(r'(?m)^#define\s+S_\w+.*\n', '', jf)
jf = jf.replace('#define  MAX_SND_LOOPS', '\n'.join(w2s) + '\n\n#define  MAX_SND_LOOPS', 1)
open(sys.argv[3], 'w', encoding='latin1', newline='\n').write(jf); print('sndmod.h:', len(w2s), 'sequel sound names')
PY
sed -i 's/kopen4load("songs", 0)/kopen4load("w_songs", 0)/' $T/src/whsndmod.c
# the DOS headers the sequel's modules include: dropped
for f in whaven.c whani.c whinp.c whmenu.c whobj.c whplr.c whfx.c whtag.c readcfg.c profile.c; do
  sed -i -E '/^#include[ \t]*<(memcheck|dos|conio|graph|malloc|windows|io|process|i86|bios|direct)\.h>/d; /^#include[ \t]*"(swift|avlib|vfx1|vesa|svga|smack|serial|rtq|netnow|mplib|lpc|jstick|hmistd|dpmi|commlib|3d|extern|pragmas)\.h"/d' $T/src/$f
done
sed -i 's|#include <sys\types.h>|#include <sys/types.h>|; s|#include <sys\stat.h>|#include <sys/stat.h>|' $T/src/*.c
cp $JF/jeff.h $T/src/jeff.h
for f in whaven.c whani.c whinp.c whmenu.c whobj.c whplr.c whfx.c whtag.c names.h whdefs.h raf.h les.h wh2cntrl.h; do sed -i -E 's/\blong\b/int/g' $T/src/$f; done
python3 "$E/games/Witchaven2/build-tools/wh2/make_icorp.py" $T $W2 || exit 1
python3 "$E/games/Witchaven2/build-tools/wh2/port_wh2.py" $T || exit 1
python3 "$E/games/Witchaven2/build-tools/wh2/port_wh2b.py" $T || exit 1
python3 "$E/shared/jf-mister-tools/patch_rumble.py" $T || exit 1
python3 "$E/shared/jf-mister-tools/patch_whrumble.py" $T || exit 1
python3 "$E/shared/jf-mister-tools/patch_cheats.py" $T jfwhaven2 || exit 1
python3 "$E/shared/jf-mister-tools/patch_nointro.py" $T jfwhaven2 || exit 1
python3 "$E/games/Witchaven2/build-tools/patch_wh2menu.py" $T || exit 1
python3 "$EDUKE32/games/Witchaven/build-tools/misterpad/unpatch_padnames.py" $T src/whaven.c || exit 1
sed -i '/src\/whmsc.c/d; /src\/config.c/d' $T/CMakeLists.txt
grep -q "src/readcfg.c" $T/CMakeLists.txt || sed -i 's|\tsrc/datascan.c|\tsrc/datascan.c\n\tsrc/readcfg.c\n\tsrc/profile.c\n\tsrc/wh2globals.c|' $T/CMakeLists.txt
sed -i 's/project(jfwhaven C)/project(jfwhaven2 C)/; s/add_executable(jfwhaven$/add_executable(jfwhaven2/; s/add_executable(jfwhaven /add_executable(jfwhaven2 /; s/jfwhaven PRIVATE/jfwhaven2 PRIVATE/g' $T/CMakeLists.txt
grep -n "add_executable\|project(" $T/CMakeLists.txt
python3 "$EDUKE32/games/Witchaven2/build-tools/patch_wh2dead.py" $T || exit 1
python3 "$EDUKE32/games/Witchaven2/build-tools/patch_wh2fancy.py" $T || exit 1
python3 "$EDUKE32/games/Witchaven2/build-tools/patch_wh2help.py" $T || exit 1
python3 "$EDUKE32/games/Witchaven/build-tools/patch_dpadstrafe.py" $T/jfbuild || exit 1
python3 "$EDUKE32/games/Witchaven/build-tools/patch_dpadstrafe_game.py" $T whaven2 || exit 1
python3 "$EDUKE32/games/Witchaven/build-tools/patch_stickdpad.py" $T whaven2 || exit 1   # the left stick is not the d-pad in play (2026-12-02)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_padads.py" $T || exit 1   # R3: aim down the barrel (2026-12-04)
python3 "$EDUKE32/shared/jf-mister-tools/patch_sticksens.py" $T/jfbuild || exit 1   # the L. / R. Stick Sensitivity lines (QOL C13, 2026-12-17)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_r3center_jf.py" $T || exit 1   # R3 centers the view, L3 + R3 aim down the barrel (2026-12-14)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_l3run_jf.py" $T || exit 1   # L3 toggles running (2026-12-14)
python3 "$EDUKE32/games/Witchaven2/build-tools/patch_wh2look.py" $T || exit 1   # the right stick looks up / down (2026-12-14)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_padtriggers.py" $T || exit 1   # R2 fires like R (2026-12-04)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_padtriggerl.py" $T || exit 1   # L2 as a pad bit / key (2026-12-04)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_whtriggerl.py" $T wh2 || exit 1   # L2 = next weapon (2026-12-04)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_whhelp.py" $T wh2 || exit 1   # Options > HELP: the RTCM help pages (claude-b0, 2026-12-04)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_tier2crosshair.py" $T wh2 || exit 1   # the cross where the shot lands (2026-12-04)
python3 "$EDUKE32/games/Witchaven2/build-tools/patch_wh2paddles.py" $T || exit 1   # L4 quick save, R4 quick load (2026-12-09)
python3 "$EDUKE32/games/Witchaven2/build-tools/patch_wh2stats.py" $T || exit 1   # kills and treasures on the automap (QOL.txt, 2026-12-16)
python3 "$EDUKE32/games/Witchaven2/build-tools/patch_wh2killlog.py" $T || exit 1   # each kill in the log too (2026-12-17)
python3 "$EDUKE32/games/Witchaven2/build-tools/patch_wh2testnear.py" $T || exit 1   # WH2_TEST_NEAR=1: start beside a monster (tests, 2026-12-17)
python3 "$EDUKE32/games/Witchaven2/build-tools/patch_wh2exit.py" $T || exit 1   # the game leaves on SIGTERM: pref.dat and the run log are kept (2026-12-23)
# the crash reporter (mister_crash.c, 2026-11-19)
cp "$EDUKE32/shared/jf-mister-tools/mister_crash.c" $T/src/; grep -q mister_crash.c $T/CMakeLists.txt || sed -i "s|\tsrc/mister_port.c|\tsrc/mister_port.c\n\tsrc/mister_crash.c|" $T/CMakeLists.txt
R=~/ionfury/EDuke32_MiSTer; PREFIX=$R/build/sdl/mister/prefix
BT=Release; CF=""; [ -n "$WH2DEBUG" ] && { BT=Debug; CF="-O0 -fno-omit-frame-pointer -funwind-tables -g"; }
cmake -S $T -B $T/build -DCMAKE_BUILD_TYPE=$BT "-DCMAKE_C_FLAGS=$CF" -DCMAKE_TOOLCHAIN_FILE=$R/hybrid/toolchain/mister.cmake -DCMAKE_FIND_ROOT_PATH=$PREFIX -DCMAKE_PREFIX_PATH=$PREFIX -DMISTER_HYBRID=ON "-DCMAKE_EXE_LINKER_FLAGS=-no-pie -static-libgcc" > $T/cmake.log 2>&1 || { tail -5 $T/cmake.log; exit 1; }
cmake --build $T/build -j"$(nproc)" -- -k > $T/build.log 2>&1
echo "== errors per file"; grep -o "src/[a-z0-9_]*\.[ch]:[0-9]*:[0-9]*: error" $T/build.log | cut -d: -f1 | sort | uniq -c | sort -rn
echo "== error kinds"; grep "error:" $T/build.log | sed -E "s/.*error: //" | sort | uniq -c | sort -rn | head -50
ls -la $T/build/jfwhaven2 2>/dev/null
# the generated tree as built goes into the repository folder (2026-12-16: the jfwhaven2 repository is gone, this repository is the only copy on GitHub)
[ -f $T/build/jfwhaven2 ] && { bash "$EDUKE32/shared/jf-mister-tools/sync_engine_source.sh" $T games/Witchaven2/jfwhaven2 src CMakeLists.txt || echo "sync_engine_source failed: copy src and CMakeLists.txt into games/Witchaven2/jfwhaven2 by hand"; }
