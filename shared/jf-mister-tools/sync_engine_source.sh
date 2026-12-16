#!/bin/bash
# sync_engine_source.sh: copy an engine's sources from its WSL build tree into its folder in this repository,
# so the repository holds what was built (WindyCityJess, 2026-12-16: the forks are gone, the repository is the
# only copy on GitHub). Called at the end of a build script; safe to run by hand. Developed with the assistance of AI.
#
# usage: sync_engine_source.sh <build tree> <folder under the repository root> [path ...]
#   no paths: the build tree is a git clone, every file it tracks is copied (submodule folders are left out)
#   paths:    only these files and folders of the build tree are copied; a folder is mirrored (files that are
#             gone from the build tree are removed from the repository folder too)
# Nothing is committed: the files show up in `git status`, to be committed with the binary the build made.
set -e
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh"
T=${1:?build tree}; F=${2:?folder under the repository root}; shift 2
D="$EDUKE32/$F"
[ -d "$T" ] || { echo "sync_engine_source: no build tree $T"; exit 1; }
[ -d "$D" ] || { echo "sync_engine_source: no folder $D"; exit 1; }
if [ $# = 0 ]; then
  git -C "$T" rev-parse --git-dir >/dev/null 2>&1 || { echo "sync_engine_source: $T is not a git clone, name the paths to copy"; exit 1; }
  # tracked files only; 160000 entries are submodules
  git -C "$T" ls-files -s | awk '$1 != "160000"' | cut -f2- > /tmp/sync_engine_source.$$
  rsync -rlt --checksum --files-from=/tmp/sync_engine_source.$$ "$T/" "$D/"
  rm -f /tmp/sync_engine_source.$$
else
  for p in "$@"; do
    if [ -d "$T/$p" ]; then rsync -rlt --checksum --delete "$T/$p/" "$D/$p/"; else rsync -lt --checksum "$T/$p" "$D/$p"; fi
  done
fi
n=$(git -C "$EDUKE32" status --porcelain -- "$F" | wc -l)
if [ "$n" = 0 ]; then echo "sync_engine_source: $F already matches the build tree"
else echo "sync_engine_source: $n file(s) of $F now differ from the last commit; commit them with the build's binary"; fi
