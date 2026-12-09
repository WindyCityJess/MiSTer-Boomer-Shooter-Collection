#!/bin/bash
# Build each game twice and check that the second build changes nothing in its source tree: every patch script
# must see its own work and leave it alone (WindyCityJess, written with AI assistance, 2026-12-08). Three patches
# added their code again at every build until then (Shadow Warrior, Rock'n Shaolin, Corridor 7).
#   usage: check_build_idempotent.sh [name ...]      (default: every game below)
# Runs in WSL. Logs go to $SCRATCH/idem/<name>.{1,2}.log; a failing game lists the files that changed.
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"
W=~/ionfury; G=$EDUKE32/games
# name | build command | source tree
GAMES=(
  "crispy|$G/Doom/build-tools/build_crispy.sh|$W/third/CrispyDoom_MiSTer/crispydoom"
  "ecwolf|$G/Wolf3D/build-tools/build_ecwolf.sh|$W/ECWolf_MiSTer/ecwolf"
  "ec7wolf|$G/Corridor7AlienInvasion/build-tools/build_ec7.sh|$W/EC7Wolf"
  "nblood|$G/Blood/build-tools/build_nblood.sh|$W/third/NBlood_MiSTer"
  "jfsw|$G/ShadowWarrior/build-tools/build_sw.sh|$W/jfSW_MiSTer"
  "shaolin|$G/RocknRollShaolin/build-tools/q_shaolin.sh arm|$W/tier2/jfshaolin"
  "tekwar|$G/TekWar/build-tools/q_tekwar.sh|$W/tier2/jftekwar"
  "whaven|$G/Witchaven/build-tools/q_whaven.sh|$W/tier2/jfwhaven"
  "whaven2|$G/Witchaven2/build-tools/q_wh2full.sh|$W/tier2/jfwhaven2"
  "corr8|$G/Corridor8GalacticWars/build-tools/q_c8full.sh|$W/tier2/jfcorr8"
  "skilander|$G/Skilander/build-tools/q_skilander.sh|$W/tier2/jfskilander"
  "fate|$G/Fate/build-tools/q_fate.sh|$W/tier2/jffate"
  # added 2026-12-08: the builds that apply patch scripts (EDuke32's wsl_duke.sh, Unreal Tournament, Carmageddon,
  # Half-Life and Terminator's own engine patch nothing at build time)
  "rott|$G/RiseoftheTriad/build-tools/rott_build.sh|$W/third/rottexpr"
  "taradino|$G/RiseoftheTriad/build-tools/taradino_build.sh|$W/third/taradino"
  "dune2|$G/Dune2/build-tools/opendune_build.sh|$W/third/opendune"
  "outrun|$G/OutRun/build-tools/cannonball_build.sh|$W/third/cannonball"
  "turok|$G/Turok/tools/build_mister.sh $W/third/turok-port|$W/third/turok-port"
)
L=${SCRATCH:-/tmp}/idem; mkdir -p "$L"
snap() {  # md5 of every source file under $1, build output left out
  (cd "$1" && find . -type f \( -name '*.c' -o -name '*.cpp' -o -name '*.h' -o -name '*.hpp' -o -name '*.txt' -o -name '*.cmake' \) \
     -not -path '*/build/*' -not -path './build*' -not -path '*/.git/*' -print0 | LC_ALL=C sort -z | xargs -0 md5sum)
}
fail=0
for row in "${GAMES[@]}"; do
  IFS='|' read -r name cmd tree <<< "$row"
  [ $# -gt 0 ] && [[ " $* " != *" $name "* ]] && continue
  bash $cmd > "$L/$name.1.log" 2>&1; r1=$?
  snap "$tree" > "$L/$name.a.md5"
  bash $cmd > "$L/$name.2.log" 2>&1; r2=$?
  snap "$tree" > "$L/$name.b.md5"
  if [ $r1 -ne 0 ] || [ $r2 -ne 0 ]; then echo "BUILD FAILED $name (exit $r1/$r2; $L/$name.*.log)"; fail=1; continue; fi
  if cmp -s "$L/$name.a.md5" "$L/$name.b.md5"; then echo "OK   $name"
  else echo "GREW $name:"; diff "$L/$name.a.md5" "$L/$name.b.md5" | grep '^>' | awk '{print "       " $3}'; fail=1; fi
done
exit $fail
