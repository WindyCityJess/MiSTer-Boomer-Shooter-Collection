#!/bin/bash
# rebase_launcher.sh RELEASE [WORKDIR]: the forked Pinedra Collection launcher for a new Pinedra release. Puts
# patches/*.patch on Pinedra Collection's tag vRELEASE (RELEASE = the SS1's /media/fat/pinedra/VERSION, e.g. 20261218),
# builds it (the release's own build.sh: its runtime, in the pinedra-arm docker image), and writes
#   bin/RELEASE/pinedra-config   the program, for install_on_ss1.sh
#   patches/                     the patches again, now on vRELEASE (patches/BASE says which tag)
# Run it where the launcher is built (the WSL distro pinedra-build: git, curl, docker). The upstream checkout is
# PND_UPSTREAM (default ~/pinedra-upstream, cloned when missing); WORKDIR defaults to ~/w-launcher-RELEASE.
# A patch that no longer applies stops it: the checkout is left in `git am` with the conflict to resolve by hand
# (edit, `git add`, `git am --continue`), then run this again with REUSE=1 to build what is there.
# WindyCityJess, 2026-12-18.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
REL=${1:?usage: rebase_launcher.sh RELEASE [WORKDIR]   (RELEASE: /media/fat/pinedra/VERSION on the SS1, e.g. 20261218)}
REL=${REL#v}
SRC=${PND_UPSTREAM:-$HOME/pinedra-upstream}
W=${2:-$HOME/w-launcher-$REL}
ME=(-c user.name=WindyCityJess -c user.email=4925666+WindyCityJess@users.noreply.github.com)

[ -d "$SRC/.git" ] || git clone -q https://github.com/pinedra-collection/collection.git "$SRC"
git -C "$SRC" fetch -q --tags origin
git -C "$SRC" rev-parse -q --verify "v$REL^{commit}" > /dev/null || { echo "no tag v$REL in Pinedra Collection"; exit 1; }

if [ "${REUSE:-0}" != 1 ]; then
    git -C "$SRC" am --abort 2> /dev/null || true
    git -C "$SRC" checkout -q -f -B "windycityjess/launcher-$REL" "v$REL"
    if ! git -C "$SRC" "${ME[@]}" am -q --3way "$HERE"/patches/*.patch; then
        echo
        echo "A patch does not apply to v$REL. In $SRC: resolve the files git names, 'git add' them,"
        echo "'git am --continue' (until all are in), then: REUSE=1 $0 $REL"
        exit 1
    fi
fi
[ -z "$(git -C "$SRC" status --porcelain --untracked-files=no)" ] || { echo "$SRC has changes not committed"; exit 1; }
git -C "$SRC" merge-base --is-ancestor "v$REL" HEAD || { echo "$SRC is not on v$REL"; exit 1; }

(cd "$SRC" && ./build.sh "$W")      # no title: Pinedra Collection alone

mkdir -p "$HERE/bin/$REL"
cp "$W/config-mister/pinedra-config" "$HERE/bin/$REL/pinedra-config"
chmod +x "$HERE/bin/$REL/pinedra-config"
rm -f "$HERE"/patches/*.patch
git -C "$SRC" format-patch -q --no-signature -o "$HERE/patches" "v$REL..HEAD"
echo "v$REL" > "$HERE/patches/BASE"
echo "bin/$REL/pinedra-config $(md5sum < "$HERE/bin/$REL/pinedra-config" | cut -c1-8), $(ls "$HERE"/patches/*.patch | wc -l) patches on v$REL"
