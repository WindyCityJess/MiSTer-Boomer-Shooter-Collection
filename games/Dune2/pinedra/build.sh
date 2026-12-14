#!/bin/bash
# Dune II (OpenDUNE) for the Pinedra GPU core: the upstream engine as it is (its SDL2 renderer path, which Pinedra's
# SDL2 runs on the GPU as a streaming texture) against the Pinedra runtime's SDL2; no sound library but SDL (the
# effects; no music, as the hybrid build). WindyCityJess, 2026-12-14; written with the assistance of AI.
# usage: build.sh    -> ~/opendune-pinedra/out/opendune (stripped)
# The tree: origin/master of ~/ionfury/third/opendune (a clone of OpenDUNE; the hybrid build's commit is not taken).
set -e
W=$HOME/opendune-pinedra
SRC=${SRC:-$HOME/ionfury/third/opendune}
R=${PINEDRA_RUNTIME:-$HOME/pinedra/runtime/pinedra-runtime-dev-0.5.74/runtime}
export PATH=$HOME/ionfury/bin:$PATH
rm -rf "$W/src" && mkdir -p "$W/src" "$W/out"
(cd "$SRC" && git archive ${OPENDUNE_REV:-origin/master}) | tar -x -C "$W/src"
# an sdl2-config that answers for the runtime where it lies now
SDLSO=$(ls "$R"/sdl2/lib/libSDL2-2.0.so.0 "$R"/lib/libSDL2-2.0.so.0 2> /dev/null | head -1)
cat > "$W/sdl2-config" <<EOT
#!/bin/sh
for a in "\$@"; do case \$a in
--version) echo 2.30.9 ;;
--cflags) echo "-I$R/sdl2/include/SDL2 -D_REENTRANT" ;;
--libs|--static-libs) echo "$SDLSO -lpthread -ldl -lm" ;;
esac; done
EOT
chmod +x "$W/sdl2-config"
cd "$W/src"
CFLAGS="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-pie" \
LDFLAGS="-no-pie -shared-libgcc -Wl,--allow-shlib-undefined -Wl,-rpath-link,$R/sdl2/lib -L$R/lib" ./configure \
    --host=armv7-neon-linux-gnueabihf --os=UNIX --with-sdl2="$W/sdl2-config" --without-sdl --without-asound --without-pulse \
    --without-oss --without-munt --without-fluid --without-kai > "$W/out/configure.log" 2>&1 || { tail -20 "$W/out/configure.log"; exit 1; }
make -j"$(nproc)" > "$W/out/build.log" 2>&1 || { grep -n -i " error\|undefined reference" "$W/out/build.log" | head -15; tail -5 "$W/out/build.log"; exit 1; }
arm-linux-gnueabihf-strip -o "$W/out/opendune" bin/opendune
arm-linux-gnueabihf-readelf -d "$W/out/opendune" | grep NEEDED
ls -la "$W/out/opendune"
