#!/bin/bash
# native rebuild of the MiSTer d1x/d2x (the build.sh scons step without docker)
export PATH=$HOME/ionfury/bin:$PATH
ROOT=$HOME/ionfury/third/DXXRebirth_MiSTer
PREFIX=$ROOT/build/sdl/mister/prefix
cd $ROOT/dxxrebirth
ARCH="-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-pie -fno-tree-vectorize"
PKG_CONFIG_LIBDIR=$PREFIX/lib/pkgconfig PKG_CONFIG_PATH= scons -j$(nproc) builddir=../build/mister \
  CXX=arm-linux-gnueabihf-g++ CXXFLAGS="-O2 $ARCH" LINKFLAGS="-no-pie -static-libstdc++ -static-libgcc" host_platform=linux \
  sdl2=1 opengl=0 mister_hybrid=1 sdlimage=1 sdlmixer=1 adlmidi=runtime \
  use_tracker=0 ipv6=0 screenshot=none verbosebuild=0 ../build/mister
