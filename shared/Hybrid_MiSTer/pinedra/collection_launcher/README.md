# Pinedra Collection launcher: the collection's entries, with pictures

Pinedra Collection's launcher (`pinedra-config`, the Games page) lists only Pinedra Collection's own games. This
folder holds a fork of it that also lists the programs of other projects, the entries in
`/media/fat/pinedra/cores.d/*.txt` (this collection's 68 Pinedra entries), each with a small settings page and a
picture on the Games page. Pinedra Collection is its author's work, under the Mozilla Public License 2.0; the changes
are in `patches/`, on top of Pinedra Collection 0.39.3 (commit `1cec419` of
[pinedra-collection/collection](https://github.com/pinedra-collection/collection)).

| What | Where |
|---|---|
| `bin/pinedra-config` | the forked launcher, built from 0.39.3 with the patches (`ports/config/build.sh`); goes to `/media/fat/pinedra/config/` |
| `patches/` | the five changes, `git am` onto 0.39.3 |
| `pictures/<slug>.png` | one 640 x 480 picture per entry; go to `/media/fat/pinedra/cores.d/pictures/` |
| `capture/` | the scripts that took the pictures on the SS1 |
| `install_on_ss1.sh` | copies both onto the card (run it on the MiSTer, at the menu) |

**The picture of an entry** is `cores.d/pictures/<slug>.png`, where the slug is the entry's name without
" (Pinedra)", in lower case, with every run of other characters than letters and digits made one `_`
(`DN3D Duke in D.C. (Pinedra)` is `dn3d_duke_in_d_c.png`). The launcher makes and keeps its own copies of it the way
it does its games' pictures (`pinedra/settings/art/<slug>@x.art` and the grid's size), and makes them again when the
PNG changes. An entry without a picture shows its name, as before.

**How the pictures were taken.** Each is the title screen or main menu, captured with MiSTer's screenshot command
(Pinedra's `pinedra_shot.py` turns it into the GPU's picture):
`capture/pnd_titles.sh WAIT` loads every entry, waits WAIT seconds and takes one shot;
`capture/pnd_multi.sh LIST "8 14 20 30 45 60 90"` takes several, for the games whose intro or demo was on screen at
30 s. Both stop when the SS1 is in use (`games/dnk/ss1_busy.sh`) and when the menu stops taking commands. Where a game
shows no title screen of its own the picture is the nearest thing to one: Fate loops its story intro (a frame of it),
TekWar's title is the end of its intro video, the five Duke Nukem 3D add-ons share Duke's menu, and both Rise of the
Triad entries have the same title.

Install: copy this folder to the MiSTer and run `sh install_on_ss1.sh` there, then start Pinedra Collection. The
launcher it replaces is kept as `pinedra-config.before-pictures`. A Pinedra Collection update puts its own launcher
back; run the script again after one.

---

Part of the [MiSTer Boomer Shooter Collection](../../../../README.md). This project was developed with the assistance of AI.
