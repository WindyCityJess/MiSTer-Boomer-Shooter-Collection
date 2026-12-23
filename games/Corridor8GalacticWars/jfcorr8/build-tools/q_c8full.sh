. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# Corridor 8: Galactic Wars on JonoF's jfbuild (MiSTer branch): fresh copies of
# the DOS sources, the port's modules, the transformations, a build, and a
# classification of what is left. Idempotent: run it after every script change.
# the port's own modules and patch scripts live in this folder (they were in a session scratchpad before 2026-12-03)
B=$EDUKE32/games/Corridor8GalacticWars/build-tools
export PATH=~/ionfury/bin:$PATH
T=${C8TREE:-$HOME/ionfury/tier2/jfcorr8};   # C8TREE: another tree (a debug build beside the shared one)
 C="$EDUKE32/games/Corridor8GalacticWars/data/CORR8 SRC"; JF=~/ionfury/tier2/jfwhaven/src
rm -rf $T && cp -r ~/ionfury/tier2/jfwhaven $T && rm -rf $T/build $T/src
mkdir -p $T/src
# the modules the makefile builds (the upper-case files are the newest)
for f in CORR7.C CORR7ACT.C CORR7CFG.C CORR7EFF.C CORR7ENG.C CORR7GAM.C CORR7GFX.C CORR7KBD.C CORR7MEN.C CORR7MUL.C CORR7PLR.C CORR7SMK.C CORR7SND.C CORR7TMR.C CORR7WEP.C PROFILE.C READCFG.C; do
  # the data copy's files are named CORR8* since 2026-12-16 (CORR7* in the original release); the working names stay
  # corr7* until patch_c8rename.py, which every patch script expects
  lc=$(echo $f | tr A-Z a-z); src=$(find "$C" -maxdepth 1 \( -iname "$f" -o -iname "${f/CORR7/CORR8}" \) | head -1); [ -n "$src" ] && tr -d '\r' < "$src" | expand -t 4 > $T/src/$lc || echo "missing $f"
done
for f in $(cd "$C" && ls | grep -i '\.h$\|\.def$'); do lc=$(echo $f | tr A-Z a-z | sed 's/^corr8/corr7/'); tr -d '\r' < "$C/$f" | expand -t 4 > $T/src/$lc; done
# JonoF's modules that carry over, and the port's own
for f in b5compat.c version.c version.h mister_port.c mister_port.h; do cp $JF/$f $T/src/$f; done
cp "$B/c8/sos.h" "$B/c8/sosemu.c" "$B/c8/c8port.c" "$B/c8/c8port.h" $T/src/
cp "$B/c8/sos.h" $T/src/sosm.h
# the DOS compiler's long is the engine's int
for f in $T/src/corr7*.c $T/src/corr7*.def $T/src/corr7.h $T/src/icorp.h $T/src/c7cntrl.h $T/src/readcfg.c $T/src/readcfg.def $T/src/profile.c $T/src/profile.h; do [ -f $f ] && sed -i -E 's/\blong\b/int/g' $f; done
# the DOS headers and the libraries the port does not have: their includes dropped
python3 - $T <<'PY'
import sys, glob, os, re
t = sys.argv[1]
B = chr(92)
have = set(os.path.basename(f).lower() for f in glob.glob(t + '/src/*.h') + glob.glob(t + '/src/*.def') + glob.glob(t + '/jfbuild/include/*.h') + glob.glob(t + '/jfaudiolib/include/*.h'))
for f in glob.glob(t + '/src/*.[ch]') + glob.glob(t + '/src/*.def'):
    if os.path.basename(f) in ('sosemu.c', 'c8port.c', 'c8port.h', 'sos.h', 'sosm.h', 'mister_port.c', 'b5compat.c', 'version.c'):
        continue
    s = open(f, encoding='latin1', newline='').read()
    s = s.replace('<sys' + B + 'types.h>', '<sys/types.h>').replace('<sys' + B + 'stat.h>', '<sys/stat.h>')
    s = re.sub(r'(?mi)^#include[ \t]*<(memcheck|dos|conio|graph|malloc|windows|io|process|i86|bios|direct|share|pmpro|netnow|smack|dpmi)' + B + '.h>[^\n]*\n', '', s)
    def keep(m):
        name = m.group(1).lower()
        return m.group(0) if name in have else '// ' + m.group(0) + '  /* not in the port */'
    s = re.sub(r'(?m)^#include[ \t]*"([^"]+)"', keep, s)
    open(f, 'w', encoding='latin1', newline='').write(s)
PY
python3 "$B/c8/port_c8.py" $T || exit 1
python3 "$EDUKE32/shared/jf-mister-tools/patch_cheats.py" $T jfcorr8 || exit 1
python3 "$B/patch_c8menu.py" $T || exit 1
python3 "$EDUKE32/games/Corridor8GalacticWars/build-tools/patch_c8quit.py" $T || exit 1   # no QUIT in a running mission's menu (2026-12-02)
python3 "$B/patch_c8joy.py" $T || exit 1
python3 "$B/patch_c8crash.py" $T || exit 1
python3 "$B/patch_c8use.py" $T || exit 1
python3 "$B/patch_c8hitscan.py" $T || exit 1
python3 "$B/patch_c8music.py" $T || exit 1
python3 "$EDUKE32/games/Witchaven/build-tools/misterpad/unpatch_padnames.py" $T src/c8port.c || exit 1
# CMake: the Witchaven list with the game's modules in place of Witchaven's
python3 - $T <<'PY'
import os, sys, re
t = sys.argv[1]
s = open(os.path.join(t, 'CMakeLists.txt')).read()
s = s.replace('project(jfwhaven C)', 'project(jfcorr8 C)').replace('add_executable(jfwhaven', 'add_executable(jfcorr8').replace('jfwhaven PRIVATE', 'jfcorr8 PRIVATE')
mods = ['src/' + f for f in sorted(os.listdir(os.path.join(t, 'src'))) if f.endswith('.c')]
s = re.sub(r'(?m)^\tsrc/[a-z0-9_]+\.c\n', '', s)
s = s.replace('\tlibsmacker/smacker.c\n', '\tlibsmacker/smacker.c\n\n\t' + '\n\t'.join(mods) + '\n')
open(os.path.join(t, 'CMakeLists.txt'), 'w').write(s)
print('modules:', len(mods))
PY
python3 "$EDUKE32/games/Witchaven/build-tools/patch_dpadstrafe.py" $T/jfbuild || exit 1
python3 "$EDUKE32/games/Witchaven/build-tools/patch_dpadstrafe_game.py" $T corr8 || exit 1
python3 "$EDUKE32/games/Witchaven/build-tools/patch_stickdpad.py" $T corr8 || exit 1   # the left stick is not the d-pad in play (2026-12-02)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_padads.py" $T || exit 1   # R3: aim down the barrel (2026-12-04)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_r3center_jf.py" $T || exit 1   # R3 centers the view (c8design.c takes the tap), L3 + R3 aim down the barrel (2026-12-15)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_padtriggers.py" $T || exit 1   # R2 fires like R (2026-12-04)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_padtriggerl.py" $T || exit 1   # L2 as a pad bit / key (2026-12-04)
python3 "$EDUKE32/games/Corridor8GalacticWars/build-tools/patch_c8triggerl.py" $T || exit 1   # L2 = next weapon (2026-12-04)
python3 "$EDUKE32/games/Witchaven/build-tools/patch_tier2crosshair.py" $T c8 || exit 1   # the cross where the shot lands (2026-12-04)
python3 "$B/patch_c8design.py" $T || exit 1   # the design packet: missions, characters, power-ups, cards, wall units, objectives, Camera Eye (2026-12-14)
python3 "$B/patch_c8weapsets.py" $T || exit 1   # each side its own weapons: [ALIENWEAPONn] in corr8.ini (2026-12-15)
python3 "$B/patch_c8quicksave.py" $T || exit 1   # quick save before the save menu crashed (2026-12-14)
python3 "$B/patch_c8sndbuf.py" $T || exit 1   # sound buffers 128 KB, no WAV past its buffer (2026-12-14)
python3 "$B/patch_c8voxguard.py" $T || exit 1   # no voxel drawing without a model (2026-12-14)
python3 "$B/patch_c8gore.py" $T || exit 1   # reused gore chunks start with clean flags (2026-12-15)
python3 "$B/patch_c8sectguard.py" $T || exit 1   # a move into no sector no longer crashes (2026-12-15)
python3 "$B/patch_c8menufd.py" $T || exit 1   # the menus in Freedoom's manner: letters by their widths, one pointer left (2026-12-15)
python3 "$B/patch_c8demo.py" $T || exit 1   # a recorded demo behind the title menu, as Freedoom's (2026-12-15)
python3 "$B/patch_c8gameclock.py" $T || exit 1   # a tic clock for the game's own timing: demos play back as recorded (2026-12-16)
python3 "$B/patch_c8qol.py" $T || exit 1   # the jfSW core's Game Speed and Difficulty lines (2026-12-16)
python3 "$B/patch_c8runtoggle.py" $T || exit 1   # L3 = run on / off (2026-12-17)
python3 "$B/patch_c8sticksens.py" $T || exit 1   # the L. / R. Stick Sensitivity lines (2026-12-17)
python3 "$B/patch_c8fov.py" $T || exit 1   # the Field of View line (2026-12-17)
python3 "$B/patch_c8deadzone.py" $T || exit 1   # Joystick Options: DEAD ZONE (QOL C6, 2026-12-17)
python3 "$B/patch_c8center.py" $T || exit 1   # R3 held = LOOK CENTER (QOL C4, 2026-12-17)
python3 "$B/patch_c8layout.py" $T || exit 1   # L crouch, Y next weapon, L2 previous weapon (QOL C1 / C9, 2026-12-17)
python3 "$B/patch_c8msgtext.py" $T || exit 1   # the message lines readable: a shadow, the brighter shades (2026-12-17)
python3 "$B/patch_c8padbind.py" $T || exit 1   # Joystick Options > PAD BUTTONS: the pad's buttons bound in the game (QOL C1, 2026-12-17)
python3 "$B/patch_c8exit.py" $T || exit 1   # the game leaves on SIGTERM: the control settings and the run log are kept (2026-12-23)
python3 "$B/patch_c8rename.py" $T || exit 1  # the files and texts take the name Corridor 8 (last: the patches find the original names) (2026-12-15)
[ -n "$C8DEBUG" ] && { python3 "$B/patch_c8mvtrap.py" $T || exit 1; }   # debug builds: the voice list trap (2026-12-14)
# the crash reporter (mister_crash.c, 2026-11-19)
cp "$EDUKE32/shared/jf-mister-tools/mister_crash.c" $T/src/; grep -q mister_crash.c $T/CMakeLists.txt || sed -i "s|\tsrc/mister_port.c|\tsrc/mister_port.c\n\tsrc/mister_crash.c|" $T/CMakeLists.txt
R=~/ionfury/EDuke32_MiSTer; PREFIX=$R/build/sdl/mister/prefix
BT=Release; CF="-funwind-tables -fno-omit-frame-pointer"; [ -n "$C8DEBUG" ] && { BT=Debug; CF="-O0 -fno-omit-frame-pointer -funwind-tables -g"; }
cmake -S $T -B $T/build -DCMAKE_BUILD_TYPE=$BT "-DCMAKE_C_FLAGS=$CF" -DCMAKE_TOOLCHAIN_FILE=$R/hybrid/toolchain/mister.cmake -DCMAKE_FIND_ROOT_PATH=$PREFIX -DCMAKE_PREFIX_PATH=$PREFIX -DMISTER_HYBRID=ON "-DCMAKE_EXE_LINKER_FLAGS=-no-pie -static-libgcc" > $T/cmake.log 2>&1 || { tail -5 $T/cmake.log; exit 1; }
cmake --build $T/build -j"$(nproc)" -- -k > $T/build.log 2>&1
echo "== errors per file"; grep -o "src/[a-z0-9_]*\.[ch]:[0-9]*:[0-9]*: error" $T/build.log | cut -d: -f1 | sort | uniq -c | sort -rn
echo "== error kinds"; grep "error:" $T/build.log | sed -E "s/.*error: //" | sed -E "s/'[^']*'/X/g" | sort | uniq -c | sort -rn | head -24
echo "== undefined (link)"; grep "undefined reference" $T/build.log | sed -E "s/.*undefined reference to .([A-Za-z_0-9]+).*/\1/" | sort | uniq -c | sort -rn | head -40
ls -la $T/build/jfcorr8 2>/dev/null
