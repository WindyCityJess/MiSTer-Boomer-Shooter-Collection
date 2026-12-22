#!/bin/bash
# build_driver.sh SRC WORK: Pinedra's libGL.so.1 from SRC (a pinedra-gpu tree at the tag driver-v0.5.83; it worked
# on 0.5.82 the same way) without and with the local patches in this folder, exactly as ports/runtime/build.sh's
# "gl" step builds it, in the pinedra-arm docker image (driver/docker/Dockerfile; on this PC the "pinedra-build" WSL distro has it). Run inside a Linux with docker:
#
#     wsl -d pinedra-build -e bash build_driver.sh /mnt/c/Users/Jess/Home/Claude/cores/pinedra/pinedra-gpu-main /root/pgc
#
# Out: WORK/orig/libGL.so.1 (the release's build; it must match the release, or the toolchain differs: 0.5.83's SDK
# has md5 3729349022c30ad96c2933d0ce925988, 0.5.82 (Pinedra GPU 20261218) installed 75fd67afbad7b91a5a8738bc6be2116e)
# and WORK/patched/libGL.so.1. The Windows checkout has CRLF line ends: they are taken out of the copies first (a CR
# in driver/VERSION breaks PND_VERSION).
# Local patches, applied in order: b1221-texture-heap.patch (README.md). Test tool of the collection, WindyCityJess.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=$(cd "$1" && pwd)
mkdir -p "$2"
W=$(cd "$2" && pwd)
# docker's daemon does not start with the distro (after wsl --shutdown, for one)
docker info > /dev/null 2>&1 || service docker start > /dev/null 2>&1
for i in $(seq 30); do docker info > /dev/null 2>&1 && break; sleep 1; done
docker info > /dev/null 2>&1 || { echo "docker is not running"; exit 1; }
build() {   # TREE OUT
    docker run --rm -v "$2:/w" -v "$1:/repo:ro" -w /w pinedra-arm bash -e -c '
CC=arm-linux-gnueabihf-gcc
ARCH="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard"
rm -rf /w/gl-build && mkdir -p /w/gl-build && cd /w/gl-build
for f in /repo/driver/src/*.c; do
    $CC -c -std=gnu11 -O2 -fPIC -ffp-contract=off -fno-fast-math $ARCH -DPND_VERSION="\"$(cat /repo/driver/VERSION)\"" \
        -o "$(basename "$f" .c).o" "$f"
done
$CC -shared $ARCH -Wl,-soname,libGL.so.1 -Wl,--version-script=/repo/ports/runtime/libGL.map -Wl,--no-undefined \
    -o /w/libGL.so.1 ./*.o -lm -lpthread -ldl
rm -rf /w/gl-build'
}
for v in orig patched; do
    rm -rf "$W/src-$v" "$W/$v"
    mkdir -p "$W/src-$v" "$W/$v"
    cp -r "$SRC/driver" "$SRC/ports" "$W/src-$v/"
    grep -rlI $'\r' "$W/src-$v" | xargs -r sed -i 's/\r$//'
done
# the patches, applied in the image (it has patch(1); the pinedra-build distro does not)
docker run --rm -v "$W/src-patched:/t" -v "$HERE:/p:ro" -w /t pinedra-arm bash -e -c '
for p in /p/b1221-texture-heap.patch; do patch -s -p1 < "$p"; done'
build "$W/src-orig" "$W/orig"
build "$W/src-patched" "$W/patched"
md5sum "$W/orig/libGL.so.1" "$W/patched/libGL.so.1"
