# SurrealEngine for MiSTer: notes

How the port works and how it is built. For playing it, see the [README](README.md).

## The software render device

Surreal Engine's render devices are Vulkan, OpenGL and Direct3D 11. With `-DMISTER_HYBRID=ON` none of them is built, nor the libraries they need (SurrealGPU, X11, Wayland, D-Bus, GTK, fontconfig, OpenAL, ALSA), nor the editor and debugger. What is built instead:

- `SurrealEngine/RenderDevice/Software/SoftwareRenderDevice.cpp`: every draw call of the engine's `RenderDevice` interface rasterized on the CPU into a 32-bit frame with a floating point depth buffer (1/z). Polygons are clipped at the near plane, projected, and filled row by row; texture coordinates are perspective correct every 16 pixels and linear in between, as in the software renderers of the game's time. Lightmaps and fog maps are sampled bilinearly at those 16-pixel steps. The frame goes to the window as a bitmap (`Widget::PresentBitmap()`), which SDL's "mister" video driver hands to the core.
- `SurrealEngine/Audio/AudioPlayer/SDLAudioPlayer.cpp`: the engine's own mixer played through SDL.
- `SurrealEngine/MiSTer/mister_port.c`: frame pacing (`MiSTer_WaitFrame()` after every frame), the message when no game is found, the exit code.
- `Tools/SoftwareRenderTest`: draws a lit floor, tiles and a triangle without a window or game data, checks pixels whose values are known, writes the frame as a PPM and times the floor. It is built with the game (`build/<target>/SoftwareRenderTest`).

No launcher window: the game is the folder named on the command line. The window is 320x240 (`SURREAL_MISTER_MODE=<width>x<height>` for another mode).

What is missing and what could make it faster: [BACKLOG.md](BACKLOG.md).

## Building

Everything builds in Docker on a Linux PC.

```sh
git clone --recursive https://github.com/WindyCityJess/SurrealEngine_MiSTer.git
cd SurrealEngine_MiSTer
./build.sh              # ARM game binary  -> build/mister/surrealengine
./core/build_core.sh    # FPGA core (Quartus Lite 17.0.2) -> core/output_files/SurrealEngine.rbf
./package.sh            # release zip      -> dist/SurrealEngine_YYYYMMDD.zip
```

The toolchain image (Debian bullseye, glibc 2.31 to match the MiSTer) is built from `hybrid/toolchain/` on first use. The first build also downloads and builds SDL2, SDL2_mixer and SDL2_net.

### Repository layout

| Path | |
|---|---|
| `hybrid/` | submodule: [ItsDanik/Hybrid_MiSTer](https://github.com/ItsDanik/Hybrid_MiSTer), what all our hybrid ports share: the FPGA host module, the ARM side library, SDL2 drivers, the launcher (`danik_hybrid_ports.sh`), toolchain and conventions. See its README. |
| `core/` | FPGA core, based on [Template_MiSTer](https://github.com/MiSTer-devel/Template_MiSTer): `SurrealEngine.sv` (OSD and button names) around `hybrid/rtl/hybrid_host.sv` |
| `surrealengine/` | dpjudas/SurrealEngine with the MiSTer changes, in this repository since 2026-11-30 (before: branch `mister` of the fork WindyCityJess/SurrealEngine_MiSTer, whose `main` held this folder) |
| `package/` | files shipped in the release next to the binary (`danik_hybrid_launch.sh`, README), and `games.txt`: the games and their menu entries |
| `releases/` | release packages |

### Development notes

- `./build.sh host` builds the same game for the PC. It runs against `hybrid/tools/fakecore`, a stand-in for the FPGA core that takes scripted input and saves screenshots and audio:
  ```sh
  gcc -O2 -o build/host/fakecore hybrid/tools/fakecore.c
  build/host/fakecore /tmp/shm script.txt audio.raw &
  cd <data folder> && MISTER_HYBRID_SHM=/tmp/shm <repository>/build/host/surrealengine
  ```
- `MISTER=root@<address> tools/test_on_mister.sh <id>` tries the build on a MiSTer next to what is installed there, without installing it: from `/tmp`, with the installed game's folder mirrored there (what the game writes stays in `/tmp`) and its own OSD settings. `list` and `nodata` for the core started by itself and without data, `log` for the game's log, `stop` to remove all of it again.
- `touch /tmp/surrealengine_nolaunch` on the MiSTer keeps the core loaded without starting the game, so you can start a development binary by hand (set `MISTER_HYBRID_CORE=SurrealEngine`, and `MISTER_HYBRID_SET` for a game's set name). `/tmp/danik_hybrid_ports.log` shows what the launcher daemon did.
