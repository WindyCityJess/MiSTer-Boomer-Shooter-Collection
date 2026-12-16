#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# rottexpr for the MiSTer (jfSW hybrid core): cross-build in WSL against the hybrid SDL prefix, with
# jfaudiolib's music objects (from the Corridor 8 build) renamed JFA_* for mister_music.c.
set -e
W=~/ionfury; R=$W/third/rottexpr; P=$W/EDuke32_MiSTer/build/sdl/mister/prefix; JA=$W/tier2/jfcorr8/build/CMakeFiles/jfcorr8.dir/jfaudiolib/src
T=$EDUKE32/games/RiseoftheTriad/build-tools
export PATH=$P/bin:$W/bin:$PATH
python3 $EDUKE32/tools/patch_paddle_quicksave.py --strip rott $R || exit 1   # out first: the older patches below check their own text whole (2026-12-08)
python3 $T/patch_rottmister.py $R $T
python3 $T/patch_rottcheats.py $R
python3 $T/patch_rottrumble.py $R src || exit 1   # gamepad rumble (2026-12-02)
python3 $T/patch_rottmenu.py $R src || exit 1   # no END GAME / QUIT in a running game's menu (2026-12-02)
python3 $T/patch_rottquicksave.py $R src || exit 1   # Start + L3 / R3 quick save and load (2026-12-03)
python3 $T/patch_rottautodoor.py $R/src/rt_playr.c || exit 1   # walking into a closed door opens it (2026-12-16)
python3 $T/patch_rottskiplogo.py $R/src/rt_main.c || exit 1   # the Apogee logo skipped (2026-12-16)
python3 $EDUKE32/tools/patch_paddle_quicksave.py rott $R || exit 1   # L4 / R4 quick save and load (2026-12-08)
python3 $T/patch_rottcrosshair.py $R src || exit 1   # the aim cross on, at 320 wide too (2026-12-04)
python3 $T/patch_rottads.py $R src || exit 1   # R3: aim down the barrel (2026-12-04)
n=$(sed -n '/typedef enum/,/}/p' $W/tier2/jfcorr8/jfaudiolib/include/sndcards.h | grep -o '^ *ASS_[A-Za-z0-9]*' | grep -n ASS_MisterFM | cut -d: -f1)
[ "$((n-1))" = 8 ] || { echo "ASS_MisterFM is $((n-1)), mister_music.c says 8"; exit 1; }
mkdir -p $R/build/jfa
arm-linux-gnueabihf-nm --defined-only $JA/music.c.o | awk '$3 ~ /^MUSIC_/ {print $3, "JFA_" $3}' > $R/build/jfa/rename.txt
arm-linux-gnueabihf-objcopy --redefine-syms=$R/build/jfa/rename.txt $JA/music.c.o $R/build/jfa/music.o
for o in midi drivers driver_misterfm driver_nosound driver_sdl asssys gmtimbre; do cp $JA/$o.c.o $R/build/jfa/$o.o; done
cd $R/src
make -j8 CC=arm-linux-gnueabihf-gcc "CFLAGS=-O2 -std=gnu17 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-pie -fcommon -w -I$P/include $(sdl2-config --cflags)" \
  "LDFLAGS=-no-pie -static-libgcc" "LDLIBS=$R/build/jfa/music.o $R/build/jfa/midi.o $R/build/jfa/drivers.o $R/build/jfa/driver_misterfm.o $R/build/jfa/driver_nosound.o $R/build/jfa/driver_sdl.o $R/build/jfa/asssys.o $R/build/jfa/gmtimbre.o $P/lib/libSDL2_mixer.a $P/lib/libSDL2.a -lpthread -ldl -lm -lrt" > $R/build/make.log 2>&1 || { grep -n -i " error\|undefined reference" $R/build/make.log | head -20; exit 1; }
ls -la rott; md5sum rott
