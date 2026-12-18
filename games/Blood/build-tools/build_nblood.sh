#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# Build Danik's NBlood programs (nblood-bin, rednukem, pcexhumed) for the MiSTer in WSL, without Docker: the
# same make options as NBlood_MiSTer/build.sh with the cross toolchain in ~/ionfury/bin and the static SDL2
# prefix made by hybrid/sdl2/build.sh (sh hybrid/sdl2/build.sh mister build/sdl, once). Applies
# patch_nblood_mister.py first (Blood's Cheats lines, no End Game / Quit in the running games' menus).
# (WindyCityJess, written with AI assistance, 2026-12-02)
# usage: build_nblood.sh [<NBlood_MiSTer clone>]      default ~/ionfury/third/NBlood_MiSTer   -> build/mister/
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT=${1:-$HOME/ionfury/third/NBlood_MiSTer}
export PATH=$HOME/ionfury/bin:$PATH
PREFIX=$ROOT/build/sdl/mister/prefix
[ -x "$PREFIX/bin/sdl2-config" ] || { echo "no SDL prefix: sh $ROOT/hybrid/sdl2/build.sh mister $ROOT/build/sdl" >&2; exit 1; }
python3 "$HERE/patch_nblood_mister.py" "$ROOT/nblood"
python3 "$HERE/patch_crosshair_projected.py" "$ROOT/nblood"   # the crosshair where the shot lands (2026-12-04)
python3 "$EDUKE32/shared/EDuke32/build-tools/patch_ads.py" "$ROOT/nblood"   # R3: aim down the barrel (2026-12-04)
python3 "$EDUKE32/shared/EDuke32/build-tools/patch_r3center.py" "$ROOT/nblood"   # R3 centers the view, L3 + R3 aim down the barrel (2026-12-14)
python3 "$HERE/patch_nbloodrumble.py" "$ROOT/nblood"   # the OSD rumble strength line (2026-12-14)
python3 "$HERE/patch_nbloodhelp.py" "$ROOT/nblood"   # the RTCM help pages: Rides Again, Blood, PowerSlave (2026-12-04)
python3 "$HERE/patch_blooddmgdir.py" "$ROOT/nblood"   # damage direction indicators in Blood (2026-12-15)
python3 "$HERE/patch_rrdmgdir.py" "$ROOT/nblood"   # damage direction indicators in Redneck Rampage (2026-12-15)
python3 "$HERE/patch_nbloodspeed.py" "$ROOT/nblood"   # Game Speed line on the OSD Cheats page (2026-12-15)
python3 "$HERE/patch_rrcomfort.py" "$ROOT/nblood"   # Redneck Rampage: View bob / Weapon sway / Screen shake / Screen flashes (2026-12-16)
python3 "$HERE/patch_bloodcomfort.py" "$ROOT/nblood"   # Blood: Screen shake / Screen flashes in Game Setup (2026-12-16)
python3 "$HERE/patch_exhumedcomfort.py" "$ROOT/nblood"   # PowerSlave: OSD View Bob / Screen Flashes (2026-12-16)
python3 "$HERE/patch_extest.py" "$ROOT/nblood"   # PowerSlave: ex_test_level.txt test switch (2026-12-17)
python3 "$HERE/patch_nbloodlogos.py" "$ROOT/nblood"   # Blood / Redneck Rampage: company logos skipped (2026-12-16)
python3 "$HERE/patch_nblooddifficulty.py" "$ROOT/nblood"   # Difficulty line on the OSD Cheats page (2026-12-15)
python3 "$HERE/patch_exrumble.py" "$ROOT/nblood"   # PowerSlave: rumble for hits and recoil (2026-12-16)
cd "$ROOT"
MAKEOPTS=(MISTER_HYBRID=1 PRETTY_OUTPUT=0 LTO=0 "obj=$ROOT/build/mister/obj" "SDLCONFIG=$PREFIX/bin/sdl2-config"
          RELEASE=1 CROSS=arm-linux-gnueabihf- ARCH=armv7l
          "OPTOPT=-mcpu=cortex-a9 -mfpu=neon -mfloat-abi=hard -fno-pie"
          "CUSTOMOPT=-static-libstdc++ -static-libgcc")
mkdir -p build/mister
LOG=build/mister/make.log
make -C nblood -j"$(nproc)" blood rr exhumed "${MAKEOPTS[@]}" > "$LOG" 2>&1 || { tail -40 "$LOG"; exit 1; }
mv -f nblood/nblood build/mister/nblood-bin
mv -f nblood/rednukem build/mister/rednukem
mv -f nblood/pcexhumed build/mister/pcexhumed
ls -la build/mister/nblood-bin build/mister/rednukem build/mister/pcexhumed
md5sum build/mister/nblood-bin build/mister/rednukem build/mister/pcexhumed
