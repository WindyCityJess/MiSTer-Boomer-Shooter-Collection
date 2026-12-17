#!/bin/bash
# Alien Trilogy, the Linux build of the MiSTer port for tests on a PC (x86-64, headless). WindyCityJess 2026-12-12.
#   build_pc.sh  -> ~/alientrilogy/Alien-Trilogy-Remastered/decompilation/cpp/build/alientrilogy
set -e
A=${AT_REPO:-$HOME/alientrilogy/Alien-Trilogy-Remastered}
HYB=${HYB:-/mnt/c/Users/Jess/Desktop/MiSTer_Collection/shared/Hybrid_MiSTer}
CXX=${CXX:-g++}; CC=${CC:-gcc}
OUT=$A/decompilation/cpp/build; OBJ=$A/mister/obj-${OBJTAG:-pc}; mkdir -p "$OUT" "$OBJ"
CXXFLAGS="${ARCHFLAGS} -std=c++20 -O2 -g -fwrapv -w -I$A/mister/compat -I$A/decompilation/cpp -I$HYB/hps"
C=$A/decompilation/cpp
LIB="OriginalUtilities InputRepeat RuntimeCallbacks TaskScheduler PlayerMovement WorldMovement PlayerStates PlayerControl WeaponRuntime ProjectileRuntime ProjectileSimulation CombatRuntime PlayerDamage DropRendering PickupRuntime PickupScene SoftwareRendering RenderCommands PolygonRasterizer ShaderSpans LevelLoading EnemyRuntime EnemyConstruction EnemyAI EnemySpecialTasks EnemyTask EnemyMovement DoorRuntime"
HOST="LevelExplorer ExplorerPs1Memory ExplorerCoop ExplorerEnemies ExplorerAssets ExplorerAudio ExplorerHud ExplorerLogic ExplorerLighting ExplorerPickups ExplorerObjects ExplorerMission ExplorerMenu ExplorerPresentation"
objs=(); pids=()
# an object is built again when its source, or any header of the game or the Linux layer, is newer
newest=$(ls -t "$C"/*.h "$A"/mister/compat/*.h 2>/dev/null | head -1)
job() { local src=$1 o=$2
    if [ ! -f "$o" ] || [ "$src" -nt "$o" ] || [ "$newest" -nt "$o" ] || [ -n "$REBUILD" ]; then
        echo "  $(basename $src)"; $3 -c "$src" -o "$o" || { rm -f "$o"; echo "FAILED $(basename $src)"; return 1; }
    fi; }
for f in $LIB $HOST; do job "$C/$f.cpp" "$OBJ/$f.o" "$CXX $CXXFLAGS" & pids+=($!); objs+=("$OBJ/$f.o"); done
for f in win32gdi at_mister; do job "$A/mister/$f.cpp" "$OBJ/$f.o" "$CXX $CXXFLAGS" & pids+=($!); objs+=("$OBJ/$f.o"); done
for f in "$HYB"/hps/*.c; do b=$(basename "$f" .c); job "$f" "$OBJ/hyb_$b.o" "$CC ${ARCHFLAGS} -O2 -w -I$HYB/hps" & pids+=($!); objs+=("$OBJ/hyb_$b.o"); done
fail=0; for p in "${pids[@]}"; do wait "$p" || fail=1; done
[ $fail = 0 ] || { echo "build failed"; exit 1; }
$CXX ${ARCHFLAGS} -o "$OUT/alientrilogy" "${objs[@]}" -lpthread -lm ${LDEXTRA}
echo "built $OUT/alientrilogy"
