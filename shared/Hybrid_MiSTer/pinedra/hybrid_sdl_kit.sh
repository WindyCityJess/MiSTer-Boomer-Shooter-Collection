# Sourced by a game's Pinedra build script (bash): the pieces a game written for the hybrid core's SDL2 needs to be
# built for the Pinedra GPU core with its sources as they are (pinedra/mister_pinedra_sdl.h).
#   W        the work folder (made)        REPO   this repository's root
#   PND_MIXER_INC   (optional) the folder of SDL_mixer.h, for a game that links SDL_mixer
# gives
#   $W/mh/libmh.a   the hybrid library on its Pinedra bridge + the SDL shim (+ the presenter of
#                   mister_pinedra_present.h)
#   $W/pc/sdl2.pc   a pkg-config answer for the Pinedra runtime's shared SDL2 (PKG_CONFIG_PATH / _LIBDIR)
#   PND_CFLAGS      -DMISTER_PINEDRA, the library's include paths and -include mister_pinedra_sdl.h
#   PND_SDL_CFLAGS  the runtime's SDL2 headers, where the game's build system does not find them (pkg-config)
#   PND_LDFLAGS     the link switches of a Pinedra program      PND_LIBS   libmh.a, the runtime's SDL2 and the rest
#   R, X, SDLSO     the runtime, the cross prefix, the runtime's libSDL2
# WindyCityJess, 2026-12-14; written with the assistance of AI.
R=${PINEDRA_RUNTIME:-$HOME/pinedra/runtime/pinedra-runtime-dev-0.5.74/runtime}
X=arm-linux-gnueabihf
export PATH=$HOME/ionfury/bin:$PATH
SDLSO=$(ls "$R"/sdl2/lib/libSDL2-2.0.so.0 "$R"/lib/libSDL2-2.0.so.0 2> /dev/null | head -1)
rm -rf "$W/hybrid" "$W/mh" "$W/pc" && mkdir -p "$W/hybrid" "$W/mh" "$W/pc"
(cd "$REPO" && git archive HEAD shared/Hybrid_MiSTer/hps shared/Hybrid_MiSTer/tools shared/Hybrid_MiSTer/pinedra) | tar -x -C "$W/hybrid" --strip-components=2
_ARM="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard"
for _f in "$W"/hybrid/hps/*.c "$W/hybrid/pinedra/mister_pinedra_sdl.c" "$W/hybrid/pinedra/mister_pinedra_present.c"; do
    $X-gcc -O2 -g $_ARM -DMISTER_PINEDRA -I"$W/hybrid/hps" -I"$W/hybrid/pinedra" -I"$R/sdl2/include/SDL2" -c "$_f" -o "$W/mh/$(basename "${_f%.c}").o"
done
# PND_MIXER_INC=<folder of SDL_mixer.h>, set before this file is sourced: a game that links SDL_mixer (its
# Mix_OpenAudio() goes to the shim: mister_pinedra_sdlmixer.c)
[ -z "$PND_MIXER_INC" ] || $X-gcc -O2 -g $_ARM -DMISTER_PINEDRA -I"$W/hybrid/hps" -I"$W/hybrid/pinedra" -I"$R/sdl2/include/SDL2" -idirafter "$PND_MIXER_INC" -c "$W/hybrid/pinedra/mister_pinedra_sdlmixer.c" -o "$W/mh/mister_pinedra_sdlmixer.o"
rm -f "$W/mh/libmh.a" && $X-ar rcs "$W/mh/libmh.a" "$W"/mh/*.o
cat > "$W/pc/sdl2.pc" <<EOT
Name: sdl2
Description: the Pinedra runtime's SDL2 (shared)
Version: 2.30.9
Libs: $SDLSO
Libs.private: -lpthread -ldl -lm
Cflags: -I$R/sdl2/include/SDL2 -D_REENTRANT
EOT
PND_CFLAGS="$_ARM -DMISTER_PINEDRA=1 -I$W/hybrid/hps -I$W/hybrid/pinedra -include $W/hybrid/pinedra/mister_pinedra_sdl.h"
# for a build system that does not find the runtime's SDL2 by itself
PND_SDL_CFLAGS="-I$R/sdl2/include/SDL2 -D_REENTRANT"
PND_LDFLAGS="-no-pie -shared-libgcc -Wl,--allow-shlib-undefined -Wl,-rpath-link,$R/sdl2/lib -L$R/lib"
PND_LIBS="$W/mh/libmh.a $SDLSO -lpthread -ldl -lrt -lm"
