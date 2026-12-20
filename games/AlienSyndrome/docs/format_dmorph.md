# Delta-morph data (RenderWare RpDMorph) in Alien Syndrome

How the shape changes of some models are stored, read from the files' bytes and checked by playing them in the
port (the second boss's eyelid shuts and opens with it). The reader is `build-tools/rwchar.py` (`read_dmorph`,
`read_dma`); the port applies it in `pinedra/as_view.c` (`model_morph`, `morph_at`).

## Which models have it

| Model | Use | Animation (`.dma`) |
|---|---|---|
| `boss00.dff` (first boss) | a steady pulse | 0 -> 1 in 0.6667 s, 1 -> 0 in 0.6667 s, loop |
| `Tslime.dff` (first boss's flying blob) | the blob rises into the walker's shape when it hatches | 0 -> 1 in 0.6667 s, once (cut at 90 %) |
| `Gslime.dff` (first boss's ring slime) | never switched on by the game | 0 -> 1 -> 0, 0.3333 s each |
| `boss01Aa.dff` (second boss, base) | pulse | 0 -> 1 -> 0, 0.6667 s each, loop |
| `boss01Ab.dff` (second boss, head) | swells once per mortar shot | 0 -> 1 -> 0, 1.25 s each, once |
| `boss01Ae.dff` (second boss, eyelid) | weight 1 = shut, 0 = open | 1 -> 0 in 0.625 s, 0 -> 1 in 0.625 s |
| `enm01Gen.dff` (stage 2 nest) | pulse | 0 -> 0.75 -> 0, 1.25 s each, loop |
| `boss05B.dff` (stage 6 boss, back cover) | a heartbeat | six frames, 4 s per loop |
| `boss06D.dff` (last boss, face) | its expression | four frames, 5.33 s per loop |

The game steps a morph animation by 1/48 s per 1/60 s frame (speed 0.5 at 24 per second), the eyelid by 1/24 s.

## The target: chunk `0x122` (DMorphPLG) in a geometry's extension

All values little endian. The geometry itself is an ordinary (not native) RenderWare geometry; the vertex
numbers below are its vertex numbers.

```
u32 targets                       1 in every file of this game
per target:
  u32 name length                 with the closing 0
  char name[length]               "body2", "Gslim1", "pSphere4", ...
  u32 flags                       0x02 positions, 0x10 normals (0x12 in every file here)
  u32 lock flags                  6
  u32 code bytes
  u32 changed vertices            n
  u8  codes[code bytes]           run-length list over all vertices in order: low 7 bits = how many vertices,
                                  top bit set = these vertices are changed (have deltas), clear = they are not
  f32 position deltas[n][3]       added to the vertex, times the weight
  f32 normal deltas[n][3]         (flag 0x10)
  f32 bounding sphere[4]          x, y, z, radius
```

Worked example, `Gslime.dff`: 208 vertices, name "Gslim1", 31 code bytes `84 07 83 02 84 02 ...` = 4 changed, 7
unchanged, 3 changed, 2 unchanged, ..., 70 changed vertices in all; then 70 x 12 bytes of position deltas, 70 x
12 of normal deltas and the sphere: 4 + 4 + 7 + 16 + 31 + 1680 + 16 = 1758 bytes, the size of the chunk.
`boss06D.dff`: 346 vertices, codes `ff ff dc` (127 + 127 + 92, all changed), 8353 bytes.

The port keeps the position deltas only (it does not light by normals).

## The animation: chunk `0x1E` (DeltaMorphAnim), the `.dma` files

```
chunk 0x1E { chunk 0x01 Struct {
  u32 0x100        version
  u32 0            flags
  u32 targets      1
  u32 frames       over all targets
  per target: u32 frame count, then per frame { f32 start weight, f32 end weight, f32 seconds,
                                                f32 1 / seconds, u32 next frame }
} }
```

The weight runs from the start to the end value over the frame's time, then the animation goes to the frame
named "next"; an animation played once stops when "next" would go back.

## In the port's model files

`rwchar.py pack` appends to a model file (after the animations) `"MRPH"`, u32 changed vertices, u32 frames, then
per vertex { u32 vertex, f32 delta[3] }, then per frame { f32 start, f32 end, f32 seconds, u32 next }. The
`.dma` is taken from the `Dma.fbc` folder beside the model's `Model.fbc`.

Part of the [MiSTer Boomer Shooter Collection](../../../README.md).
This project was developed with the assistance of AI.
