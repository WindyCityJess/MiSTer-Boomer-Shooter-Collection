# Forks and pull requests

The engines were consolidated into this repository on 2026-11-30 and ten forks were deleted (turok-port,
SurrealEngine_MiSTer, cannonball, OpenDUNE, rottexpr, taradino, jfcorr8, crispy-doom, CrispyDoom_MiSTer, and
the private ss1-game-recommendations). A fork stays on github.com/WindyCityJess only while a pull request from
it is open, because a GitHub pull request cannot change its source repository: the change is made here and
cherry-picked onto the fork's `mister-pads` branch. State on 2026-12-16 (WindyCityJess deleted the forks that backed the closed ones that day):

| Upstream pull request | Content | State |
|---|---|---|
| ItsDanik/eduke32#1 | gamepad input, rumble, OSD Cheats page, render thread, packed snapshots (the engine) | closed |
| ItsDanik/eduke32#2 | WWII GI: the gun is not drawn while the knife plays | closed |
| ItsDanik/Hybrid_MiSTer#1 | MiSTer triggers | closed |
| ItsDanik/jfbuild#1 | pad menu buttons, OSD Resolution while running, 640-wide modes | closed |
| ItsDanik/EDuke32_MiSTer#1, jfSW_MiSTer#1, ecwolf_MiSTer#1 | the game lists | closed |
| jonof/jfwhaven#2, jonof/jftekwar#7 | the Witchaven and TekWar ports | closed |
| jeddhor/EC7Wolf#36 | the MiSTer build of Corridor 7 | closed |
| fabiangreffrath/taradino#140, #141 | joystick buttons by instance id; type-punned reads | merged |

No fork is needed any more (WindyCityJess/jfbuild was deleted too). jfwhaven2 and the two ecwolf forks, the last ones not moved, came in on 2026-12-16 as `games/Witchaven2/jfwhaven2`, `games/Wolf3D/ecwolf` and `games/Wolf3D/ecwolf_MiSTer`. WindyCityJess/MiSTer_Tools
was retired on 2026-12-16: its source was already `tools/MiSTer_Tools` here, its Downloader database is built here
(`.github/workflows/mister_tools_db.yml`, branch `mister-tools-db`) and its releases moved to this repository. Details and the full fork table: `ATTRIBUTION.md`, [pull-requests/PR_NOTES.md](pull-requests/PR_NOTES.md); the patches themselves are in [pull-requests/](pull-requests/).

---

Part of the [MiSTer Boomer Shooter Collection](../README.md). This project was developed with the assistance of AI.
