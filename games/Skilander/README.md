# Skilander

Skilander (a 2024 scene skiing game) on the MiSTer: a new host written from the Ghidra decompile of `maxbuild.exe`, with Lua 5.3 and KDM sound on [`../jfbuild`](../../shared/jfbuild), run on the **jfSW core** as set `jfSW_SKILANDER`.

## Layout

| Path | What |
|---|---|
| `_Other/dnk-Skilander.mgl` | the menu entry |
| `games/dnk/jfSW_SKILANDER/` | the set folder: launcher, switches, README |
| `build-tools/` | the host (`src/`), `CMakeLists.txt`, `q_skilander.sh`, the pad and KDM volume patches, the logo maker |
| `decompiled/` | the Ghidra output the host was written from: functions, strings, the Lua bindings (kept on this machine only; how it was read: `docs/ghidramcp_bindings.md`) |
| `docs/PORT_PLAN.md` | the port plan |
| `data/` | the game's files (only `data/readme.txt` is in the repository) |

## State

Runs on the SS1. The game has no cheats.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). Game data is never in the repository: bring your own copy. Licenses and origins: [ATTRIBUTION.md](../../ATTRIBUTION.md).

This project was developed with the assistance of AI.
