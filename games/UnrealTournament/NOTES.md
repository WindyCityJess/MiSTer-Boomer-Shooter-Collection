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

## Memory: destroyed actors and unloaded maps are freed (2026-12-05)

The engine never freed anything (`GC::Collect` is commented out upstream), and on the SS1 the game ran out of
memory in minutes. Found with a PC build of the MiSTer configuration (WSL `~/ionfury/third/surreal-host`, the
hybrid library compiled natively, `SDL_VIDEODRIVER=dummy`) and heaptrack:

- the intro map spawns ~2,700 `UT_SpriteSmokePuff` a second (`SmokeGenerator`), each kept ~1 KB after its
  LifeSpan ran out: 5.5 MB/s. Actors destroyed by their LifeSpan are now freed 3 seconds later
  (`ULevel::FreeExpiredActors`, once a frame from `Engine::Run`; `SURREAL_KEEP_EXPIRED=1` turns it off);
- every spawn made a new name (class + counter) in a name table that never shrinks: freed actors' names are used
  again by the next spawn of their class (`UActor::RecycledNames`);
- the intro reloads `CityIntro` every ~95 s and each load made a new package while the old one stayed, ~45 MB a
  time: at `UnloadMap` every object of the old map package is freed (`FreeMapPackage` in Engine.cpp; its delayed
  loads and queued actors dropped first; script `new` objects live in the Engine package and are not touched;
  `SURREAL_KEEP_LEVELS=1` turns it off).

PC, intro, no input: 820 MB after 2 minutes before; 297 MB after 5 minutes and flat after.

## The white picture: lightmaps, fog maps and S3TC textures (2026-12-07)

On the SS1 the intro (CityIntro) was nearly all white with a few black shapes. The PC build showed the same, so it
was not ARM-specific (no float-to-int, `char` or NEON difference). The cause, in
`RenderDevice/Software/SoftwareRenderDevice.cpp` (`ConvertMip()`, whose `default:` case fills a texture it does not
know with white):

- the light system makes lightmaps and fog maps as `RGBA32_F` (`LightSystem_Light.cpp`, `LightSystem_Fog.cpp`, the
  "float high quality" branch). Every lightmap was white (twice the light) and every fog map white and opaque, which
  covered each world surface with white;
- this game's textures carry S3TC mipmaps (`bHasComp`), and `UTexture::Load` makes those the `UsedMipmaps`
  (`BC1`..`BC3`): every world texture was white too.

Fixed: `RGBA32_F` is converted (clamped as floats, NaN to 0); a texture with S3TC mipmaps is drawn from its 8-bit
mipmaps and palette (`GetTextureSource()`, as UT's own software renderer did), and BC1/BC2/BC3 are decoded for a texture
that has no others. Meshes were drawn right before (P8 skins), which is why the soldier and the smoke looked fine.

Frames without a screen: `SURREAL_SHOT=<prefix>` writes every `SURREAL_SHOT_EVERY`'th frame (300 by default) as
`<prefix><n>.ppm`. On the PC: `SURREAL_SHOT=~/xd/ut/r SURREAL_SHOT_EVERY=60 SDL_VIDEODRIVER=dummy
SDL_AUDIODRIVER=dummy ~/ionfury/third/surreal-host2/SurrealEngine <data folder>`.
