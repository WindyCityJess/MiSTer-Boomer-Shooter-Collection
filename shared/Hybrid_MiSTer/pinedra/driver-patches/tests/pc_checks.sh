#!/bin/bash
# pc_checks.sh TREE: on a Linux gcc (no docker), for TREE (a driver tree, LF line ends, with tools/ holding
# texseq.c, subcheck.c, subcheck_v.c, lumrepro.c): texseq's sha1, subcheck both ways at -O2 and under ASan/UBSan,
# lumrepro (the restore overread) under ASan for GL_LUMINANCE, GL_ALPHA, GL_LUMINANCE_ALPHA and GL_RGBA
cd "$1/driver" || exit 1
SRC="src/dev.c src/gl_state.c src/gl_draw.c src/gl_order.c src/gl_tex.c src/gl_fast.c src/gl_query.c src/gl_list.c src/thread.c src/entry.c src/gl_entry.c src/procs.c src/shadow.c src/buffer.c src/front.c src/hud.c src/prof.c src/gl_pixel.c"
CF="-std=gnu11 -O2 -Wall -Wextra -Wno-unused-parameter -ffp-contract=off -fno-fast-math -DPND_VERSION=\"0.5.82\""
AF="-g -O1 -std=gnu11 -fsanitize=address,undefined -DPND_VERSION=\"x\""
O=/tmp/pgc_out; mkdir -p $O
HAVE_SC=0; grep -q tex_heap_line src/gl_int.h && HAVE_SC=1
gcc $CF -pthread -o $O/texseq tools/texseq.c $SRC -lm -ldl 2> /dev/null && echo "texseq sha1 $($O/texseq | sha1sum)"
gcc $AF -pthread -o $O/lr tools/lumrepro.c $SRC -lm -ldl 2> /dev/null
for f in 0x1909 0x1906 0x190A 0x1908; do
    $O/lr 512 $f > $O/lr.txt 2>&1
    echo "lumrepro 512 $f: $(grep -c 'heap-buffer-overflow' $O/lr.txt) overreads, $(grep -o 'done.*' $O/lr.txt)"
    grep -m2 "#[01] " $O/lr.txt
done
if [ $HAVE_SC = 1 ]; then
    gcc $CF -pthread -o $O/sc tools/subcheck.c tools/subcheck_v.c $SRC -lm -ldl 2> /dev/null
    gcc $AF -pthread -o $O/sca tools/subcheck.c tools/subcheck_v.c $SRC -lm -ldl 2> /dev/null
    for v in 1 0; do
        PND_TEX_CHECK=1 PND_SUB_INPLACE=$v $O/sc 20000 > $O/o 2>&1; rc=$?
        echo "subcheck -O2 inplace=$v exit $rc, changed while bound $(grep -c 'changed after' $O/o): $(tail -1 $O/o | cut -c1-40)"
        PND_TEX_CHECK=1 PND_SUB_INPLACE=$v $O/sca 4000 > $O/oa 2>&1; rc=$?
        echo "subcheck ASan inplace=$v exit $rc, sanitizer errors $(grep -c 'ERROR: AddressSanitizer\|runtime error' $O/oa): $(tail -1 $O/oa | cut -c1-40)"
        grep -m2 "#[01] " $O/oa
    done
fi
rm -rf $O
# Test tool of the collection, WindyCityJess. TREE: copy driver/src, include, VERSION and tools/texseq.c, add
# this folder's .c files to its driver/tools, CR line ends taken out, the patch applied (patch -p1) or not.
