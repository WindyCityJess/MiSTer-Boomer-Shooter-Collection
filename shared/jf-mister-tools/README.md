# jf-mister-tools

The scripts the jfbuild ports share (TekWar, Witchaven, Witchaven II, Corridor 8, and the ports built on them:
Fate, Rock'n Shaolin, Skilander, Shadow Warrior's extras, Rise of the Triad and OutRun for the crash reporter).
Each was copied unchanged between the games' `build-tools/` folders; one copy lives here now and the build
scripts call it from here.

| File | What |
|---|---|
| `patch_cheats.py` | the OSD Cheats page in the engine |
| `patch_rumble.py`, `patch_whrumble.py` | rumble in the engine and in the Witchaven-family games |
| `patch_osdres.py` | the OSD resolution while a game runs |
| `patch_text.py` | the 640-wide text fix |
| `patch_wide.py` | wide mode |
| `patch_nointro.py` | skip the intro |
| `patch_whpad.py` | the pad's button order in the Witchaven-family games |
| `mister_crash.c` | the crash reporter: a crash prints the signal and a backtrace into the game's log |
| `gen_jf_launcher.py`, `deploy_jf.sh` | the set's launcher, and build-and-deploy for TekWar and Witchaven |

Per-game variants (`patch_padkeys.py`, `mister_port.c/.h`, `CMakeLists.txt`) stay in each game's `build-tools/`.

---

Part of the [MiSTer Boomer Shooter Collection](../../README.md). This project was developed with the assistance of AI.
