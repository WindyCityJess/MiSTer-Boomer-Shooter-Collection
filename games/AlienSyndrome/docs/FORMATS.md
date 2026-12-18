# Alien Syndrome (PS2) file formats

Worked out from the *Sega Classics Collection* (USA) disc. Everything is little endian unless noted.

## Disc layout

`AS/AS.ELF` is the program (MIPS R5900, no symbols). `AS/MOD` holds PS2 drivers. The game data is under
`AS/DATA/AS`:

| Folder | Files |
|---|---|
| `STAGE` | `STAGE00-05.FBC` (stages), `BSTAGE00-06.FBC` (boss rooms) |
| `ENM` | `ZAKOST00-05.FBC` (regular enemies per stage), `BOSSST00-06.FBC` (bosses) |
| `PLAYER` | `PLAYERS.FBC` (both players, options, weapons) |
| `RDEMO` | stage intro / outro / boss demos |
| `OP`, `TITLE`, `TEX`, `MC` | opening, title, shared textures, memory card icon |
| `UI`, `FONT`, `STFROLL` | plain `.TXD` texture dictionaries |
| `SOUND` | `SE_BANK1-3.FBC` (sound effects), `BGM/ST` and `BGM/MO` (music as 48 kHz 16-bit PCM `.WAV`, stereo and mono) |

## `.FBC` container

```
+0   u16 0x000A, u16 0x0006, u16 0, u16 count
+8   u32 offset of table A (data)
+12  u32 offset of table B (sizes)
+16  u32 offset of table C (names)
```

Each table is `count` u32 values, and each value is an offset **from the start of its own table**:
A points at the entry's data, B at a u32 holding its size, C at its file name (C string). A value of 0 in
table A is an empty slot. Everything is padded to 16 bytes with ASCII `'0'`. An entry named `*.fbc` is another
container. Tool: `build-tools/fbc_list.py`.

## RenderWare streams

All other entries are RenderWare 3.6 binary streams (library stamp `0x1803FFFF`; splines `0x1400FFFF`), stored in
the platform-independent form except for textures:

| Extension | Top-level chunks |
|---|---|
| `.rp2` | a stream with several chunks: usually a texture dictionary, sometimes followed by a UV animation dictionary and a chunk group holding a World (stage geometry) or clumps |
| `.dff` | Clump: frame list with HAnim bone IDs, one geometry (positions, normals, prelit colors, one UV set), skin plugin |
| `.anm` | HAnim animation |
| `.spl` | Spline (the `Path.fbc` entries of a stage) |
| `.bsp` | World |
| `.uva`, `.dma` | UV animation dictionary, delta morph animation |

Stage geometry: `MapModel.fbc/as_mapNN.rp2` holds a World split by plane sections into atomic sections (about
6,300 triangles for stage 0). World triangles are `u16 a, b, c, material`. Geometry triangles are
`u16 b, a, material, c`. `as_mapNNcoli.rp2` and `as_mapNNcoli2.rp2` are separate, much simpler worlds used for
collision, each with RenderWare collision plugin data.

Vertex colors use the PS2 convention where 128 is full brightness.

### PS2 native textures

`TextureNative`: Struct (`"PS2\0"`, filter flags), name, mask name, Struct { Struct header (64 bytes), Struct data }.
Header: `u32 width, height, depth, format; u64 tex0, tex1, miptbp1, miptbp2; u32 texelSize, paletteSize, gpuSize, sky`.

Formats found (528 textures): 8-bit paletted `0x22504` (401), 32-bit `0x20504` (65), 4-bit paletted `0x24504` (59),
32-bit without headers `0x00504` (2), 8-bit without headers `0x12504` (1). No mip levels.

With format bit `0x20000`, the texels and the palette are each preceded by an `0x50`-byte GIF packet header, and
paletted texels are stored in the order the game uploads them to the Graphics Synthesizer:

- 8-bit: uploaded as a 32-bit image of (w/2 x h/2), read back as PSMT8;
- 4-bit: uploaded as a 16-bit image of (w/2 x h/2), read back as PSMT4.

`rwps2.py` decodes them by replaying that upload into a model of GS memory. 8-bit palettes also need the usual
CSM1 reorder (swap entries 8-15 with 16-23 in every block of 32). Alpha 128 is opaque.

## Sound effects

`.vag`: Sony ADPCM with a 48-byte big-endian `VAGp` header, mono, 48 kHz. 135 files, 109 seconds in total.
Tool: `build-tools/vag2wav.py`.

## Not in the data files

No enemy placement, AI or stage script files were found. That logic is in `AS.ELF`.

---

Part of the [MiSTer Boomer Shooter Collection](../../../README.md).

This project was developed with the assistance of AI.
