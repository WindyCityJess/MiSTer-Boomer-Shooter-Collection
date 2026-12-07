# Rock'n Shaolin: Legend of the Seven Paladins 3D

The first Build game (Accend, 1994), ported here from BuildGDX's Java reimplementation to C on [`../jfbuild`](../../shared/jfbuild) and run on the **jfSW core** as set `jfSW_SHAOLIN`.

## Layout

| Path | What |
|---|---|
| `_Other/dnk-Rock'n Shaolin.mgl` | the menu entry |
| `games/dnk/jfSW_SHAOLIN/` | the set folder: launcher, switches |
| `build-tools/` | the port: `src/` (the game in C), `CMakeLists.txt`, `q_shaolin.sh`, the art and host patches, the logo |
| `PORT_PLAN.md` | the port plan |
| `data/` | the game's files (not in the repository) |

## State

Ported 2026-12-02: the intro, the hub map and the levels draw on the SS1, and sound effects and FM music play. Not yet played with a pad.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.
