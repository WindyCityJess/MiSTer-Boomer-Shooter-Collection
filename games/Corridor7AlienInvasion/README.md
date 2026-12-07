# Corridor 7: Alien Invasion

Corridor 7 on the MiSTer through **EC7Wolf** (a Corridor 7 port of ECWolf), running on the **ECWolf hybrid core** as set `ECWolf_CORR7`.

## Layout

| Path | What |
|---|---|
| `_Other/dnk-Corridor 7.mgl` | the menu entry |
| `games/dnk/ECWolf_CORR7/` | the set folder: launcher, README |
| `ec7wolf/` | the EC7Wolf source with the MiSTer changes |
| `build-tools/build_ec7.sh` | cross-builds EC7Wolf |
| `build-tools/patch_ec7*.py` | aim curve, cheats, MiSTer port, module and text patches |
| `build-tools/ECWolf.sv.cheats` | the core's OSD cheats source |
| `build-tools/*.original` | Danik's ECWolf launcher and menu entry, kept for comparison |
| `NOTES.md` | the port's change notes (cheats, aiming) |
| `data/` | the game's files (not in the repository) |

## State

Playing. Rumble, OSD cheats, OSD stick and mouse sensitivity, and a squared response curve on the turn axis (aiming had been "impossible"); the aiming change is unverified. Upstream PR jeddhor/EC7Wolf#36.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.
