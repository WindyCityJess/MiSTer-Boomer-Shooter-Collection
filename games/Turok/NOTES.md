# Turok for MiSTer: notes

How the port works and how it is built. For playing it, see the [README](README.md).

TODO: sections on how this port works that are its own (ECWolf: *Frame pacing*), or none (`hybrid/docs/readme.md`).

## Building

Everything builds in Docker on a Linux PC.

```sh
git clone --recursive https://github.com/ItsDanik/Turok_MiSTer.git
cd Turok_MiSTer
./build.sh              # ARM game binary  -> build/mister/turok
./core/build_core.sh    # FPGA core (Quartus Lite 17.0.2) -> core/output_files/Turok.rbf
./package.sh            # release zip      -> dist/Turok_YYYYMMDD.zip
```

The toolchain image (Debian bullseye, glibc 2.31 to match the MiSTer) is built from `hybrid/toolchain/` on first use. The first build also downloads and builds SDL2, SDL2_mixer and SDL2_net.

### Repository layout

| Path | |
|---|---|
| `hybrid/` | submodule: [ItsDanik/Hybrid_MiSTer](https://github.com/ItsDanik/Hybrid_MiSTer), what all our hybrid ports share: the FPGA host module, the ARM side library, SDL2 drivers, the launcher (`danik_hybrid_ports.sh`), toolchain and conventions. See its README. |
| `core/` | FPGA core, based on [Template_MiSTer](https://github.com/MiSTer-devel/Template_MiSTer): `Turok.sv` (OSD and button names) around `hybrid/rtl/hybrid_host.sv` |
| `turok/` | the game (turok-port) with the MiSTer changes, in this repository since 2026-11-30 (before: the fork WindyCityJess/turok-port, branch `mister`) |
| `package/` | files shipped in the release next to the binary (`danik_hybrid_launch.sh`, README), and `games.txt`: the games and their menu entries |
| `releases/` | release packages |

### Development notes

- *Gamma* (WindyCityJess, 2026-12-08): the framework's OSD line after *Scandoubler Fx* (status bits 112:110; `hybrid/README.md` "Video modes", `hybrid/rtl/hybrid_gamma.sv`), between `hybrid_host` and `video_mixer` in `core/Turok.sv`, as in the template. No game code.
- `./build.sh host` builds the same game for the PC. It runs against `hybrid/tools/fakecore`, a stand-in for the FPGA core that takes scripted input and saves screenshots and audio:
  ```sh
  gcc -O2 -o build/host/fakecore hybrid/tools/fakecore.c
  build/host/fakecore /tmp/shm script.txt audio.raw &
  cd <data folder> && MISTER_HYBRID_SHM=/tmp/shm <repository>/build/host/turok
  ```
- `MISTER=root@<address> tools/test_on_mister.sh <id>` tries the build on a MiSTer next to what is installed there, without installing it: from `/tmp`, with the installed game's folder mirrored there (what the game writes stays in `/tmp`) and its own OSD settings. `list` and `nodata` for the core started by itself and without data, `log` for the game's log, `stop` to remove all of it again.
- `touch /tmp/turok_nolaunch` on the MiSTer keeps the core loaded without starting the game, so you can start a development binary by hand (set `MISTER_HYBRID_CORE=Turok`, and `MISTER_HYBRID_SET` for a game's set name). `/tmp/danik_hybrid_ports.log` shows what the launcher daemon did.

## Reference material (WindyCityJess, 2026-11-29)

- PCGamingWiki, Turok: Dinosaur Hunter: https://www.pcgamingwiki.com/wiki/Turok:_Dinosaur_Hunter (the PC releases, their
  data files and known fixes; the Remastered release is the one most players have).
- Turok Sanctum, basic modding guide: https://turoksanctum.com/turok-dinosaur-hunter-basic-modding-guide/ (the Remastered
  game's KPF archives, scripts and map format: what the game data looks like on disk).

### The missing audio sources: turoksnd/abi (WindyCityJess, 2026-11-29)

docs/STATUS.md: upstream turok-port builds need `turoksnd/abi/*.c`, which its repository does not carry. What that is: in the
leaked Turok: Dinosaur Hunter (1997) Nintendo 64 source archive, `turoksnd/` is Iguana Entertainment's customized copy of the
SGI/Nintendo 64 audio library (libaudio: seq.c, sndpgetstate.c and the rest), and `turoksnd/abi/` the Audio Binary Interface:
the RSP command lists and microcode interface that mix audio, decode ADPCM, run the sound players (alSndp*) and play MIDI
sequences (alSeq*, alCSeq*). In the public mirrors and decompilation projects (RetroReversing's turok-decomp on GitHub) it sits
next to `src/` (tengine, the game) and `seqtest/` (sequence test utilities). Not to be confused with the retail PC release's
`TUROKSND.11K` / `TUROKSND.22K`, which are packaged sound archives (data), not source.

For the port this means the audio half is a libaudio-on-the-CPU problem: those alSndp*/alSeq* routines (or a reimplementation
of the handful tengine calls) have to be linked in place of `port/src/audio_lib_stub.c`. Where the sources come from, and
whether a leaked archive may be used at all, is WindyCityJess's call; nothing of it is in this repository.

## Pinedra GPU build (2026-12-07)

A second, separate build that draws with the Pinedra GPU core (fixed-function OpenGL 1.4) instead of the software
rasterizer: `tools/build_pinedra.sh`, the renderer `mister/gfx_pinedra.cpp`. How it works, the combiner mapping, the PC
check and how to try it on a MiSTer: [PINEDRA.md](PINEDRA.md).
