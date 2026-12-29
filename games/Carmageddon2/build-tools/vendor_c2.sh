#!/bin/bash
# vendor_c2.sh [DEST]: copies the parts of Carpocalypse2 that a Linux build needs from the pinned upstream clone
# ($W/Carpocalypse2, made by build_c2.sh src) into the repository (games/Carmageddon2/carpocalypse2), as Dethrace is
# kept in games/Carmageddon/dethrace. Left out: the Microsoft DirectX SDK (external/dxsdk), the MSVC 5 headers
# (src/msvc500), every import library (.lib), the Windows packaging, the comparison reports and the CI files. The
# libtiff and zlib submodules come along as plain files (no .git). Writes UPSTREAM.txt with the commit.
# No game data is in upstream's tree, and none is copied. WindyCityJess, 2026-12-29.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
W=${W:-$HOME/carma2-work}
U=$W/Carpocalypse2
D=${1:-$HERE/../carpocalypse2}
[ -d "$U/.git" ] || { echo "no upstream clone at $U (build_c2.sh src)"; exit 1; }
mkdir -p "$D"
D=$(cd "$D" && pwd)
rsync -a --delete --delete-excluded \
    --exclude='*.lib' --exclude='.git' --exclude='.github' --exclude='.gitignore' --exclude='.gitattributes'--exclude='/UPSTREAM.txt' --exclude='/external/libtiff/libtiff-3.4' \
    --include='/CMakeLists.txt' --include='/LICENSE' --include='/README.md' --include='/.editorconfig' \
    --include='/cmake/***' --include='/docs/***' \
    --include='/src/' --include='/src/brender/***' --include='/src/carma2/***' \
    --include='/external/' --include='/external/dummyqt/***' --include='/external/iforce2/***' \
    --include='/external/smackw32/***' --include='/external/libsmacker/***' \
    --include='/external/libtiff/***' --include='/external/zlib/***' \
    --exclude='/*' --exclude='/src/*' --exclude='/external/*' \
    "$U/" "$D/"
{
    echo "Carpocalypse2, https://github.com/Link4Electronics/Carpocalypse2 (GPL-3.0, LICENSE)"
    echo "commit $(git -C "$U" rev-parse HEAD) ($(git -C "$U" log -1 --format=%ad --date=short))"
    echo "with its submodules as plain files: libtiff $(cat "$U/external/libtiff/libtiff/VERSION" 2> /dev/null), zlib $(sed -n 's/^#define ZLIB_VERSION "\(.*\)"/\1/p' "$U/external/zlib/zlib/zlib.h")"
    echo "Copied by games/Carmageddon2/build-tools/vendor_c2.sh. Left out: external/dxsdk, src/msvc500, external/libtiff/libtiff-3.4"
    echo "(the Windows matching build's), *.lib, packaging, reccmp, reccmp-report, scripts, .github."
} > "$D/UPSTREAM.txt"
cat "$D/UPSTREAM.txt"
du -sh "$D"; find "$D" -type f | wc -l
find "$D" -type f -size +2M
