#!/bin/bash
# package.sh OUTDIR - makes the release's package for Pinedra Collection,
# carmageddon-pinedra-collection-VERSION.tar.gz: the program (dethrace, built by
# games/Carmageddon/build-tools/build_pinedra.sh arm in ~/dethrace-pinedra), the licences and THIRD-PARTY.txt, the
# files at the archive's top, no game data. The program's source is this repository's (games/Carmageddon/dethrace,
# shared/Hybrid_MiSTer) at the release's tag. Prints the package's SHA-256 and size, which ports/carmageddon/build.sh
# pins. Not part of the title's folder upstream.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../../../../.." && pwd)
V=$(tr -d '\r\n' < "$HERE/VERSION")
B=${DETHRACE_BUILD:-$HOME/dethrace-pinedra/arm}
SRC=$REPO/games/Carmageddon/dethrace/dethrace
mkdir -p "$1"
OUT=$(cd "$1" && pwd)
S=$(mktemp -d)
trap 'rm -rf "$S"' EXIT
install -m 755 "$B/Dethrace" "$S/dethrace"
tr -d '\r' < "$SRC/LICENSE" > "$S/LICENSE-dethrace.txt"
tr -d '\r' < "$SRC/lib/BRender-v1.3.2/LICENSE" > "$S/LICENSE-brender.txt"
cat > "$S/THIRD-PARTY.txt" << EOF
Carmageddon for Pinedra Collection, version $V (WindyCityJess's port of Dethrace for the Pinedra GPU)
https://github.com/WindyCityJess/MiSTer-Boomer-Shooter-Collection

dethrace      Dethrace, the dethrace-labs reimplementation of Carmageddon (https://github.com/dethrace-labs/dethrace),
              GNU General Public License 3 (LICENSE-dethrace.txt), with Argonaut's BRender 1.3.2
              (https://github.com/foone/BRender-v1.3.2, MIT: LICENSE-brender.txt), in ItsDanik's MiSTer port
              (https://github.com/ItsDanik/Dethrace_MiSTer), changed for the Pinedra GPU by WindyCityJess: BRender's
              OpenGL driver on fixed-function OpenGL 1.x. The source: games/Carmageddon/dethrace and
              shared/Hybrid_MiSTer in the repository above, at the tag of this release
              (carmageddon-pinedra-$V); how it is built: games/Carmageddon/PINEDRA.md there. Linked in: that
              repository's MiSTer library, and what Dethrace's tree carries (miniaudio, stb, inih, libsmacker; their
              licences are in its lib/ folder).

No file of the game is in this package: it plays the player's own Carmageddon.
This port was developed with the assistance of AI.
EOF
PKG=$OUT/carmageddon-pinedra-collection-$V.tar.gz
tar -C "$S" --owner=0 --group=0 --numeric-owner --sort=name --mtime='2026-12-29 00:00Z' -cf - dethrace LICENSE-dethrace.txt LICENSE-brender.txt THIRD-PARTY.txt | gzip -n -9 > "$PKG"
tar -tzf "$PKG"
echo "$(sha256sum < "$PKG" | cut -d' ' -f1) $(wc -c < "$PKG") $(basename "$PKG")"
md5sum "$S/dethrace" | cut -c1-8
