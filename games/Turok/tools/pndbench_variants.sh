#!/bin/sh
# The renderer's variants timed on captured frames, on the MiSTer itself (PINEDRA.md "Speed", round 3): copy it and
# pndbench_arm (tools/pndbench.sh) to the MiSTer, capture frames with TUROK_PND_DUMP, stop the game, then
#   sh pndbench_variants.sh /media/fat/Turok_PND/pndbench_arm /tmp/pnd_600.bin /tmp/pnd_900.bin ...
# Each capture with TUROK_PND_DEDUP 0 (every vertex computed), 1 (distinct vertices, memcmp), 2 (distinct, word
# compare), 50 frames each, and the fingerprint of each (they must all agree). Pinedra port, 2026-12-08.
B=${1:?usage: pndbench_variants.sh <pndbench_arm> <capture>...}
shift
for f in "$@"; do
    for d in 0 1 2; do
        printf '%s dedup %s: ' "$f" "$d"
        TUROK_PND_DEDUP=$d "$B" time 50 "$f" 2>/dev/null | grep 'pndbench time'
    done
    for d in 0 2; do
        printf '%s dedup %s: ' "$f" "$d"
        TUROK_PND_DEDUP=$d "$B" hash "$f" 2>/dev/null | grep 'pndbench hash'
    done
done
