#!/bin/bash
# package.sh OUTDIR - makes the release's package for Pinedra Collection, blood-pinedra-collection-VERSION.tar.gz:
# the program (nblood, built by games/Blood/pinedra/build.sh in ~/nblood-pinedra), NBlood's nblood.pk3, the
# licences and THIRD-PARTY.txt, the files at the archive's top, no game data. Beside it the source the program was
# built from, blood-pinedra-source-VERSION.tar.gz (the NBlood tree as built, without what the build made).
# Prints the package's SHA-256 and size, which ports/blood/build.sh pins. Not part of the title's folder upstream.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
V=$(tr -d '\r\n' < "$HERE/VERSION")
W=${NBLOOD_TREE:-$HOME/nblood-pinedra}
mkdir -p "$1"
OUT=$(cd "$1" && pwd)
S=$(mktemp -d)
trap 'rm -rf "$S"' EXIT
install -m 755 "$W/out/arm-blood/nblood" "$S/nblood"
install -m 644 "$W/nblood/nblood.pk3" "$S/nblood.pk3"
install -m 644 "$W/nblood/package/common/gpl-2.0.txt" "$S/gpl-2.0.txt"
install -m 644 "$W/nblood/package/common/buildlic.txt" "$S/buildlic.txt"
cat > "$S/THIRD-PARTY.txt" << EOF
Blood for Pinedra Collection, version $V (WindyCityJess's port of NBlood for the Pinedra GPU)
https://github.com/WindyCityJess/MiSTer-Boomer-Shooter-Collection

nblood        NBlood, nukeykt's port of Blood (https://github.com/nukeykt/NBlood), on EDuke32
              (https://voidpoint.io/terminx/eduke32) and Ken Silverman's Build engine, in ItsDanik's MiSTer port
              (https://github.com/ItsDanik/NBlood, branch mister), changed for the Pinedra GPU by WindyCityJess.
              The game code: GNU General Public License 2 (gpl-2.0.txt). The engine: the BUILD licence
              (buildlic.txt). The source as built: blood-pinedra-source-$V.tar.gz beside this package in its
              release; the changes alone: games/Blood/pinedra and games/Blood/build-tools in the repository above.
              Linked in: the repository's MiSTer library (shared/Hybrid_MiSTer), libstdc++ (GPL 3 with the GCC
              Runtime Library Exception), and what NBlood's tree carries (libxmp-lite, MIT; and the others its
              source names).
nblood.pk3    NBlood's own file of menu and font definitions, from its tree.

No file of the game is in this package: it plays the player's own One Unit Whole Blood.
This port was developed with the assistance of AI.
EOF
PKG=$OUT/blood-pinedra-collection-$V.tar.gz
tar -C "$S" --owner=0 --group=0 --numeric-owner --sort=name --mtime='2026-12-29 00:00Z' -cf - nblood nblood.pk3 gpl-2.0.txt buildlic.txt THIRD-PARTY.txt | gzip -n -9 > "$PKG"
SRC=$OUT/blood-pinedra-source-$V.tar.gz
(cd "$W/nblood" && git ls-files -co --exclude-standard -z | grep -zv -e '^obj/' -e '\.o$' -e '\.debug$' |
    tar --null -T - --owner=0 --group=0 --numeric-owner --transform "s,^,nblood-pinedra-$V/," -cf - | gzip -n -9 > "$SRC")
tar -tzf "$PKG"
echo "$(sha256sum < "$PKG" | cut -d' ' -f1) $(wc -c < "$PKG") $(basename "$PKG")"
echo "$(wc -c < "$SRC") $(basename "$SRC")"
