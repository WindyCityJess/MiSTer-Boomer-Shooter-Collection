#!/bin/sh
# Gunman Chronicles' game libraries for the Pinedra build of Xash3D (games/HalfLife/pinedra: the same engine runs
# Half-Life, Opposing Force, Blue Shift and this). Rewolf's gunman.dll and client.dll are Windows x86 programs with
# no source, so the game logic is hammermaps' open reconstruction, the Gunman Chronicles SDK
# (https://github.com/hammermaps/halflife-updated-gunman, branch gunman, Half-Life Updated based, Valve's HL SDK
# license), built for ARM with FreeVGUI in the client (patch_arm.py).
# WindyCityJess, 2026-12-18; written with the assistance of AI.
#   build_gamelibs.sh  -> ~/gunman-pinedra/out/rewolf/{cl_dlls/client_armv7hf.so,dlls/gunman_armv7hf.so}
# SRC: the SDK clone (default ~/gunman/halflife-updated-gunman, left as it is; the build works on a copy).
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=${SRC:-$HOME/gunman/halflife-updated-gunman}
W=$HOME/gunman-pinedra
XASH=${XASH:-$HOME/xash3d-pinedra/xash3d}
R=${PINEDRA_RUNTIME:-$HOME/pinedra/runtime/pinedra-runtime-dev-0.5.74/runtime}
export PATH=$HOME/ionfury/bin:$PATH
X=arm-linux-gnueabihf
mkdir -p "$W/out"
rsync -a --delete --exclude .git --exclude build "$SRC/" "$W/src/"
git -C "$SRC" log -1 --format='%H %ad %s' --date=short > "$W/out/SDK_COMMIT.txt"
python3 "$HERE/patch_arm.py" "$W/src"
# every build starts from scratch (2026-12-21): rsync puts the SDK's files back with their old times, so when a
# patch is taken back (or SPRDBG switched), make kept the objects of the patched files: the client installed on
# 2026-12-19 (md5 38109c73) held a CHud::VidInit (`ScreenWidth > 640`) that no commit has, and was not
# reproducible. Two builds from scratch give identical libraries. GUNMAN_INCREMENTAL=1 keeps the build folder
# (quicker while trying something; never for a build that is committed or installed).
[ "${GUNMAN_INCREMENTAL:-0}" = 1 ] && grep -qx "${SPRDBG:-0}" "$W/build/.sprdbg" 2> /dev/null || rm -rf "$W/build"
mkdir -p "$W/build" && echo "${SPRDBG:-0}" > "$W/build/.sprdbg"
# SPRDBG=1: a test client that logs what draws large HUD pictures (patch_sprdbg.py)
[ "${SPRDBG:-0}" = 1 ] && python3 "$HERE/patch_sprdbg.py" "$W/src"
cmake -S "$W/src" -B "$W/build" -DCMAKE_TOOLCHAIN_FILE="$HERE/arm_toolchain.cmake" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$W/inst/rewolf" -DGunman_Xash3D=ON \
    -DCMAKE_CXX_FLAGS="-idirafter $HOME/pinedra/glinc -ffile-prefix-map=$W/src=. -ffile-prefix-map=$XASH=xash3d" \
    -DCMAKE_C_FLAGS="-ffile-prefix-map=$W/src=. -ffile-prefix-map=$XASH=xash3d" \
    -DFREEVGUI_DIR="$XASH/3rdparty/freevgui" -DXASH_ENGINE_DIR="$XASH/engine" \
    -DPINEDRA_SDL2="$R/sdl2/lib/libSDL2-2.0.so.0" > "$W/out/configure.log" 2>&1 || { tail -30 "$W/out/configure.log"; exit 1; }
cmake --build "$W/build" -j"$(nproc)" > "$W/out/build.log" 2>&1 || { grep -E "error|undefined" "$W/out/build.log" | head -40; tail -10 "$W/out/build.log"; exit 1; }
mkdir -p "$W/out/rewolf/cl_dlls" "$W/out/rewolf/dlls"
C=$(find "$W/build" -name client.so | head -1); S=$(find "$W/build" -name hl.so | head -1)
# the engine adds the CPU to the names of gameinfo.txt (dlls/gunman.so -> dlls/gunman_armv7hf.so)
cp "$C" "$W/out/client.debug.so"; cp "$S" "$W/out/gunman.debug.so"
$X-strip -o "$W/out/rewolf/cl_dlls/client_armv7hf.so" "$C"
$X-strip -o "$W/out/rewolf/dlls/gunman_armv7hf.so" "$S"
$X-nm -D --defined-only "$W/out/rewolf/cl_dlls/client_armv7hf.so" | grep -E " (InitVGUISupportAPI|F|Initialize)$" || true
ls -la "$W/out/rewolf/cl_dlls" "$W/out/rewolf/dlls"
