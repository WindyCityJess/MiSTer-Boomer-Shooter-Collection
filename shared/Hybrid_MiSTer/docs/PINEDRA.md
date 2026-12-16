# The library on the Pinedra GPU core

[Pinedra](https://pinedra.ai) is a fixed-function GPU core for the MiSTer. Its ARM driver gives a program
OpenGL 1.x, and its SDL2 gives it input and sound. A game built for Pinedra, such as Turok or Unreal
Tournament with an OpenGL 1.x renderer, runs on Pinedra's core instead of a hybrid core. This page
explains how such a game keeps the hybrid framework's features through the same `MH_*` API
(`hps/mister_hybrid.h`): the pad, the OSD's lines and triggers, the reset, the diagnostic report,
rumble, FM music, messages and the FPS counter.

Plan A ("Plan A" in the design notes) uses Pinedra's core unmodified, as the SDK ships it, with a
configuration string of the game's own swapped in (no fitter run).

## How it works

- **Build with `-DMISTER_PINEDRA`** and link `hps/*.c` as every hybrid game does. A GL game also links
  `pinedra/mister_pinedra_gl.c` and the runtime's `libGL.so.1`. Game code compiles unchanged.
- **`MH_Open()` finds the Pinedra core.** It needs the identity `"PNDR"` at `0x3100_0010` and a refresh
  count at `0x3100_2008 [15:0]` that moves; the memory keeps the identity after another core is
  loaded. It then starts the **bridge** (`hps/mister_pinedra.c`): a model of the hybrid core
  (`rtl/hybrid_host.sv`) in the program's own memory (a memfd). `mister_hybrid.c` maps the memfd as
  it maps `tools/fakecore.c`'s file, so everything above it works as on a hybrid core.
- **The bridge never writes Pinedra's framebuffers.** Of the control block it writes only the word at
  `0x60`: the OSD's hidden lines, for `MH_SetMenuMask()`. It only reads the rest.
- **The bridge's fields follow Pinedra's refresh count.** It ticks once at each refresh. When the
  screen is slower than the hybrid core's 59.64 Hz (a 50 Hz mode), it adds ticks in between, so
  `MH_CheckAlive()` never finds the count behind. A count that stands still for 100 ms means the
  core is gone. So does an identity that changes, or the driver's `pnd_gl_core_gone()`. After
  that, the bridge touches nothing.
- **The safety guard:** a build **without** `-DMISTER_PINEDRA` (every hybrid build) refuses in
  `MH_Open()` while a Pinedra core runs. It prints `mister: the Pinedra GPU core is loaded, not a
  hybrid core: running headless` and returns 0. Pinedra's framebuffer 0 is at `0x3000_0000`, where
  the hybrid layout is, and the hybrid SoundFont region `0x3100_0000..` covers Pinedra's control
  block. The check only reads, before anything is mapped for writing.

### What changed in existing files

`hps/mister_hybrid.c`, in 6 places, about 60 lines:

1. It includes `mister_pinedra.h`.
2. It adds a flag, `shm_is_pinedra`.
3. It adds `mh_pinedra_loaded()`, the read-only check above.
4. The guard and the bridge's attach are at the top of `MH_Open()`.
5. `corename_matches()`, `MH_CoreReloaded()` and `MH_QuitToMenu()` treat the bridge's file as the
   real core, not as a development file. So `/tmp/CORENAME` is compared, and quitting loads the menu.

A hybrid build behaves as before, with one small cost. On a hybrid core whose memory still holds a
Pinedra identity from an earlier session, `MH_Open()` takes up to 100 ms longer while it watches
the old refresh count stand still.

## Bit maps

### Input: Pinedra's input ring into the hybrid status words

The ring is at `0x3100_2800`: 256 events of 8 bytes, and the count is at `0x2000`. The bridge reads
it every millisecond. Each event is `[63:48]` the sequence number, `[47:44]` the type and `[31:0]`
the payload.

| Ring event | Payload | Hybrid word (`mh_input`) |
|---|---|---|
| 3: pad 0 buttons | `joystick_0` as Main sends it (bit 0 right, 1 left, 2 down, 3 up, then the string's `J1` order) | `joystick[0]`, unchanged |
| 5: pad 1 buttons (core 1.6.0) | the same | `joystick[1]` |
| 4: pad 0 sticks | lx, ly, rx, ry, 8 bits each, -127..127 | `analog_lx/ly/rx/ry[0]` (the same packing as hybrid word 3) |
| 6: one stick of pad 1 | x, y, `[16]` 1 = right stick | `analog_*[1]` |
| 1: key | `[9]` pressed, `[8]` E0, `[7:0]` PS/2 set 2 | key bitmap bit `{E0, code}` |
| 2: mouse | PS/2 status (buttons, X/Y sign), dx, dy (up positive), wheel | `mouse_x/y` accumulated as 9-bit values, `mouse_buttons`, `mouse_wheel` |
| 7..14: players 3..6 | | dropped (the hybrid core has two players) |

On the stock Pinedra core the buttons arrive in Pinedra's order (A, B, X, Y, L, R, Select, Start): the bridge puts the first eight in the order of `MISTER_HYBRID_JN` (the game's own `J1` order), and `mister_joymap.c` reads Main's mapping file for the menu entry's set name (`/tmp/CORENAME`, not `MISTER_HYBRID_SET`) the same way. `MISTER_HYBRID_PND_OWNCORE=1` says the core was built with the game's own string, and nothing is reordered.

Option lines the stock core's OSD cannot show (its string ROM is full) are held from outside: `MISTER_HYBRID_PND_FIXED="hi:lo=value,..."` (hybrid status fields), `MISTER_HYBRID_PND_STICKS="28:26,31:29"` (where the game's core has L. and R. Stick Sensitivity) and the entry's settings file `/media/fat/pinedra/settings/<slug>.cfg` with `rumble=` (0 off, 25 to 200), `lstick=` and `rstick=` (25 to 300); the slug is the menu entry's name without " (Pinedra)", lower case, other characters as `_`. A stick without a line follows the OSD line of the collection's own core text (`pinedra/corepatch`: O[34:32] and O[37:35], with Rumble at O[29:27]).

The game's string keeps its own `J1` and `jn` lines, and the ring passes all 32 bits in position.
So `MISTER_HYBRID_JN`, `mister_joymap.c` (Menu OK / Back, pad families) and `MH_StickDpad()`
work unchanged. L2/R2 as axes, L3/R3, rumble and force feedback come from evdev
(`mister_triggers.c`), as on a hybrid core.

The runtime's SDL "MiSTer gamepad" assumes Pinedra's own `J` order (A, B, X, Y, L, R, Select, Start,
L2, R2, L3, R3). With a game's `J1` in the string, SDL's *game controller* names are therefore
wrong. Its raw joystick buttons are right: button n = bit 4 + n. Games that read the pad through
`MH_ReadInput()` or the raw SDL joystick API (`MisterGamepad.cpp`) are not affected.

### OSD: hybrid status bits to Pinedra option bits

Only `status[63:0]` of Pinedra's option word reaches the ARM, at `0x3100_2010`. Pinedra itself uses
bits 1..24 (the Video page) and 63. The bridge builds the 128-bit hybrid status from that word and
from the pulse word (`0x3100_2018`), using a map. The map is `MISTER_HYBRID_BITMAP`, entries
`h:p[t]`: hybrid bit `h` is Pinedra bit `p`, and `t` marks a pulsed line (R or T), taken from the
pulse word. Each bit of a multi-bit option has its own entry. The default,
`MH_PND_DEFAULT_BITMAP`, holds the framework's lines. `pinedra/hybrid2pinedra.py` always puts them
in these places:

| Hybrid line | Hybrid bits | Pinedra bits | Kind |
|---|---|---|---|
| Reset (`R0`) | 0 | 0 | pulse: the bridge counts it as a reset (the program ends with 44) |
| Stereo Mix | 6:5 | 31:30 | option |
| FPS Counter | 15 | 25 | option |
| Save Diagnostic Report (`T[16]`) | 16 | 26 | pulse (flips hybrid bit 16, as hybrid_host does) |
| Rumble | 109:107 | 29:27 | option |
| a game's own options and triggers (bits 7..14, 24..63, 87..90 with `--keep-midi`) | as in its CONF_STR | 32..62, in string order | option; `T`/`R` lines are pulses (triggers 56..59 flip as on a hybrid core) |

Bits that are not mapped read as 0, which is the first entry of each option. Those are:

- the HUD margins (`MH_HUD_DEFAULT`);
- the CRT page;
- the flicker filter;
- the MT32-pi;
- Music and SoundFont without `--keep-midi`.

**Menu mask:** `MH_SetMenuMask()` bits 0..3 go to the `0x60` "HIDE" word as bits 0..3. The tag is
written last, so the core never takes a half-written word. The string's `H0..H3` / `D0..D3`
prefixes stay as they are. Lines that use the hybrid core's own mask bits 4 and up are left out of
the string.

**What the bridge reports in status word 1:**

- the mode;
- control valid;
- shown and 31 kHz (always 1);
- "the game has the screen";
- a message is shown;
- the synthesizer (0 on the MiSTer, below);
- the overlay handover, which `MH_GameLogo` waits for;
- the reset count.

It reports host version 18.

**Not there in Plan A:**

- `MH_OSDOpen()` is always 0: Pinedra does not pass the menu-open flag. Main still holds pad and
  key input while the OSD is open; only evdev triggers and stick clicks get through.
- There is no reset from the USER button; the OSD's Reset line works.
- There is no MT32-pi.
- `MH_OSDInfo()` cannot use Main's info box: the GL helper shows the text as a toast instead.

## Sound

- **One writer of `/dev/MrAudio`.** While a game has the library's audio on (`MH_AudioEnable(1)`),
  a thread of the bridge writes it. It plays the audio ring at 44.1 kHz with the FM chip (Nuked
  OPL3, `tools/nuked/`), applies Stereo Mix, resamples linearly to 48 kHz, and writes periods of
  512 frames whenever fewer than 3 are queued. `PND_AUDIO_MS` changes the queue length, as for the
  runtime's SDL "mraudio". The thread is named `SDLAudioMH`, so that the Pinedra driver places it
  as it places SDL's audio thread.
- **A game whose own SDL audio writes `/dev/MrAudio`** (the runtime's "mraudio": Turok, Unreal
  Tournament) must not turn the library's audio on beside it. It may:
  - call `MH_PndStereoMix(frames, count)` in its callback, for the OSD's Stereo Mix;
  - set `MISTER_HYBRID_PND_AUDIO=pull` and add `MH_PndAudioPull()`'s 48 kHz frames to its own,
    for FM music. Then the `ahead` timing of FM writes is only as fine as its callback's periods.
- **Stereo Mix** moves None, 25 %, 50 % and 100 % of the way to mono. `L' = L - (L-R)*k`, and the
  same for R, with k = 0, 1/8, 1/4 and 1/2.
- **MIDI:** the synthesizer's C model (`tools/midisynth/`) does its filter math in 128-bit
  integers, which a 32-bit ARM compiler does not have. On the MiSTer there is no synthesizer yet:
  `MH_MidiWanted()` is 0 and a game plays its FM music, as with a hybrid core built without one.
  On a 64-bit PC (the tests) it is there.

## The GL helper (`pinedra/mister_pinedra_gl.c`)

The hybrid core draws some things on its own picture. On Pinedra the program draws them with
OpenGL 1.x, between its frames:

- `MH_PndOverlay(w, h)`, right before each swap, draws:
  - the FPS counter (the OSD's line; `MISTER_HYBRID_FPS=0|1` forces it), in yellow on black at
    the top left;
  - `MH_OSDInfo()`'s text for 2 seconds, in a box in the middle. Texts 14..18 are built in; texts
    24 and up come from `MISTER_HYBRID_INFO`, which the tool writes;
  - a message or list (`MH_ShowMessage`, `MH_ShowList`, `MH_UI_Menu`), on a purple band at the
    bottom.
- `MH_PndDrawScreen(w, h)` draws the purple screen, with the title and the message or list,
  instead of a frame. It is for a program before its first frame.
- `MH_PndOverlayReset()` is for a program that made a new GL context.

The helper uses one texture of 128 x 64: the library's 8x8 font and a block of solid texels. It
draws with a single `glDrawArrays` and saves and restores the GL state: the attribute groups, the
client arrays and the three matrices. No buffer object may be bound when it is called.

Next steps, not done yet:

- the full purple screen in C (`mh_wall`: the MiSTer logo, the dots, the game logo `.mhl` fading
  in), ported from `tools/make_wall.py` and the timings in `hybrid_host.sv`;
- the launcher's first frame, written into framebuffer 0 as pinedrad's `blank_screen` does.

Until then, `MH_GameLogo()` changes nothing on screen for a GL game; the game's own loading
picture shows.

## Diagnostics

`mister_diag.c` runs unchanged. The OSD's "Save Diagnostic Report" line arrives as Pinedra pulse 26
and flips hybrid bit 16, and the report is written to `games/dnk/diagnostics/`. The bridge adds
`game/pinedra.txt` (`MH_DiagAdd`), updated every second, which holds:

- the core's version and identity level;
- the option and pulse words;
- the input events and lost events;
- the sound path;
- the bit map in force;
- for each of the last 60 seconds: fields, Pinedra refreshes, frames rendered by the core
  (`0x08`), frames swapped by the driver (`pnd_gl_get_stats`), DDR wait in ms, scanout underruns,
  and frames that waited for the screen (`0x40`).

The report's screenshot is of the hybrid framebuffer, so it is empty for a GL game. A Pinedra
framebuffer shot, as `pinedra_shot.py` takes one, is a next step.

## A game's configuration string: `pinedra/hybrid2pinedra.py`

```sh
python shared/Hybrid_MiSTer/pinedra/hybrid2pinedra.py games/UnrealTournament/core/SurrealEngine.sv OUT
```

The tool reads the core's `CONF_STR` and writes two files:

- `OUT.txt`, in the format of `pinedra-gpu/fpga/confstr/*.txt`:
  - the core's name;
  - Pinedra's Video page, from the SDK's `sdk.txt`;
  - the game's lines at their new bits;
  - `J1` and `jn`;
  - Pinedra's `V` line, which must equal the core's own version.
- `OUT.env`, with `MISTER_HYBRID_BITMAP`, `MISTER_HYBRID_INFO` and `MISTER_HYBRID_JN` for the
  launch script.

It checks the 1,024-byte ROM, then has Pinedra's `mkconfstr.py` check the string as a compile
would.

**Left out:**

- Aspect ratio and Scale;
- Scandoubler Fx;
- HDMI Only;
- the CRT Options page, the flicker filter and the HUD margins;
- the MT32-pi lines;
- the `I` line;
- every line behind hybrid mask bits 4 and up;
- Music and SoundFont, unless `--keep-midi` is given.

The game's pages are renumbered from P2, since P1 is Pinedra's Video page.

**Options:**

- `--drop-page N` leaves out the game's page N.
- `--drop REGEX` leaves out every line that matches.
- `--sdk` points at Pinedra's `sdk.txt`. `PINEDRA_GPU` names the checkout; the default is
  `C:\Users\WindyCityJess\Home\Claude\cores\pinedra-gpu`.

Results, 2026-12-07:

- **Unreal Tournament: 934 of 1,024 bytes**, in `pinedra/examples/UnrealTournament.txt` and
  `.env`. `mkconfstr.py` accepts it. All of its lines are framework lines, so the default map
  applies.
- **Turok: 1,319 bytes with its cheat page, which does not fit.** Without the page
  (`--drop-page 2`) it is 937 bytes. The cheats need Plan B (a 2 KB string ROM) or the game's own
  menu.

To make the game's core (on a PC with a finished Pinedra compile; Quartus is not run here):

1. Copy `OUT.txt` to `pinedra-gpu/fpga/confstr/<game>.txt`.
2. Run `fpga/own/build.sh confstr <game>.txt`, which runs `quartus_cdb --update_mif` and then
   `quartus_asm`.

## Testing

### On the PC

```sh
bash shared/Hybrid_MiSTer/pinedra/build_probe.sh [out dir]   # in WSL
```

The script:

1. builds `pnd_probe` and `pnd_probe_hybrid` for ARM;
2. compiles `hps/` as a hybrid build;
3. builds and runs `pinedra/guard_test.c` twice, against a file that stands for Pinedra's control
   block (`MISTER_HYBRID_PND_MEM`).

The hybrid build of the test checks that `MH_Open()` refuses and that nothing in the block is
written. The Pinedra build checks these:

- the reset (exit 44);
- the core's version;
- the field counter;
- both pads, the sticks, keys (E0 too) and the mouse;
- the default bit map: FPS, Stereo Mix, Rumble and the diagnostic trigger;
- that Pinedra's Video-page bits do not leak into the hybrid status;
- `MH_SetMenuMask` writing the `0x60` HIDE word;
- `MH_AudioWrite` at 48 kHz, with and without Stereo Mix;
- an FM note;
- that nothing else in the control block is written.

Expected output: `passed: 0 failures` twice.

### On the MiSTer (WindyCityJess runs these)

You need the Pinedra SDK release's `core/Pinedra SDK.rbf` and its `lib/`, which holds the real
driver `libGL.so.1` (the dev bundle's is only a link stub). Pinedra Collection's
`/media/fat/pinedra/lib` works too. The SDK core is named "Pinedra SDK", and neither pinedrad nor a
port's launcher starts anything for that name, so the probe can be run by hand.

1. Copy `out/pnd_probe` and `out/pnd_probe_hybrid` to `/media/fat/pinedra_probe/`, with the SDK's
   `lib/` as `/media/fat/pinedra_probe/lib/`.
2. Load the core (check that `/tmp/CORENAME` says `MENU` first):

   ```sh
   echo "load_core /media/fat/<where it is>/Pinedra SDK.rbf" > /dev/MiSTer_cmd
   ```

   Wait until `cat /tmp/CORENAME` says `Pinedra SDK`.
3. **The guard:**

   ```sh
   cd /media/fat/pinedra_probe; LD_LIBRARY_PATH=$PWD/lib ./pnd_probe_hybrid
   ```

   Success: `mister: the Pinedra GPU core is loaded, not a hybrid core: running headless`, then
   `probe: MH_Open() failed ...`, exit 1, and the screen untouched.
4. **The bridge.** The SDK's string has none of our lines. This map ties two of Pinedra's
   harmless Video-page lines to ours, so the OSD can test them:

   ```sh
   LD_LIBRARY_PATH=$PWD/lib MISTER_HYBRID_BITMAP="0:5t,15:7,16:26t,107:27,108:28,109:29,5:30,6:31" ./pnd_probe 120
   ```

   Here Video > "Aspect ratio: Full screen" (bit 7) is the FPS Counter, and Video > "15 kHz
   refresh" going to 50 Hz (bit 5 rising) is the Reset.

   Success:
   - `probe: MH_Open() on the bridge: yes, core 1.6.x (identity level 19 or 20), host version 18`.
   - A beep for one second at the start, through `/dev/MrAudio`.
   - A purple screen with a turning triangle, a purple band with the probe's message for 4 seconds,
     and the box "Diagnostic report saved..." for 2 seconds.
   - Twice a second a line `probe: field F (+59..61/s) joy0 ... | pnd refresh R opt ... events E`.
     The field rate is about 60, and the events count up as you press.
   - Pad presses change `joy0`: 1/2/4/8 for the d-pad, then 10, 20, ... in the SDK string's `J`
     order: A, B, X, Y, L, R, Select, Start, L2, R2, L3, R3. Sticks change `L(x,y)` and `R(x,y)`.
     The triggers show in `L2`/`R2` (evdev) and the stick clicks in `L3`/`R3`.
   - Holding A plays a 440 Hz tone, B plays an organ note of the FM chip, and X rumbles.
   - OSD > Video > Aspect ratio > Full screen prints `probe: OSD ... (FPS 1 ...)`, and the FPS
     counter appears top left at about 60.
   - OSD > Video > 15 kHz refresh > 50 Hz ends the probe with `mister: the game was reset` and exit
     status 44. Set it back to 60 Hz afterwards.
   - Start + Select held for 2 seconds, or Escape, ends it with `probe: done`.
5. Back to the menu: `echo "load_core /media/fat/menu.rbf" > /dev/MiSTer_cmd`.

`MISTER_HYBRID_PND_LOG=1` logs every input event and every OSD word change.

## Open

- **MIDI on the ARM:** the synthesizer's C model needs a 32-bit path instead of its `__int128`
  filter. Its 128 voices are too many for a Cortex-A9 anyway, so it needs a voice cap, or
  Timidity/TinySoundFont instead.
- **The launcher:** `danik_hybrid_ports.sh` should start only `MISTER_PINEDRA` builds on a Pinedra
  RBF, and handle 75 (core gone), 0 (menu) and 44 (restart). That is not changed here; the guard in
  `MH_Open()` keeps old builds from writing.
- **The purple screen in C** (`mh_wall`) and the first frame written by the launcher.
- **A Pinedra screenshot** for the report.
- **Plan B** (a core fork), only if wanted: a 2 KB string ROM (Turok's cheats), the OSD-open flag
  and the USER button as status bits 62/61, and the info box through `0x36`.
- **Integration:** Unreal Tournament's Pinedra build (`MISTER_PINEDRA` in its CMakeLists) does not
  link the library yet (`mister_port_pinedra.c`). Turok's `tools/build_pinedra.sh` links it with
  `PINEDRA_MH=1`.

This library was developed with the assistance of AI.

## On the SS1 (2026-12-08)

Pinedra Collection 20261207c installed (core 1.6.2, identity level 20). The probes ran on Pinedra Collection's core
loaded under a set name its daemon does not know (a `.mgl` with `<rbf>pinedra/config/Pinedra Collection</rbf>` and
`<setname same_dir="1">p_HybridProbe</setname>`), so pinedrad started nothing, with Pinedra Collection's `lib/`:

- `pnd_probe_hybrid`: "the Pinedra GPU core is loaded, not a hybrid core: running headless", `MH_Open()` refused,
  exit 1, as it must.
- `pnd_probe` on the bridge: core 1.6.2 (identity level 20), host version 18; GL 1.4 Pinedra 0.5.74; the FM chip; the
  message box and "Diagnostic report saved" on the core's overlay; sound to `/dev/MrAudio` at 48 kHz; the field
  counter at 58-62 a second over 30 s. Pad input was not exercised (nobody at the pad).
- MiSTer's own screenshot command saves noise on Pinedra's core (its scaler keeps no buffer); use
  `/media/fat/pinedra/pinedra_shot.py - out.png` instead.

## Pinedra Collection on the SS1 (2026-12-09)

- **Game data:** `tools/pinedra_link_data.sh` links the hybrid sets' data files into `/media/fat/games/pinedra/`
  (symbolic links: MiSTer's exFAT driver takes them; the game folders stay real, so each Pinedra game keeps its own
  settings and saves). Quake III Arena + Team Arena (WindyCityJess's copy) and the freeware Cave Story (cavestory.org's
  `cavestoryen.zip`, Pinedra's own address) were copied in. 17 of 22 games ready; each started from
  `_Other/_Pinedra Collection` and was seen running (attract demos, Cave Story's New game, Quake III's intro).
  Not installed: Tomb Raider (needs the PC data), Marvel vs. Capcom 2 and Capcom vs. SNK 2 (NAOMI/Dreamcast images),
  GLExcess and Super Geometry Dust (skipped by WindyCityJess).
- **MIDI music:** Pinedra's Doom, Heretic, Hexen and Duke Nukem 3D play MIDI through SDL2_mixer's Timidity with
  FreePats (72 of 128 instruments) until EAWPats is there; `pinedra_engine.py instruments` fetched EAWPats 12
  (32 MB, Gentoo mirror) and settings.sh now picks `timidity/eawpats.cfg`.
- **Clock:** Collection's Processor clock (all.cfg `cpu_mhz`) applies to its own games only; ours ask with
  `PND_CPU_MHZ`. 1200 MHz crashed a game and Main_MiSTer on this board; 1000 MHz is stable (WindyCityJess set Collection to
  1000 too).
