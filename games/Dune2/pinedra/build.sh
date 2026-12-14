#!/bin/bash
# Dune II (OpenDUNE) for the Pinedra GPU core: the upstream engine (origin/master of ~/ionfury/third/opendune, SDL's
# renderer path, the pad through the runtime's PND_PAD_KEYS / PND_PAD_MOUSE: run.sh), against the Pinedra runtime's
# SDL2; no sound library but SDL (the effects; no music, as the hybrid build).
# OPENDUNE_PND_HYBRID=1: the hybrid build's tree instead (branch mister-build with its working changes: the pad as
# the mouse, the OSD's cheats) on the hybrid SDL shim and the library's Pinedra bridge, started by run_hybrid.sh:
# this is the installed build (the pad acts since the shim gives its joysticks the instance ids 0 and 1; the
# package holds its program and run_hybrid.sh). WindyCityJess, 2026-12-14; written with the assistance of AI.
# usage: build.sh    -> ~/opendune-pinedra/out/opendune (stripped)
set -e
W=$HOME/opendune-pinedra
SRC=${SRC:-$HOME/ionfury/third/opendune}
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../../.." && pwd)
mkdir -p "$W/out"
. "$REPO/shared/Hybrid_MiSTer/pinedra/hybrid_sdl_kit.sh"
rm -rf "$W/src" && mkdir -p "$W/src"
if [ -n "$OPENDUNE_PND_HYBRID" ]; then
    rsync -a --exclude .git --exclude objs --exclude bin --exclude '*.log' --exclude Makefile --exclude config.cache "$SRC/" "$W/src/"
    cp -f "$W/hybrid/hps/mister_hybrid.h" "$W/src/include/mister_hybrid.h"
    CF="$PND_CFLAGS"; LI="$PND_LIBS"
else
    (cd "$SRC" && git archive ${OPENDUNE_REV:-origin/master}) | tar -x -C "$W/src"
    CF=; LI="$SDLSO -lpthread -ldl -lm"
fi
# an sdl2-config that answers for the runtime where it lies now
cat > "$W/sdl2-config" <<EOT
#!/bin/sh
for a in "\$@"; do case \$a in
--version) echo 2.30.9 ;;
--cflags) echo "-I$R/sdl2/include/SDL2 -D_REENTRANT $CF" ;;
--libs|--static-libs) echo "$LI" ;;
esac; done
EOT
chmod +x "$W/sdl2-config"
cd "$W/src"
CFLAGS="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-pie" LDFLAGS="$PND_LDFLAGS" ./configure \
    --host=armv7-neon-linux-gnueabihf --os=UNIX --with-sdl2="$W/sdl2-config" --without-sdl --without-asound --without-pulse \
    --without-oss --without-munt --without-fluid --without-kai > "$W/out/configure.log" 2>&1 || { tail -20 "$W/out/configure.log"; exit 1; }
make -j"$(nproc)" > "$W/out/build.log" 2>&1 || { grep -n -i " error\|undefined reference" "$W/out/build.log" | head -15; tail -5 "$W/out/build.log"; exit 1; }
$X-strip -o "$W/out/opendune" bin/opendune
$X-readelf -d "$W/out/opendune" | grep NEEDED
ls -la "$W/out/opendune"
