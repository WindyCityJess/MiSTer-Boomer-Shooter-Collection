#!/bin/bash
# Rise of the Triad (rottexpr) for the Pinedra GPU core, the hybrid build (the pad as on the hybrid core, rumble,
# quick save on L4 / R4, the crosshair, the OSD's cheats, FM music): the hybrid tree as it is
# (~/ionfury/third/rottexpr with games/RiseoftheTriad/build-tools' patches applied, left as it is) on the hybrid SDL
# shim (shared/Hybrid_MiSTer/pinedra/mister_pinedra_sdl.h: its renderer is the GPU's, its picture over the whole
# screen; SDL_mixer's mix takes the library's FM music) and the library's Pinedra bridge. jfaudiolib's music
# objects come from the Pinedra build of Corridor 8 (shared/jf-mister-tools/pinedra/build_tier2.sh jfcorr8).
# build.sh is the plain engine of 2026-12-14 morning. WindyCityJess, 2026-12-14; written with the assistance of AI.
# usage: build_hybrid.sh   -> ~/rott-pinedra-hybrid/out/rott
set -e
W=$HOME/rott-pinedra-hybrid
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../../.." && pwd)
SRC=${SRC:-$HOME/ionfury/third/rottexpr}
JA=${JA:-$HOME/tier2-pinedra/jfcorr8/build/CMakeFiles/jfcorr8.dir/jfaudiolib/src}
HP=${HYBRID_SDL_PREFIX:-$HOME/ionfury/EDuke32_MiSTer/build/sdl/mister/prefix}
[ -f "$JA/music.c.o" ] || { echo "no $JA/music.c.o: run build_tier2.sh jfcorr8 first"; exit 1; }
mkdir -p "$W/out"
. "$REPO/shared/Hybrid_MiSTer/pinedra/hybrid_sdl_kit.sh"
rm -rf "$W/src" "$W/jfa" && mkdir -p "$W/jfa"
rsync -a --exclude '*.o' --exclude rott "$SRC/src/" "$W/src/"
$X-nm --defined-only "$JA/music.c.o" | awk '$3 ~ /^MUSIC_/ {print $3, "JFA_" $3}' > "$W/jfa/rename.txt"
$X-objcopy --redefine-syms="$W/jfa/rename.txt" "$JA/music.c.o" "$W/jfa/music.o"
for o in midi drivers driver_misterfm driver_nosound driver_sdl asssys gmtimbre; do cp "$JA/$o.c.o" "$W/jfa/$o.o"; done
$X-gcc -O2 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -DMISTER_PINEDRA -I"$R/sdl2/include/SDL2" -I"$HP/include/SDL2" \
    -c "$W/hybrid/pinedra/mister_pinedra_sdlmixer.c" -o "$W/jfa/sdlmixer_shim.o"
make -C "$W/src" -j"$(nproc)" CC=$X-gcc \
    CFLAGS="-O2 -g -std=gnu17 -fno-pie -fcommon -w $PND_CFLAGS -I$R/sdl2/include/SDL2 -idirafter $HP/include/SDL2 -idirafter $HP/include -D_REENTRANT" \
    LDFLAGS="$PND_LDFLAGS" \
    LDLIBS="$W/jfa/music.o $W/jfa/midi.o $W/jfa/drivers.o $W/jfa/driver_misterfm.o $W/jfa/driver_nosound.o $W/jfa/driver_sdl.o $W/jfa/asssys.o $W/jfa/gmtimbre.o $W/jfa/sdlmixer_shim.o $HP/lib/libSDL2_mixer.a $PND_LIBS" \
    > "$W/out/build.log" 2>&1 || { grep -n -i " error\|undefined reference" "$W/out/build.log" | sed 's/.*: //' | sort | uniq -c | sort -rn | head -20; tail -5 "$W/out/build.log"; exit 1; }
$X-strip -o "$W/out/rott" "$W/src/rott"
$X-readelf -d "$W/out/rott" | grep NEEDED
ls -la "$W/out/rott"
