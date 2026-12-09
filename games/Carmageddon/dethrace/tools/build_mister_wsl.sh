#!/bin/bash
# Cross-build the Dethrace game for the MiSTer in WSL, without Docker: the same
# CMake options as ./build.sh (Danik's, in a Debian bullseye container), with
# the collection's cross toolchain (gcc 14, glibc 2.27 sysroot) in ~/ionfury/bin.
# usage: tools/build_mister_wsl.sh [Release|RelWithDebInfo]   (default RelWithDebInfo, -O2 -g like build.sh)
#   BUILD_DIR   build directory (default build/mister-wsl)
#   EXTRA_CFLAGS / EXTRA_LDFLAGS  added to the flags (tools/pgo.sh style)
# Output: $BUILD_DIR/dethrace (unstripped), $BUILD_DIR/Dethrace (stripped, what goes
# to games/dnk/Dethrace/ on the SD card) and $BUILD_DIR/mh_message.
set -e
cd "$(dirname "$0")/.."
export PATH=$HOME/ionfury/bin:$PATH
TYPE=${1:-RelWithDebInfo}
BUILD_DIR=${BUILD_DIR:-build/mister-wsl}
ARCH_FLAGS='-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-pie'
cmake -S dethrace -B "$BUILD_DIR" -DCMAKE_TOOLCHAIN_FILE="$PWD/toolchain/mister.cmake" \
    -DCMAKE_BUILD_TYPE="$TYPE" -DCMAKE_C_FLAGS_RELWITHDEBINFO='-O2 -g' -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
    -DCMAKE_C_FLAGS="$ARCH_FLAGS $EXTRA_CFLAGS" -DCMAKE_EXE_LINKER_FLAGS="-no-pie -static-libgcc $EXTRA_LDFLAGS" \
    -DDETHRACE_PLATFORM_SDL2=OFF -DDETHRACE_PLATFORM_MISTER=ON -DMISTER_HYBRID_HPS="$PWD/hybrid/hps" \
    -DDETHRACE_SOUND_ENABLED=ON -DDETHRACE_NET_ENABLED=OFF > "$BUILD_DIR.cmake.log" 2>&1 || { tail -30 "$BUILD_DIR.cmake.log"; exit 1; }
cmake --build "$BUILD_DIR" -j"$(nproc)" 2>&1 | grep -E "error|warning: implicit" || true
test -x "$BUILD_DIR/dethrace"
arm-linux-gnueabihf-strip -o "$BUILD_DIR/Dethrace" "$BUILD_DIR/dethrace"
# the launch script's messages on the core's picture (hybrid/tools/mh_message.c)
arm-linux-gnueabihf-gcc $ARCH_FLAGS -O2 -static -Ihybrid/hps -o "$BUILD_DIR/mh_message" \
    hybrid/tools/mh_message.c hybrid/hps/*.c -lpthread -lm
arm-linux-gnueabihf-strip "$BUILD_DIR/mh_message"
echo "glibc needed: $(arm-linux-gnueabihf-objdump -T "$BUILD_DIR/Dethrace" | grep -o 'GLIBC_[0-9.]*' | sort -uV | tail -n 1)"
md5sum "$BUILD_DIR/Dethrace" "$BUILD_DIR/mh_message"
