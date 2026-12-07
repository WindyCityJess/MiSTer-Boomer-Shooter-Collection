#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# Regenerates 01/03/04/05/08 from the pull-request clones (the branches as they are on GitHub), not
# from the WSL build trees: the build trees carry Jess's own preferences (d-pad strafe, A/B swap)
# that are not in the pull requests (2026-11-24). Run in Git Bash on Windows.
#   01  eduke32   ItsDanik/eduke32 PR 1    base = merge-base with origin/mister   (git format, -p1)
#   03  jfbuild   ItsDanik/jfbuild PR 1    base = origin/mister                   (paths jfbuild/..., patch -p0 next to the clone)
#   04  jfwhaven  jonof/jfwhaven PR 2      base = origin/master                   (paths jfwhaven/...)
#   05  jftekwar  jonof/jftekwar PR 7      base = origin/master                   (paths jftekwar/...)
#   08  EC7Wolf   jeddhor/EC7Wolf PR 36    base = merge-base with origin/main     (git format, -p1)
# Each patch is checked by applying it in reverse to the clone's tree (git apply --check -R).
# usage: bash regen_patches_from_prs.sh [pr clones dir]
set -e
P="$(cd "$(dirname "$0")" && pwd)"
W=${1:-$SCRATCH/pr}
gen() { # clone upstream-branch out prefix
  local d=$1 b=$2 out=$3 pre=$4
  cd "$W/$d"
  git fetch -q origin
  local base; base=$(git merge-base HEAD origin/$b)
  if [ -n "$pre" ]; then git diff --src-prefix=$pre/ --dst-prefix=$pre/ $base HEAD > "$P/$out"
  else git diff $base HEAD > "$P/$out"; fi
  local ok=ok; git apply --check -R -p1 "$P/$out" 2>/dev/null || ok=FAILED
  echo "$out: $(wc -l < "$P/$out") lines, $(git diff --stat $base HEAD | tail -1 | sed 's/^ //'), from $(git rev-parse --short $base) to $(git rev-parse --short HEAD), reverse check $ok"
}
gen eduke32  mister 01-eduke32-submodule.patch ""
gen jfbuild  mister 03-jfSW_MiSTer-jfbuild.patch jfbuild
gen jfwhaven master 04-jfwhaven.patch jfwhaven
gen jftekwar master 05-jftekwar.patch jftekwar
gen EC7Wolf  main   08-ec7wolf-mister.patch ""
