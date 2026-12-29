# The collection's Pinedra ports as Pinedra Collection titles

[Pinedra Collection](https://github.com/pinedra-collection/collection) keeps each of its games in a folder
`ports/<id>/` with a start script, a pin or build recipe, a `port.toml` and an install test, and has rules for where
a game's files go and how it behaves (its `CONTRIBUTING.md`). This folder holds this collection's Pinedra ports
converted to those rules, one folder a title, ready to be offered there as pull requests.

What changes against the collection's own entries (`pinedra/cores.d/boomer_shooter_collection.txt`):

| | The collection's entry | The converted title |
|---|---|---|
| Core | the collection's copy with the Cheats page (`pinedra/config/bsc`) | Pinedra's own, loaded as `p_<Title>` |
| Program | `games/dnk/<set>/` | `pinedra/<id>/`, from a pinned release of this repository |
| Game data, saves | the hybrid set's folder (`games/dnk/<set>`) | `games/pinedra/<id>/` (`settings.sh`'s `pnd_data`), so Move works |
| Settings | the entry's page in the forked launcher | Pinedra Collection's own page for the game |
| Clock, priority | 1000 MHz, `nice`, `taskset` in the script | left to Pinedra Collection |

| Title | State |
|---|---|
| `blood/` | Blood and Cryptic Passage (NBlood). Checked with the parent's tests; both seen in a level on the SS1 on the stock core (Pinedra Collection 20261228c), 2026-12-29 |

In each folder, `package.sh` makes the release's package (the program and licences, no game data) and is not part of
what is offered upstream; the rest is the title's folder as it goes into `ports/<id>/`.

Never offered: Smash T.V. (Xbox 360) and Alien Resurrection, whose programs are made from the games' own code.

This project was developed with the assistance of AI.
