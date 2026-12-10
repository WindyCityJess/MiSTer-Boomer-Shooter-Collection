# SurrealEngine for MiSTer: backlog

What is open, in three parts: the port itself, the engine's own known bugs (from upstream's `Docs/Status.md`), and other projects worth reading for fixes and speed.

Upstream asks that changes made mainly with LLM tools are not sent to it as pull requests (`NO-AI Code Rule.md` in dpjudas/SurrealEngine). Everything here stays in this fork.

## 1. The port

### Not tested yet

Nothing below has run with game data or on a MiSTer. Checked so far (2026-11-25): the engine builds for x86-64 and for ARMv7 (Cortex-A9, NEON); `SoftwareRenderTest` (synthetic polygons) passes on both, the ARM one under qemu's Cortex-A9, with the same frame bit for bit; without game data the engine shows its message on the framework's fake core and exits.

- [ ] First run with Unreal Tournament v436 data on a PC (`./build.sh host`, against `hybrid/tools/fakecore`)
- [ ] First run on a MiSTer; measure the frame time (`FPS Counter` in the OSD)
- [ ] FPGA core built with Quartus (`core/build_core.sh`); the template's core is unchanged apart from `CONF_STR`, `MIDI_SYNTH` 0 and `HUD_EDGES` 0
- [ ] Binary built in the framework's Docker toolchain (glibc 2.31). The ARM binary made so far came from Ubuntu's cross compiler, as a compile check only

### Video

- [ ] Draw RGB565 straight into the window surface (`SDL_MISTER_DIRECT=1`) instead of a 32-bit frame that SDL converts: saves a conversion of every frame
- [ ] Menus: UT's UWindow menus are laid out for 640x480. At 320x240 they will not fit. Options: 640x480 for menus only (interlaced at 15kHz), or the world drawn at half size into a 640x480 frame
- [ ] HUD margins (`MiSTer_HudRows()`), then `HUD_EDGES` back to 3 in `core/SurrealEngine.sv`
- [ ] 320x200 and the other modes: only 320x240 is asked for now (`SURREAL_MISTER_MODE=<w>x<h>` overrides it)
- [ ] Gamma and brightness (`RenderDevice::Brightness`, the gamma settings) are ignored

### Software render device: missing

- [ ] Stencil: `DrawStencilPolygon()` and `SetStencilRef()` do nothing, so portals and mirrors are drawn without their mask
- [ ] `SceneNode::NearClip` (the mirror's clip plane) and `Zoom` are ignored
- [ ] Macro textures and detail textures are not drawn (fog maps are)
- [x] The intro (and every map) drawn white with black shapes (2026-12-07, `RenderDevice/Software/SoftwareRenderDevice.cpp`): the light system's lightmaps and fog maps are `RGBA32_F` and this game's textures have S3TC mipmaps (`bHasComp`), none of which `ConvertMip()` knew, so each was filled with white: white light and an opaque white fog over every world surface. `RGBA32_F` is converted now, S3TC textures are drawn from their 8-bit mipmaps (as UT's own software renderer did), and BC1/BC2/BC3 are decoded for a texture that has only those. Not ARM-specific: the PC build showed the same picture
- [x] Fog maps are rebuilt and converted from float every frame (`LightSystem::GetFogmap` marks them changed each scene): on the PC, frames drawn in the same 90 s fell from 29x60 to 16x60 once lightmaps and fog were really drawn (not measured further). A cheaper path: 8-bit fog maps (the `#else` branch in `LightSystem_Fog.cpp`), or converting only the texels that changed. 2026-12-07: measured, the conversion was 0.4-0.6 ms a frame and the building 3-9 ms; fog maps are now built again only when the camera or the surface moved, and fog balls that cannot reach a surface are skipped (4.6 to 1.5 ms in the intro, NOTES.md)
- [ ] Textures with S3TC mipmaps keep both sets in memory (`UTexture::Load` copies the compressed ones into `UsedMipmaps` as well): on the MiSTer the S3TC copies could be dropped
- [ ] Texture filtering: nearest only; one mipmap per 16-pixel span, picked along the row
- [ ] `PF_Environment` and the wavy flags have no special handling in the device
- [ ] `UpdateTextureRect()` converts the whole texture again
- [ ] Editor hit testing (`PushHit()` / `PopHit()`): not needed for the game

### Software render device: speed

Measured 2026-12-07 on the PC with `SURREAL_PROF` (NOTES.md, "Speed, a crash and the missing opponents"). A
botmatch frame: world 3-6 ms, meshes 2-4, the first person weapon 3, the HUD's scripts 2, visibility 1-4, the tick
2-3.5; the intro: the tick 8-16 (thousands of smoke puffs), visibility 4, lightmaps 3, world 6. Not yet measured on
the SS1 itself (qemu's split is distorted by its software floating point). Left, most promising first:

- [ ] Measure on the SS1: `SURREAL_PROF=60` in the game's log, a botmatch and the intro, to rank what follows for the ARM
- [ ] Both CPUs: draw calls queued per frame and replayed by two threads, each on half the rows (the device is 40-60 % of a botmatch frame on the PC). The second core also mixes the sound: measure
- [ ] NEON: the engine's SSE2 paths (`USE_SSE2`: lightmap building, light effects, matrices) fall back to plain C on ARM. The sse2neon header could map them to NEON. Lightmaps rebuilt every frame for pulsing lights cost 1-10 ms on the PC in the intro
- [ ] Meshes: each face computes its 3 vertices and their light again (shared vertices 6 times); a vertex pass per mesh first, then the faces
- [ ] Less overdraw: a span buffer or front-to-back order for the world (it comes out of a BSP) would skip hidden pixels before they are textured
- [ ] 16-bit frame and 16-bit depth (half the memory traffic; the DE10-nano's DDR3 is slow); `Lock()` clears 600 KB a frame
- [ ] Surface cache as in Quake: texture times lightmap built once per surface and mipmap, so the inner loop is a plain copy
- [ ] Fog maps when the camera moves: still built every frame for the surfaces a fog ball reaches (1.5 ms in the intro on the PC); every second frame would halve it, with a change in the picture
- [x] Specialized inner loops (2026-12-07): the opaque, depth tested, power-of-two span by one of 16 loops; world 14-20 % less under qemu, 0-18 % on the PC (`SURREAL_SLOWSPAN=1` for the old one)
- [x] Back faces of meshes skipped before they are lit (2026-12-07, `Render/VisibleMesh.cpp`, LOD meshes): mesh draw calls 3.4 to 1.9 ms on the PC (`SURREAL_MESHCULL=0` for the old way)
- [x] The BSP clipper without SSE clipped every triangle (2026-12-07, `Render/BspClipper.cpp`): a wrong test (`clipd[i]` for `clipd[j] < 0`); ARM only
- [x] Fog maps built again only when the camera or surface moved, and only against the fog balls that can reach the surface (2026-12-07)
- [x] The BSP clipper (visibility) skips surfaces and bands of rows in cells of its buffer already covered (2026-12-08, `Render/BspClipper.cpp`): the same surfaces, 24 % fewer instructions standing, none walking (`SURREAL_CLIPCELLS=0` for the old one; NOTES.md). A picture-size clipper was tried and taken out (20-25 % more surfaces drawn on the SS1)
- [ ] The BSP clipper: coverage at the picture's size with the 2048x1080 rule only on surface edges, to be cheap and as tight
- [x] Freeing expired actors without a `dynamic_cast` per property (2026-12-08, `ULevel::ClearReferencesTo`): 40-48 ms every 2 s on the PC to 2 ms; and the bots' path search without a hash map per search
- [ ] Bot tick spikes (100-230 ms on the SS1): a Roaming bot's decision makes 1,100-3,400 box sweeps (`ReachableWalking` in 3 `MarkReachableNavEndPoints`); `SURREAL_TICKSPIKE` shows it. Needs a behavior change to go: short-lived reachability cache, a decision spread over frames, or fewer walking steps (NOTES.md)
- [ ] A bot's marking made over frames (2026-12-09, `SURREAL_BOTSLICE=300`, off by default: no clear gain on the SS1, see NOTES.md): FindPathToward marks from a nearby "hold" point in the bot's ticks, 300 box sweeps a frame, and goals no markable point leads to get "nothing" without a marking. PC, 8 matches: ticks of 600+ sweeps 3,415 to 1,097, 99th percentile 1,744 to 1,398; the most in one tick hardly moved (1,811-3,045). Left over: `FindBestInventoryPathNow` (Roaming without a hold point, TacticalMove / RangedAttack / Retreating) and the spread's ~60 path searches in one frame. Deaths per match lower (sum 78 against 125): Jess to judge on the SS1 (NOTES.md)
- [ ] The game depends on heap addresses (2026-12-08, NOTES.md): the same binary with `GLIBC_TUNABLES=glibc.malloc.tcache_count=0` plays another game from about frame 800; memcheck finds no read of unwritten memory. Some order or hash of pointers

### Sound and input

- [ ] Sound goes through the engine's own mixer (`AudioPlayerDevice`) to SDL: not heard yet. Upstream's default device is OpenAL, which this build leaves out
- [ ] Music: tracker modules through libopenmpt on the ARM; may be a large share of the CPU
- [ ] Gamepad: stick speeds are set from the keyboard's values and will need tuning on a real pad
- [x] Gamepad in the menus (2026-12-07, `MiSTer/MisterGamepad.cpp`): the d-pad puts the pointer on the next UWindow control in that direction (menu bar and pull-down items, tabs, buttons, checkboxes, combos and their open lists, list rows, sliders, edit boxes), scrolling pages and lists as it goes; on a slider left / right change the value, on a combo with arrows they press them. OK / Fire click (a closed combo opens with its script's `DropDown()`), Back / Start close (an open combo list first), the left stick moves the pointer. Driven on the PC with `SURREAL_PADTEST="<frames>:<button> ..."` (`SURREAL_PADLOG=1`, `SURREAL_PADDUMP=1` print what it does): menu bar, pull-downs, Preferences (tabs, page scrolling, combos, sliders, checkboxes, Close), Practice Session (Start launched the match). Not yet tried with a real pad on the MiSTer
- [x] Gamepad in play (2026-12-07, `MiSTer/MisterGamepad.cpp`): Jess on the SS1 (8BitDo Pro, X-input): "one button brings up the menu and I'm not getting a jump button". In play the MiSTer menu's OK / Back (buttons 28 / 29) were Enter and Escape, and Back is B (bottom) by default: the jump button opened the menu. They do nothing in play now; Start alone opens it (the menus keep OK / Back). Jump itself was fine (`Jump` and `aUp`: the player's z rises on the PC). Buttons laid out as the collection's other shooters (EDuke32 `misterButtons`, Terminator): R / R2 Fire, B / L2 Alt Fire (UT has no use / open), A Jump, L Duck, Y Next Weapon, X Use Item, R3 Prev Weapon, L3 walk / run, Select Scores, Start menu, d-pad walk and strafe. The core's button positions stay as they were (`jn` R, L, B, A, X, Y, Select, Start); only what each does and the `J1` names changed (the names show after the next core build). Checked on the PC with `SURREAL_PADTEST` (now takes every button: a b x y l r select start l2 r2 l3 r3, the d-pad, ok back, both sticks, `*<frames>` to hold) and `SURREAL_PADTRACE=<n>` in a practice match (DM-Deck16][): A jumps (z -658 to -595), B and L2 alt-fire, R and R2 fire, B / OK / Back leave the menu shut, Start opens it, the d-pad strafes, L ducks, L3 walks (119 against 400). Not yet tried with a real pad
- [ ] Gamepad in the menus: typing (player name, server address) needs a keyboard; the server browser's grid is reached with the stick only
- [ ] Single player ladder and tutorials: `Engine::LoginPlayer` accepts travel items only for `TRAVEL_Relative`, and the ladder starts its matches with `ClientTravel(..., TRAVEL_Absolute, True)`: the LadderInventory is dropped, `InitRatedGame` never runs, and no rated bot can spawn (the tutorial's opponent at its last step, every ladder match's bots). Fix in `Engine.cpp`: also when `ClientTravelInfo.TransferItems` (2026-12-07, NOTES.md). Not yet tried
- [x] Crash a few seconds into a botmatch (2026-12-07, `Light/LightSystem.cpp`): an actor's `TouchingLights` kept a light destroyed by its LifeSpan, freed 3 s later by `ULevel::FreeExpiredActors`; drawing the first person weapon read it. Lists are made again when a light leaves the level
- [ ] Gamepad bindings are fixed in the port; `User.ini`'s joystick lines are ignored
- [ ] `MiSTer_PickGame()`: one game only (the folder the launch script names). Unreal Gold would be a second entry of `package/games.txt`

### Repository

- [ ] `README.md`, `NOTES.md`, `package/games/SurrealEngine/README.txt`: the template's `TODO`s
- [ ] The game's logo (`package/logos/UnrealTournament.png`, 440x200) and the banner and screenshots in `docs/`: `package.sh` refuses without the logo

## 2. Known engine bugs (upstream)

From upstream's status page, November 2026. They are the engine's, not the port's.

### All games

- [ ] Movers: projectiles pass through some movers
- [ ] Movers: the player can get stuck on some movers when approaching from certain angles
- [ ] Movers: encroachment is not implemented, so movers do not crush anything or return to their previous position
- [ ] Mirrors and reflections are drawn a bit wrong, especially around the edges of world geometry
- [ ] Portals somewhat work, but can push players and projectiles in unexpected directions
- [ ] Semisolid brushes: usually the player falls through them as if they were not there
- [ ] Bot and scripted pawn AI is better than before but not fully working
- [ ] Bots rotate their whole body (feet off the ground) to look up and down
- [ ] Waving water textures at the end of waterfalls are drawn broken (NyLeve's Falls in Unreal, DM-ArcaneTemple in UT)
- [ ] Underwater collisions are somewhat buggy, especially in Klingon Honor Guard
- [ ] A power-up's screen tint (Invisibility, Energy Amplifier) stays, and adds up with each pick-up, until the next map
- [ ] The `viewclass` command crashes with a null dereference
- [ ] Opening a map sometimes stops with "Failed to spawn the player actor"
- [ ] Sounds can become too loud (Pulse Rifle secondary fire, the minigun)
- [ ] Inventory from loaded saves does not carry over to the next map
- [ ] Saving packages (`.u*` files, saved games) is not fully implemented
- [ ] No networking at all
- [ ] Native mods will never work, by design

### Unreal Tournament

- v436 launches; menus work and botmatches can be played. Bots behave more or less as in Unreal, and some maps miss some functions
- v469c launches; touch events do not work. Anything beyond 469c does not boot
- [ ] [469] Many new native functions are not implemented
- [ ] Shock Rifle beams are drawn glitchy
- [ ] The player can slide through some of the catwalks in the lava room of DM-Conveyor

### Unreal (Gold)

- 226 launches; menus work most of the time; single player maps and botmatches can be played; bots sometimes move and attack
- 227i launches; some menu items do not work; emitters and static meshes are not implemented. 227j is untested, 227k_14 crashes at once
- [ ] [227] Many new native functions are not implemented
- [ ] [227i] The Translator Scale option does nothing
- [ ] Some UPak native functions are not implemented
- [ ] Nali Fruit Seeds and ASMDs in a map are not drawn, but can be picked up
- [ ] ASMD tertiary fire rings are drawn wrong

### Other games

- Deus Ex 1112fm: boots to the title screen; the start of the training map can be played. Missing natives, an unfinished conversation system, a Load Game menu that locks up, missing HUD text, DataCubes and books that cannot be read
- Tactical-Ops: crashes at once (cannot find `TO_Replacer.ini`); menus and maps crash
- Klingon Honor Guard 1.1: launches. Keys cannot be bound in the game (the ini file works); starting a botmatch crashes
- Nerf Arena Blast: boots, little tested
- Every other UE1 game crashes at startup

## 3. Other projects to read

Found by search in November 2026. Only the pages named were read; none of their code has been examined or used.

| Project | What it is | Use here |
|---|---|---|
| [Panzerschrek/Square-Wheel](https://github.com/Panzerschrek/Square-Wheel) | A modern software-rendered engine (Rust) | Speed: it builds one texture per visible polygon each frame (texture times lightmap, at the right mipmap), splits the screen into regions for its threads, and draws the world back to front from the BSP without a z-buffer |
| [Quake II's software renderer, reviewed by Fabien Sanglard](https://fabiensanglard.net/quake2/quake2_software_renderer.php) | A write-up of id's renderer | Speed: the surface cache and span-based drawing named in part 1 come from this family of renderers |
| [Slipyx/UT99](https://github.com/Slipyx/UT99) | UT99's UnrealScript sources (469b), exported for reference; no licence stated | Bugs: what the game's scripts expect of the native functions the engine still lacks (movers' encroachment, bot AI, screen flashes). Reference only |
| [OldUnreal/UnrealTournamentPatches](https://github.com/OldUnreal/UnrealTournamentPatches) | The community patch for UT (releases and issue tracker; the engine source is not public) | Bugs: release notes and issues describe how 469 behaves where it differs from 436 |
| [CacoFFF/XC-UT99-Old](https://github.com/CacoFFF/XC-UT99-Old) | XC_Engine, native extensions for UT99 | Bugs: possibly its collision and path code, for the mover and semisolid problems. Not looked at beyond its name |
| [zefir1990/SurrealEngine-Emscripten](https://github.com/zefir1990/SurrealEngine-Emscripten) | A web build of SurrealEngine with an OpenGL ES 2.0 renderer in progress | Another reduced-platform build of the same engine: where its build differs from upstream's |

Not to be used: repositories that host Epic's original Unreal Engine 1 source (one turned up in the search). That code is Epic's and has no licence that allows copying it into this port.
- [x] A Roaming bot's FindBestInventoryPath spread over frames (2026-12-08, `SURREAL_BOTSPREAD`, Jess's choice): the most sweeps in one tick 4,700-5,800 to 1,600-3,000 on the PC; left: `FindPathToward`'s own marking (Roaming without a fresh marking, and the other states)
- [x] A bot's reachable points used again for 0.25 s (2026-12-09, `SURREAL_BOTREACHCACHE`): the same spot all of them, within 8 units the unreachable ones skipped; bot ticks of 700+ sweeps -23 %, walking tests per marking 58 to 31; the single largest tick unchanged (a fresh marking still costs what it did)
