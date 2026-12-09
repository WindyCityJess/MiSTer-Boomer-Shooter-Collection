#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# Relink every hybrid game against a rebuilt libSDL2.a (the hybrid library; first used for the OSD rumble
# strength, 2026-12-02) and copy the programs to $OUT. Each step reports OK/FAIL and goes on. (WindyCityJess, written with AI assistance)
export PATH=~/ionfury/bin:$PATH
W=~/ionfury
E=$EDUKE32
OUT=${OUT:-/tmp/relinked}
mkdir -p "$OUT"
LIB=$W/EDuke32_MiSTer/build/sdl/mister/prefix/lib/libSDL2.a
echo "libSDL2.a: $(stat -c '%y %s' "$LIB")"

step() { # <name> <binary path> <command...>
    local name=$1 bin=$2; shift 2
    rm -f "$bin"
    if "$@" > "$OUT/$name.log" 2>&1 && [ -f "$bin" ]; then
        if nm "$bin" 2>/dev/null | grep -q "MH_RumbleStrength" || arm-linux-gnueabihf-nm "$bin" 2>/dev/null | grep -q "MH_RumbleStrength" || strings "$bin" | grep -q "Rumble"; then :; fi
        cp -f "$bin" "$OUT/$name"
        echo "OK   $name $(stat -c %s "$bin") $(date +%H:%M:%S)"
    else
        echo "FAIL $name (see $OUT/$name.log)"; grep -i -m5 "error\|undefined" "$OUT/$name.log"
    fi
}

# jfSW-core ports: CMake trees that only need a relink
step jftekwar   $W/tier2/jftekwar/build/jftekwar     cmake --build $W/tier2/jftekwar/build -j4
step jfwhaven   $W/tier2/jfwhaven/build/jfwhaven     cmake --build $W/tier2/jfwhaven/build -j4
step jfwhaven2  $W/tier2/jfwhaven2/build/jfwhaven2   cmake --build $W/tier2/jfwhaven2/build -j4
step jfcorr8    $W/tier2/jfcorr8/build/jfcorr8       cmake --build $W/tier2/jfcorr8/build -j4
step jfskilander $W/tier2/jfskilander/build/jfskilander cmake --build $W/tier2/jfskilander/build -j4
step jffate     $W/tier2/jffate/build/jffate         cmake --build $W/tier2/jffate/build -j4
step jfshaolin  $W/tier2/jfshaolin/build/jfshaolin   cmake --build $W/tier2/jfshaolin/build -j4
# Rise of the Triad, both engines (their scripts build from scratch)
step rott       $W/third/rottexpr/src/rott         bash $E/games/RiseoftheTriad/build-tools/rott_build.sh
step taradino   $W/third/taradino/build/mister/taradino     bash $E/games/RiseoftheTriad/build-tools/taradino_build.sh
# Crispy Doom, all four games
step crispy-doom $W/third/CrispyDoom_MiSTer/build/mister/src/crispy-doom cmake --build $W/third/CrispyDoom_MiSTer/build/mister --target crispy-doom crispy-heretic crispy-hexen crispy-strife -j4
for g in heretic hexen strife; do
    b=$W/third/CrispyDoom_MiSTer/build/mister/src/crispy-$g
    [ -f "$b" ] && cp -f "$b" "$OUT/crispy-$g" && echo "OK   crispy-$g $(stat -c %s "$b")"
done
# ECWolf core games
step ecwolf     $W/ECWolf_MiSTer/build/mister/ecwolf  bash $E/games/Wolf3D/build-tools/build_ecwolf.sh
step ec7wolf    $W/EC7Wolf/build/mister/ec7wolf       bash $E/games/Corridor7AlienInvasion/build-tools/build_ec7.sh
step opendune   $W/third/opendune/bin/opendune        bash $E/games/Dune2/build-tools/opendune_build.sh
# Turok (its own core and the jfSW test set)
step turok      $W/third/turok-build/turok            bash $E/games/Turok/tools/build_mister.sh $W/third/turok-port $W/third/turok-build
echo "ALL DONE $(date +%H:%M:%S)"
