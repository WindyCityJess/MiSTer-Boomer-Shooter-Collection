#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# Regenerate 03/04/05 against fresh upstream clones (WSL): the ported trees in
# ~/ionfury/tier2 are LF copies, upstream jfwhaven keeps CRLF, so each changed
# file is re-encoded to the upstream file's line ending before diffing, and
# every patch is dry-run against the clone it was made from.
# usage: bash regen_jf_patches.sh   (clones into ~/ionfury/chk if not there)
set -e
C=~/ionfury/chk; P=$EDUKE32/tools/PullRequests; T=~/ionfury/tier2
mkdir -p $C; cd $C
[ -d jfwhaven ] || git clone -q --depth 1 https://github.com/jonof/jfwhaven
[ -d jftekwar ] || git clone -q --depth 1 https://github.com/jonof/jftekwar
[ -d jfSW_MiSTer ] || git clone -q --depth 1 --recurse-submodules --shallow-submodules https://github.com/ItsDanik/jfSW_MiSTer
rm -rf jfbuild jfbuild.ours jfwhaven.ours jftekwar.ours
cp -r jfSW_MiSTer/jfsw/jfbuild jfbuild; rm -rf jfbuild/.git

# copy_match <upstream tree> <ours tree> <ported tree> <relative file>
copy_match() {
    local up="$1/$4" ours="$2/$4" src="$3/$4"
    mkdir -p "$(dirname "$ours")"
    if [ -f "$up" ] && grep -q $'\r' "$up"; then sed 's/\r$//; s/$/\r/' "$src" > "$ours"; else sed 's/\r$//' "$src" > "$ours"; fi
}
changed() {   # files that differ ignoring CR, or exist only in the ported tree (sources only)
    diff -rq --strip-trailing-cr -x .git -x build -x jfbuild -x jfaudiolib -x '*.log' -x 'Makefile*' -x '*.o' -x '*.a' -x '*.cmake' "$1" "$2" \
      | sed -n "s#^Files $1/\(.*\) and .* differ#\1#p; s#^Only in $2/\?\(.*\): \(.*\)#\1/\2#p" | sed 's#^/##' | grep -E '\.(c|h|txt)$'
}
for t in jfwhaven jftekwar; do
    cp -r $t $t.ours; rm -rf $t.ours/.git
    for f in $(changed $t $T/$t); do copy_match $t $t.ours $T/$t "$f"; echo "$t: $f"; done
done
cp -r jfbuild jfbuild.ours
for f in include/baselayer.h src/sdlayer2.c src/engine.c; do copy_match jfbuild jfbuild.ours $T/jfwhaven/jfbuild $f; done

X='-x .git -x build -x jfbuild -x jfaudiolib -x *.log -x Makefile* -x *.o -x *.a'
diff -ruN $X jfbuild jfbuild.ours > $P/03-jfSW_MiSTer-jfbuild.patch || true
diff -ruN $X jfwhaven jfwhaven.ours > $P/04-jfwhaven.patch || true
diff -ruN $X jftekwar jftekwar.ours > $P/05-jftekwar.patch || true
for n in 03-jfSW_MiSTer-jfbuild 04-jfwhaven 05-jftekwar; do
    echo "== $n: $(wc -l < $P/$n.patch) lines; dry run: $(patch -p0 --dry-run -N < $P/$n.patch 2>&1 | grep -c '^checking file') files, $(patch -p0 --dry-run -N < $P/$n.patch 2>&1 | grep -c FAILED) failed hunks"
done
