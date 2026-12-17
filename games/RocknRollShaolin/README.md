# Rock'n Shaolin: Legend of the Seven Paladins 3D

The first Build game (Accend, 1994), ported here from BuildGDX's Java reimplementation to C on [`../jfbuild`](../../shared/jfbuild) and run on the **jfSW core** as set `jfSW_SHAOLIN`.

## Layout

| Path | What |
|---|---|
| `_Other/dnk-Rock'n Shaolin.mgl` | the menu entry |
| `games/dnk/jfSW_SHAOLIN/` | the set folder: launcher, switches |
| `build-tools/` | the port: `src/` (the game in C), `CMakeLists.txt`, `q_shaolin.sh`, the art and host patches, the logo |
| `docs/PORT_PLAN.md` | the port plan |
| `data/` | the game's files (not in the repository) |

## State

Ported 2026-12-02: the intro, the hub map and the levels draw on the SS1, and sound effects and FM music play. Not yet played with a pad.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.

## The start logo (2026-12-08)
The program asks for its logo already (`MiSTer_PickGame()`, id SHAOLIN), so no rebuild is needed. `package/logos/SHAOLIN.png` is an English logo of our own typesetting: ROCK'N SHAOLIN with the English release's subtitle LEGEND OF THE SEVEN PALADINS (`tools/logos/make_typeset_logos.py`, Bangers, OFL; ATTRIBUTION.md), shipped as `games/dnk/jfSW_SHAOLIN/logos/SHAOLIN.mhl`. It replaced the earlier logo cut from the game's own (Chinese) title art, ART tile 611, on the SS1 (2026-12-08, WindyCityJess: "Looks good"); `build-tools/logo/SHAOLIN.png` and `.mhl` are now this one too, while `build-tools/logo/tile611.png` is still the game's art and should not be in the public repository.
