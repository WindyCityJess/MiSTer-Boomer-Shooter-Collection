# Pinedra Collection launcher: the collection's entries, with pictures

Pinedra Collection's launcher (`pinedra-config`, the Games page) lists only Pinedra Collection's own games. This
folder holds a fork of it that also lists the programs of other projects, the entries in
`/media/fat/pinedra/cores.d/*.txt` (this collection's 69 Pinedra entries), each with a small settings page and a
picture on the Games page. Pinedra Collection is its author's work, under the Mozilla Public License 2.0; the changes
are in `patches/`, on top of the release tag of
[pinedra-collection/collection](https://github.com/pinedra-collection/collection) that `patches/BASE` names.

| What | Where |
|---|---|
| `bin/<release>/pinedra-config` | the forked launcher for one Pinedra release (`/media/fat/pinedra/VERSION`): `20261213e` (Pinedra Collection 0.39.3) and `20261218`; goes to `/media/fat/pinedra/config/` |
| `patches/` | the five changes, `git am` onto the tag in `patches/BASE` |
| `rebase_launcher.sh` | puts the patches on a new release's tag and builds the launcher for it (`bin/<release>/`) |
| `pictures/<slug>.png` | one 640 x 480 picture per entry; go to `/media/fat/pinedra/cores.d/pictures/` |
| `capture/` | the scripts that took the pictures on the SS1 |
| `install_on_ss1.sh` | puts it all back on the card after a Pinedra update, and checks the rest (run it on the MiSTer, at the menu) |

**The picture of an entry** is `cores.d/pictures/<slug>.png`, where the slug is the entry's name without
" (Pinedra)", in lower case, with every run of other characters than letters and digits made one `_`
(`DN3D Duke in D.C. (Pinedra)` is `dn3d_duke_in_d_c.png`). The launcher makes and keeps its own copies of it the way
it does its games' pictures (`pinedra/settings/art/<slug>@x.art` and the grid's size), and makes them again when the
PNG changes. An entry without a picture shows its name, as before.

**How the pictures were taken.** Each is the title screen or main menu, captured with MiSTer's screenshot command
(Pinedra's `pinedra_shot.py` turns it into the GPU's picture):
`capture/pnd_titles.sh WAIT` loads every entry, waits WAIT seconds and takes one shot;
`capture/pnd_multi.sh LIST "8 14 20 30 45 60 90"` takes several, for the games whose intro or demo was on screen at
30 s. Both stop when the SS1 is in use (`games/dnk/ss1_busy.sh`) and when the menu stops taking commands. Turok's is
its title screen as it runs on the 20261218 release.

**Pictures made from the games' own art** (`capture/compose.py`), where the screen shows no title of its own:
TekWar's is its title tile (319 of its `TILES###.ART`), Fate's its logo (part of tile 2104), both pulled out with
`capture/artdump.py`; the five Duke Nukem 3D add-ons share Duke's menu, so each has its own logo
(`shared/EDuke32/package/logos`) over its menu (`capture/menus/`), darkened. Both Rise of the Triad entries keep the
same title: they are the same game on two engines.

**Pictures replaced on 2026-12-18.** 37 of the captures showed a menu over the title, a dialog, an engine screen or
the same picture as a sibling entry, and were replaced; `pictures/SOURCES.tsv` has the source of each (URL or the
file in this repository) and what was kept and why. What the comparison of sources showed:

- **Title screens from the internet** (the `Named_Titles` folders of github.com/libretro-thumbnails, 320x200 or
  320x240) are the best source for a DOS game with a static title: no menu and no engine text, and they scale
  cleanly to 640x480. Many of them have a menu or a copyright line of their own, and add-ons are mostly missing.
- **A store logo over store art** (Steam's `logo.png` over `library_hero.jpg`) is the sharpest, and suits a game
  whose port opens on a menu (the Half-Life three, SiN, Screamer, Shadow Warrior). It is not what the game shows,
  and the edition's name on it (Gold, Redux) needs a look.
- **The game's own files** win where no site has the title: a logo tile over a backdrop tile (Skilander, Extreme
  Paintbrawl, the Duke Nukem 3D conversions), 320x200 but exact.
- **The repository's cover and logo pictures** tell siblings apart (Splat Pack, Twin Dragon, Wanton Destruction,
  No Rest for the Living, and a caption over the title for Spear of Destiny's missions 2 and 3).
- **A capture on the MiSTer** is what remains for a game with no static title anywhere (Borg Nukem, Plunder &
  Pillage, AWOL), and is the weakest source otherwise: these ports open on a menu.

Two more on 2026-12-19: SIGIL II's is the `TITLEPIC` of its own WAD (`capture/wadtitle.py` pulls a WAD's title
picture out), and Electric Highways, which has no title picture anywhere, has a typeset one: its menu's frame with
the name in a pixel face (`capture/titles3.py`).

## After a Pinedra update

A Pinedra update (Update All, or Pinedra's own `pinedra_setup.sh`) replaces everything under `/media/fat/pinedra`
that Pinedra publishes, so the forked launcher goes and the entries lose their pictures. What the collection keeps
there of its own is not replaced: the pictures (`cores.d/pictures`), the entries' list (`cores.d/*.txt`), the
collection's core copies with the Cheats, Rumble and stick lines (`config/bsc/`), and the shortcuts in `_Other`.

1. **On the PC**, done every day by the scheduled task "Pinedra Launcher Auto Build" (`auto_build.ps1`, 9:15 AM, or
   when the PC wakes after it): when Pinedra Collection has a newer release tag than `bin/` holds, it builds the
   launcher for it, commits `bin/<release>/` and `patches/` (and their `BINARIES.md` row, `binaries_line.py`), pushes
   when `main` is not behind, and copies the build to the SS1's kit. Its log:
   `%LOCALAPPDATA%\PinedraLauncherBuild\build.log`; a release whose patches no longer apply leaves
   `FAILED-<release>.txt` there and is not tried again until that file is deleted. By hand (WSL `pinedra-build`,
   which has git, curl and docker), for the release the SS1 now has (its `/media/fat/pinedra/VERSION`, e.g.
   `20261218`):

       bash rebase_launcher.sh 20261218

   It clones Pinedra Collection (`~/pinedra-upstream`), puts the patches on tag `v20261218`, builds with that
   release's runtime, and writes `bin/20261218/pinedra-config` and the rebased `patches/`. Commit both. If a patch no
   longer applies it stops in `git am`: fix the files it names, `git add` them, `git am --continue`, then
   `REUSE=1 bash rebase_launcher.sh 20261218`.
2. **On the MiSTer**: Update All Check First does this step by itself at the end of every run, from the copy of
   this folder kept in `/media/fat/pinedra/cores.d/collection_launcher` (refresh that copy when `bin/` gets a new
   release; its output is in `/tmp/ucf_pinedra_kit.log`). By hand, at the menu: run `sh install_on_ss1.sh`. It copies the pictures,
   installs `bin/<release>/pinedra-config` (the update's own is kept as `pinedra-config.<release>.stock`), and
   checks that the released cores are still the ones the `config/bsc/` copies were made from, that the entries'
   shortcuts still load those copies, and that every entry is listed. Lines starting `!!` need a hand.
   `CHECK=1 sh install_on_ss1.sh` only reports, and runs anywhere.
3. **A new core** (the `!! core` line: the release's `.rbf` files changed). The `config/bsc/` copies are the
   released core 1.6.3 with its OSD text rewritten; the update leaves them alone, but they stay core 1.6.3 next to
   the new driver. Make them again from the new release's cores with
   [corepatch](../corepatch/README.md) (Mistral and `rampatch` are built in the Ubuntu WSL, `~/mistral-work`), then
   put the new core's checksums in `install_on_ss1.sh` (`BASE_125`, `BASE_100`).

Pinedra's 20261218 release (the newest when this was written) kept core 1.6.3, so only steps 1 and 2 apply to it;
its launcher is in `bin/20261218/`.

---

Part of the [MiSTer Boomer Shooter Collection](../../../../README.md). This project was developed with the assistance of AI.
