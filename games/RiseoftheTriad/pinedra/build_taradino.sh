#!/bin/bash
# Rise of the Triad (Taradino) for the Pinedra GPU core: the hybrid tree as it is (~/ionfury/third/taradino with
# build-tools/taradino_build.sh's patches applied and its build folder's generated header) compiled file by file on
# the hybrid SDL shim (shared/Hybrid_MiSTer/pinedra/hybrid_sdl_kit.sh) and linked with the library's Pinedra bridge,
# as build_hybrid.sh does for rottexpr: SDL_mixer's mix takes the library's FM music, jfaudiolib's music objects
# come from the Pinedra build of Corridor 8 (shared/jf-mister-tools/pinedra/build_tier2.sh jfcorr8).
# WindyCityJess, 2026-12-17; written with the assistance of AI.
# usage: build_taradino.sh   -> ~/taradino-pinedra/out/taradino (stripped)
set -e
W=$HOME/taradino-pinedra
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../../.." && pwd)
SRC=${SRC:-$HOME/ionfury/third/taradino}
JA=${JA:-$HOME/tier2-pinedra/jfcorr8/build/CMakeFiles/jfcorr8.dir/jfaudiolib/src}
HP=${HYBRID_SDL_PREFIX:-$HOME/ionfury/EDuke32_MiSTer/build/sdl/mister/prefix}
[ -f "$JA/music.c.o" ] || { echo "no $JA/music.c.o: run build_tier2.sh jfcorr8 first"; exit 1; }
[ -d "$SRC/build/mister/rott" ] || { echo "no $SRC/build/mister/rott: run build-tools/taradino_build.sh first"; exit 1; }
mkdir -p "$W/out"
. "$REPO/shared/Hybrid_MiSTer/pinedra/hybrid_sdl_kit.sh"
rm -rf "$W/obj" "$W/jfa" && mkdir -p "$W/obj" "$W/jfa"
$X-nm --defined-only "$JA/music.c.o" | awk '$3 ~ /^MUSIC_/ {print $3, "JFA_" $3}' > "$W/jfa/rename.txt"
$X-objcopy --redefine-syms="$W/jfa/rename.txt" "$JA/music.c.o" "$W/jfa/music.o"
for o in midi drivers driver_misterfm driver_nosound driver_sdl asssys gmtimbre; do cp "$JA/$o.c.o" "$W/jfa/$o.o"; done
$X-gcc -O2 -mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -DMISTER_PINEDRA -I"$R/sdl2/include/SDL2" -I"$HP/include/SDL2" \
    -c "$W/hybrid/pinedra/mister_pinedra_sdlmixer.c" -o "$W/jfa/sdlmixer_shim.o"
printf '#define PACKAGE_STRING "Taradino 2025.12.22"\n#define PACKAGE_TARNAME "taradino"\n' > "$W/defs.h"   # (the hybrid build's two text defines, in a header: no quoting through xargs)
: > "$W/out/build.log"
for f in "$SRC"/rott/*.c; do
    echo "$X-gcc -O2 -g -std=gnu99 -fno-pie -fcommon -w -DNDEBUG -DHAVE_DIRENT_H -include $W/defs.h $PND_CFLAGS -I$SRC/build/mister/rott -I$R/sdl2/include/SDL2 -idirafter $HP/include/SDL2 -idirafter $HP/include -D_REENTRANT -c $f -o $W/obj/$(basename "${f%.c}").o"
done | xargs -P "$(nproc)" -I{} sh -c '{}' >> "$W/out/build.log" 2>&1 || { grep -n " error" "$W/out/build.log" | sed 's/.*error: //' | sort | uniq -c | sort -rn | head -20; exit 1; }
$X-gcc $PND_LDFLAGS -o "$W/out/taradino.sym" "$W"/obj/*.o "$W/jfa/music.o" "$W/jfa/midi.o" "$W/jfa/drivers.o" "$W/jfa/driver_misterfm.o" \
    "$W/jfa/driver_nosound.o" "$W/jfa/driver_sdl.o" "$W/jfa/asssys.o" "$W/jfa/gmtimbre.o" "$W/jfa/sdlmixer_shim.o" "$HP/lib/libSDL2_mixer.a" $PND_LIBS \
    >> "$W/out/build.log" 2>&1 || { grep -n "undefined reference\|error" "$W/out/build.log" | sed 's/.*: //' | sort | uniq -c | sort -rn | head -20; exit 1; }
$X-strip -o "$W/out/taradino" "$W/out/taradino.sym"
$X-readelf -d "$W/out/taradino" | grep NEEDED
ls -la "$W/out/taradino"