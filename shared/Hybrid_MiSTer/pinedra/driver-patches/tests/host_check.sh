#!/bin/bash
# host_check.sh TREE: the driver's texture checks on the PC (emulated device) for TREE, a pinedra-gpu tree with the
# local patches applied (build_driver.sh's WORK/src-patched), in the pinedra-arm image:
#   - texseq's canonical packet log (sha1): the same as the release's (0e358afda47844485766e6a2a63510e2dd454ed4 for
#     driver 0.5.82): the canonical log turns in-place writes off, so the patch must not change a packet
#   - subcheck (this folder) with and without in-place sub-images, PND_TEX_CHECK=1: after every swap each kept image
#     compared with its block in the core's memory; 0 mismatches, and no "changed after it was bound"
# Test tool of the collection, WindyCityJess.
set -e
S="$(cd "$(dirname "$0")" && pwd)"
TREE=$(cd "$1" && pwd)
cp "$S/subcheck.c" "$S/subcheck_v.c" "$TREE/driver/tools/"
docker run --rm -v "$TREE:/t" -w /t/driver pinedra-arm bash -c '
SRC="src/dev.c src/gl_state.c src/gl_draw.c src/gl_order.c src/gl_tex.c src/gl_fast.c src/gl_query.c src/gl_list.c src/thread.c src/entry.c src/gl_entry.c src/procs.c src/shadow.c src/buffer.c src/front.c src/hud.c src/prof.c src/gl_pixel.c"
CF="-std=gnu11 -O2 -Wall -Wextra -Wno-unused-parameter -ffp-contract=off -fno-fast-math -DPND_VERSION=\"$(cat VERSION)\""
mkdir -p /tmp/hb
gcc $CF -pthread -o /tmp/hb/texseq tools/texseq.c $SRC -lm -ldl 2> /dev/null
echo "texseq sha1: $(/tmp/hb/texseq | sha1sum)"
gcc $CF -pthread -o /tmp/hb/subcheck tools/subcheck.c tools/subcheck_v.c $SRC -lm -ldl 2> /dev/null
for v in 1 0; do
    PND_TEX_CHECK=1 PND_SUB_INPLACE=$v /tmp/hb/subcheck 20000 > /tmp/hb/o 2>&1; rc=$?
    echo "--- PND_SUB_INPLACE=$v: exit $rc, $(grep -c "changed after" /tmp/hb/o) blocks changed while bound"
    tail -1 /tmp/hb/o
done
'
