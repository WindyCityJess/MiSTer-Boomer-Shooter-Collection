#!/bin/sh
# apply_patches.sh: data/khg (1.0 from the install disc, unpack_cab.sh) brought up to date, in this order:
#   1. the 1.1 patch's files (unpack_patch11.sh) into System/
#   2. the Life Support patches into System/
#   3. the UMX Project: its maps over Maps/, its music into Music/
# A file that is already there under another spelling (WinDrv.int / windrv.int) is replaced under the name it
# has. Prints what each step replaced and added. Run in WSL after the two unpack scripts.
set -e
cd "$(dirname "$0")/../data"

put() {                                              # put SRCFILE DESTDIR
    b=$(basename "$1")
    old=$(ls "$2" | grep -ixF "$b" | head -1)
    if [ -n "$old" ]; then
        if cmp -s "$1" "$2/$old"; then same=$((same + 1)); else cp -f "$1" "$2/$old"; repl=$((repl + 1)); fi
    else
        cp "$1" "$2/$b"; new=$((new + 1)); added="$added $b"
    fi
}

step() {                                             # step LABEL DESTDIR FILES...
    label=$1; dest=$2; shift 2
    same=0; repl=0; new=0; added=
    mkdir -p "$dest"
    for f in "$@"; do put "$f" "$dest"; done
    echo "$label -> $dest: replaced $repl, added $new, already the same $same"
    [ -z "$added" ] || echo "   added:$added"
}

step "1.1 patch" khg/System patches/v1.1/files/*/*
step "Life Support" khg/System patches/life-support/*
step "UMX maps" khg/Maps music/Maps/*
step "UMX music" khg/Music music/Music/*
