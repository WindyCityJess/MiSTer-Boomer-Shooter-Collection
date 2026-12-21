# How the Pinedra GPU reclaims memory

An investigation of 2026-12-20 into "garbage collection" in the Pinedra GPU runtime: how the OpenGL 1.x driver
(`libGL.so.1`) and the FPGA core reclaim and reuse memory while a game runs, what it costs, and where it could do
better. Source: Pinedra's LGPL-3.0 tree, driver 0.5.82 (`cores/pinedra/pinedra-gpu-main`, read only; nothing
decompiled). Paths below are relative to that tree. Nothing installed on the SS1 was changed; the ideas at the end
need WindyCityJess's approval before anyone builds them.

## Summary

There is no garbage collector, and the design needs none. Every resource has one of three lifetimes:

| Lifetime | What | How it is reclaimed |
|---|---|---|
| One frame | the core's bin heap (records, tile lists, state snapshots), the vertex buffers, the command ring, the driver thread's call queue | arenas and rings that are reset or wrapped as a whole; a fence says when the GPU is through with one |
| Until the program changes it | textures in the core's memory | an explicit free-list allocator with deferred frees: a freed block goes on a "later" list with a fence and returns to the free list once that fence has passed |
| Until the program changes it | the CPU copies of textures, display lists, VBO stores | `malloc` / `free`; texture levels are released after upload where the core's image holds them exactly and read back if needed |

Scratch arrays on the hot paths grow and are never freed (high-water mark), so a running game makes almost no
`malloc` calls per draw. The costs are in the texture heap: copy-on-write uploads, full-image copies for small
sub-image updates, no compaction, eviction of only one kind of texture, and a stall or an untextured draw when the
heap fills.

## 1. The core's memory map

`doc/CORE.md` section 5, `driver/src/dev.h:18-39`. The core owns 0x3000_0000-0x3FFF_FFFF of the DDR3 it shares with
the ARM:

| Region | Size | Reclaimed by |
|---|---|---|
| framebuffers 0-3 | 8 MB each | rotated per swap (`gl_draw.c` swap, `g->fb_n`) |
| control block, fences | 64 KB | fixed |
| command ring | 1 MB (256 K words) | a ring: the driver waits for room (`dev.c:779` `ring_free`) |
| vertex buffers | 3 x 8 MB | one per frame in flight, `frame % 3`; reused after the fence of the frame that used it (`gl_draw.c:1546-1556`) |
| bin heap | 128 MB below the window from identity level 14 (`PND_BIN_MB` 16-192), else 16-32 MB at 0x3400_0000 | two halves, frames take them in turn; the core bump-allocates records down from the half's end and chunks up from 0x104000 and starts the half empty at each frame (`doc/CORE.md` "Bin heap layout", lines 316-340) |
| texture heap | 168 MB at 0x3500_0000 (184 MB from 0x3400_0000 when the bin heap lies below the window) | the driver's allocator, section 2 |

**The core does no reclamation of its own.** Its only allocator is the binner's bump pointer inside a bin-heap half.
A frame whose records or chunks do not fit loses them: the overflow flag is set and the rest of the frame is not
drawn (`doc/CORE.md:336`, `gl_draw.c:1527-1538` reports it once). The 4,096 state snapshots per frame
(`dev.h:37` `PND_SNAPSHOTS`) are the first 1 MB of each half: 256 bytes each, written whenever a draw follows a
state change (`doc/CORE.md` section 4), indices restart every frame. The driver only counts them
(`gl_draw.c:255, 319`, `gl_state.c:1765`) and warns past 4,096 (`gl_draw.c:1498-1503`); there is nothing to free.

## 2. Textures

### 2.1 The texture heap (core memory)

`driver/src/gl_tex.c:20-114`.

- **Allocator:** a sorted array of free blocks (`free_list`), first fit, 64-byte granularity (`heap_alloc`, :79).
  Freeing coalesces with both neighbors (`heap_insert`, :27). Insertion is a linear scan plus `memmove`.
- **Copy-on-write:** every upload goes to a *new* block, never over the old image, because a frame still in flight
  may be reading it (file header, :1-7; `image_adopt`, :2691; `upload_sub`, :2470; `rows_adopt`, :1556).
- **Deferred frees:** the old block goes to `later[]` with a release fence, `used_in_frame + 1` (`tex_release_fence`,
  :113): the fence value written at the end of the last frame that bound the texture (`gl_draw.c:1507-1508`;
  `used_in_frame` is set at every bind, `gl_tex.c:3004, 3034`). `glDeleteTextures` does the same (`tex_delete`, :354).
- **Collection:** once per swap, after the driver has waited for the core to be at most `ahead` frames behind
  (`gl_draw.c:1555-1557`), `tex_frame_end` (:220) reads the fence and moves every block whose fence has passed from
  `later[]` back to the free list (`heap_collect`, :55). Retirement is therefore exact and safe: two to three frames
  after the last use.
- **When the heap is full:** `heap_alloc` waits for the oldest pending fence (`dev_fence_wait`, counted in
  `tex_heap_waits`) and collects again, up to 64 times (:93-109). If the oldest block is held by the frame being
  built, it gives up at once (:102-105). Then `tex_evict` (:206) returns the blocks of textures that were uploaded
  ahead and never drawn (`eager`, see below) and the allocation is tried once more. If that fails too, the upload
  fails: `pinedra: texture heap exhausted (N bytes)` (:2487, :2654), and `bind_for_draw` draws the primitive
  **without the texture** (:3022-3023, `continue`).
- **No compaction, no LRU.** Nothing ever moves a live block, and nothing evicts a texture that has been drawn. Only
  "eager" textures can be evicted: non-power-of-two textures defined since the last swap and uploaded at the swap
  while the heap has 48 MB free (`EAGER_FREE`, :179; `tex_upload_new`, :182), so that a level's loading pays for
  their resampling instead of the first frame that shows them.
- **Paletted textures** keep up to 8 images made with other palettes (`PAL_VARS`, :129; `pal_apply`, :1071), the
  oldest freed first. A texture drawn with many palettes can take up to 8 times its size in the heap.

### 2.2 The CPU side

- Texture objects: a 1,024-bucket hash of `calloc`ed `gltex` (`tex_get`, :287).
- Levels are `malloc`ed RGBA. After an upload they are **released** where the image holds them exactly: a
  power-of-two texture in a droppable format (RGBA8888, L8, A8, LA88) that nothing changed after upload (`upload`,
  :2978-2984; comment: Jedi Academy's 720 textures held 188 MB of ARM memory before). A power-of-two level 0 without
  mipmaps goes straight into the core's memory and never stays on the CPU (`tex_image_direct`, :1286).
- **What stays on the CPU:** non-power-of-two textures (their levels are resampled or padded at upload and kept so
  `tex_evict` can drop the block), textures changed by `glTexSubImage2D` (`keep = 1`: :1378, :1711; their encoded
  image `t->img` is kept too, for `upload_sub`), paletted textures' indices, and everything with
  `PND_KEEP_TEXTURES=1`.
- **Read-back:** a released texture that later changes is decoded back from the core's memory through the uncached
  window (`restore`, :2167; slow, once per texture) and kept from then on.
- `tex_destroy_all` frees everything at context end (:144), which matters because SDL reloads the library for every
  renderer (comment at :140-143).

### 2.3 Sub-images and streamed textures

- `glTexSubImage2D` updates the CPU level, marks a dirty rectangle per level (`sub_mark`), re-encodes only that
  rectangle into the kept image (`upload_sub`, :2470-2481), then allocates a **new block for the whole image and
  copies all of it** (:2482-2491). A 16 x 16 change to a 512 x 512 RGBA lightmap page writes 1 MB.
- Whole-picture streams (video, emulators): a 32-bit RGBA/BGRA picture that replaces the whole level goes into the
  "rows" layout (`rows_upload`, :1576), and with the driver thread the application's thread stores it straight into a
  block the driver offered ahead (`stage_offer` / `tex_stage_take`, :1516-1551), so the picture is copied once. Each
  frame still takes a new block; with `ahead` = 2 a streamed texture holds about three to four blocks at a time.

## 3. Per-frame resources

| Resource | Where | Lifetime and reuse |
|---|---|---|
| command words of a frame | `g->cw`, `gl_draw.c:56` `cw_push` | grows by doubling, never shrinks; emptied at each submit |
| vertex data | written straight into the frame's 8 MB vertex buffer (`g->vout_direct`, `gl_fast.c:2014` `room`) | rotated per frame; a frame that outgrows 8 MB borrows the other two after waiting for the frames before (`vring_borrow`, `gl_draw.c:500-508`), past 24 MB draws are dropped (`vring_drop`) |
| batch staging when the buffer is full | `g->pending`, `g->pidx` | grow-only (`gl_fast.c:2003-2032`) |
| fast-path vertices, ordered translucency's sort arrays, scissor lists | `fvs`, `so_*`, `gl_order.c` `kmin_` ... | static grow-only arrays (`gl_fast.c:649, 2779-2787`; `gl_order.c:128-129, 543-553`) |
| vertex cache of `glDrawElements` | `vc`, 65,536 entries, `gl_fast.c:3296` | allocated once |
| fog tables | `fog_tabs[64]`, `gl_fast.c:361-368` | a fixed LRU of 64 tables (1 KB each); `PND_STATS=N` reports tables made |
| state snapshots | the core's bin heap | counted only (section 1) |
| client arrays (threaded) | copied into the driver thread's 16 MB queue at the draw (`doc/DRIVER_THREAD.md`, "The calls") | a ring: freed as the driver thread passes them |

**`malloc` on hot paths.** The fast path (most draws in the games measured) allocates nothing per draw. The exact
path does: `draw_primitives` allocates its triangle list per call (`gl_draw.c:2868`) and `glEnd` a pointer array
per `glBegin`/`glEnd` pair (`gl_state.c:2318`); lines and polygon modes allocate segment lists
(`gl_draw.c:2779, 2844`). A program on the exact path for many draws (`PND_FAST=0`, wide or stippled lines,
`glPolygonMode`) pays one or two small `malloc`/`free` pairs per draw. Uploads allocate temporaries freely (mipmap
generation, padding and resampling, `gl_tex.c:2230-2465`; decode buffers), which is fine at load time and a cost for
textures changed every frame.

## 4. The driver thread and the copy thread

- The game's thread records calls and copies the memory they point to into a 16 MB ring (`thread.c:43`,
  `Q_BYTES`); the driver thread executes them. Ring memory is reclaimed implicitly when the reader's tail passes it.
- Payloads above `QBIG` (4 MB, `thread.c:44`) go into separate blocks, kept in three slots for reuse
  (`big_get` / `big_put`, `thread.c:170-212`) so that glibc does not `mmap` and zero a new block each frame.
  **Note:** blocks are kept only up to `BIG_KEEP` = 4 MB (`thread.c:177`), and only payloads above 4 MB take this
  path, so the slots are reused only by payloads of exactly about 4 MB (a 1024 x 1024 RGBA picture). The comment's
  case (640 x 480 = 1.2 MB a frame) now goes through the ring itself, which is better; a 2048 x 2048 picture (16 MB)
  is `malloc`ed and freed each time. Harmless, but the comment is out of date.
- With write-combining (`PND_WC`, the default) the driver thread stores into the core's memory itself
  (`dev_direct`); otherwise `dev_write` queues data in 256 KB-chunk records for the copy thread
  (`dev.c:53, 766-777`). Neither is reclamation work; the copies that look like it are the full-image copy of
  `upload_sub` (2.3) and `restore`'s read-back (2.2).

## 5. Statistics and switches that report memory

| Switch | What it reports |
|---|---|
| `PND_STATS=N` | every N frames: frame time, CPU, the driver thread, at most N state snapshots, "T textures, X MB on the CPU, Y MB in the core's memory" (`glue.c:518-522`, `tex_memory` at `gl_tex.c:332`), depth layers, fog tables made |
| `PND_STATS=1` (or any value starting with `1`) | at the context's end also: texture heap high-water mark ("texture heap up to X MB") and "waits for room" (`glue.c:841-866`). **Quirk:** the test is `st[0] == '1'`, so `PND_STATS=30` never prints it and `PND_STATS=100` does |
| `PND_TEXDUMP=PREFIX` | with `PND_STATS=N`: one line per texture per statistics line (`tex_dump`, `gl_tex.c:315`): size, levels kept, format, CPU bytes, image bytes, core bytes, palette variants, keep/eager/dropped, last frame used |
| `PND_TEX_CHECK=1` | emulated device only: checks that no bound texture block changed before its frame ended (`gl_draw.c:541-570`): tests the deferred frees |
| `PND_KEEP_TEXTURES=1` | keep every level on the CPU (comparisons) |
| `PND_ROWS_DIRECT=0` | no offered blocks for streamed pictures |
| `PND_BIN_MB=N` | the bin heap's size (16-192 MB from level 14) |
| `PND_PROF=FILE` | sampling profiler (`prof.c`), `driver/tools/profsym.py` needs an unstripped `libGL.so.1` |
| `PND_FRAMELOG=FILE` | a CSV line a frame (times only) |
| `pnd_gl_get_stats()` | `tex_uploads`, `tex_upload_bytes`, `tex_heap_top`, `tex_heap_waits`, `vtx_borrows`, `vtx_dropped`, `bin_overflow` (`driver/include/pinedra_gl.h:73-81`); the upload counters are printed nowhere |

## 6. Measurements

**Ion Fury (Pinedra), E1L1 from the start, no input, 150 s** (2026-12-20, SS1, installed runtime unchanged,
`PND_STATS=300 PND_TEXDUMP=...`; test script `pinedra_gc/fury_gc.sh` in the session's scratchpad):

| Frames | Textures | CPU (texture copies) | Core's texture heap | Most state snapshots a frame |
|---|---|---|---|---|
| 1800-2099 (menus, intro) | 85 | 21.4 MB | 40.5 MB | 6 |
| 2100-2399 (level loads) | 1,569 | 77.3 MB | 93.1 MB | 2,516 |
| 2400-2699 (E1L1 opening view) | 1,669 | 81.1 MB | 104.4 MB | 2,232 |

At 150 s the ARM had **67 MB available** (`free -m`: 491 total, 15 free, 203 cache) and the game's resident size was
229 MB, so the driver's CPU texture copies were about a third of the game's memory. No "texture heap exhausted",
no bin heap overflow, no vertex-buffer drops; the heap at 104 MB of 184 MB. The texture dump at frame 2700 by state:

| State (`tex_dump`) | Textures | CPU | Core |
|---|---|---|---|
| drawn, power of two, level released after upload (`dropped`) | 559 | 0 | 42.7 MB |
| drawn, not a power of two (levels kept for eviction) | 138 | 11.1 MB | 18.0 MB |
| **never drawn**, power of two, level 0 waiting on the CPU, nothing in the core | **668** | **50.4 MB** | 0 |
| **never drawn**, not a power of two, uploaded ahead at a swap (`eager`) | 302 | 19.6 MB | 43.6 MB |

So **972 of 1,669 textures were never drawn** (the game loads the level's art ahead): they hold 70 MB of the ARM's
memory and 43.6 MB of the core's. The 668 power-of-two ones did not take the direct path into the core
(`tex_image_direct`, 2.2), which needs a filter without mipmaps at `glTexImage2D` time: GL's default minification
filter is `NEAREST_MIPMAP_LINEAR` (`gl_tex.c:297`), and the drawn ones of the same kind end with one level, so the
game (its GL1 layer) evidently sets the filter after `glTexImage2D`. Their RGBA level 0 then waits on the CPU for a
first draw that may never come.

**Half-Life engine (Gunman Chronicles, earlier session logs, `PND_STATS=60`):** 876 textures, 47.0 MB on the CPU
and 22.1 MB in the core's memory, constant over 3,000 frames (no leak); the menu 176 textures, 9.8 / 18.1 MB. Here
the CPU copies are twice the core's: lightmaps and other textures changed by sub-images keep their levels and their
encoded image (2.2, 2.3).

Not measured: the cost of `upload_sub`'s full-image copies per frame (no counter is printed; `tex_upload_bytes`
would show it) and fragmentation (the end-of-run high-water mark prints only with a `PND_STATS` value starting with
1, and the game is ended by the core switch, not a context close). The profiler was not used: no unstripped
`libGL.so.1` of the installed build was at hand for `profsym.py`.

## 7. Improvement ideas, ranked by expected payoff

All of these are changes to Pinedra's driver (upstream code, LGPL-3.0); none was made. Each needs WindyCityJess's
approval, and whether to carry a local patch or propose it upstream is a separate decision.

1. **Release the CPU levels of power-of-two textures that are defined but not drawn.** Payoff: up to about 50 MB of
   the ARM's memory in Ion Fury (the scarcest memory on the SS1: 67 MB available), and the same in any game that
   preloads art and sets filters after `glTexImage2D`. Two ways:
   (a) At the swap, upload them like the non-power-of-two `eager` ones (`tex_upload_new`, `gl_tex.c:182`, skips
   powers of two at :192-193), with the filter as it is by then; `upload` then releases the level (:2978). They must
   no longer be evictable by `tex_evict` as is (it assumes the CPU levels are still there), so eviction would need a
   `restore` (read-back) first, or these textures are simply not evictable. Costs core heap instead (about 50 MB
   here, which fits: 104 + 50 of 184 MB), bounded by `EAGER_FREE`.
   (b) In `tex_image_direct`, accept the default mipmap filter while the texture has never been drawn and decide at
   the first draw: if the filter then wants mipmaps, `restore` the level once and upload normally. No extra core
   memory, a read-back only for textures that really are mipmapped.
   Risk: medium. (a) is the Jedi Outcast case the comment at :174-176 warns about (a heap filled with textures never
   drawn); (b) adds a read-back for mipmapped games that set the filter late. Both are checked with the canonical
   logs (`PND_CANON`) and `PND_TEXDUMP`.

2. **Write sub-image updates in place when no frame in flight reads the block.** `upload_sub` (:2470) allocates a
   new block and copies the whole image for every change, however small. When `tex_release_fence(t)` has passed
   (`dev_fence_read` at or beyond it: the texture was not bound in the frames still on the core), only the dirty
   rectangle's blocks need writing into the existing block. Payoff: lightmap and HUD updates (Half-Life engine,
   Quake family) from a full image (up to 1 MB for 512 x 512 RGBA) to the rows changed, fewer heap blocks in
   flight. The same check could let `rows_adopt` reuse a streamed texture's block. Risk: low to medium; the fence
   logic exists, `PND_TEX_CHECK=1` on the emulated device catches a block changed while bound. Measure first: add
   `tex_upload_bytes` per interval to the statistics line (idea 4) and see how much a frame uploads.

3. **Evict drawn textures by least recent use when the heap is full, instead of drawing untextured.** Today only
   `eager` textures are evictable (:206) and a failed upload draws the primitive without its texture (:3022-3023).
   Textures whose `used_in_frame` is old could give back their block after a `restore` (or keep their levels, as
   the non-power-of-two ones do) and be uploaded again on their next draw. Payoff: correctness in games whose art
   exceeds 184 MB (none measured so far: Ion Fury peaks near 104 MB); a cliff turned into a slowdown. Risk: medium
   (read-backs through the uncached window are slow, `restore`'s comment).

4. **Better memory statistics (cheap, no risk to games).** Add to the `PND_STATS=N` line: free heap bytes, largest
   free block, blocks waiting on fences (`nlater`), `tex_heap_waits`, and upload MB per interval
   (`tex_upload_bytes`, already counted). Fix the end-of-run test `st[0] == '1'` (`glue.c:841`) to `stats_every`
   so `PND_STATS=30` prints the summary too. Payoff: makes ideas 2, 3 and 6 measurable. Risk: none.

5. **Grow-only scratch arrays on the exact path.** `draw_primitives` (`gl_draw.c:2868`), `glEnd` (`gl_state.c:2318`)
   and the line paths (`gl_draw.c:2779, 2844`) `malloc` and `free` per draw, unlike the fast path. Payoff: small,
   only for programs that use the exact path a lot (`glPolygonMode`, stippled or wide lines, `PND_FAST=0`).
   Risk: low.

6. **Compaction.** The driver writes every descriptor, so it could move live blocks (copy, new descriptor, the old
   block freed after the fence) when an allocation fails with enough total free space. Payoff unknown until idea 4
   shows fragmentation; nothing measured suggests it today. Risk: high for its complexity.

7. **Housekeeping.** The free list is a sorted array with linear insertion (:27-53) and `heap_collect` runs per
   swap over all pending blocks: fine at hundreds of blocks, worth a tree only if idea 4 shows thousands. The big
   payload slots (`thread.c:176-212`) only reuse blocks of about 4 MB (`QBIG` and `BIG_KEEP` are both 4 MB) and their
   comment describes the old 1.2 MB case; raise `BIG_KEEP` (for 2048 x 2048 pictures) or drop the slots. Payoff:
   negligible. Risk: low.

**Not worth doing:** a general garbage collector or reference counting. Lifetimes are explicit in GL (delete,
re-upload) and the fence-based deferred free already retires every block exactly when the core is through with it.

## 8. Done: local patch b1221 (2026-12-21)

Ideas 2 and 4 are built as a local patch, installed on the SS1 on 2026-12-21. Jess approved them as a patch the
collection carries; it is not sent upstream. The patch, its build script, checks and measurements are in
`../pinedra/driver-patches/` (README.md). In short:
- The `PND_STATS=N` line now shows the texture heap's free memory, largest block, blocks waiting on fences, upload MB
  (whole images, sub-images copied whole, sub-images in place) and waits for room. The end-of-run summary prints for
  any N.
- `glTexSubImage2D` changes are written in place when no frame in flight reads the texture's block.
  - In Half-Life's c1a2, half of the lightmap updates qualify, at a quarter of the bytes each. The other half are
    textures bound earlier in the same frame, which keep copy-on-write.
  - The game is vsync-bound at 100 fps, so frame time and driver-thread time did not change measurably.
  - Ion Fury makes no sub-image uploads.
- Switches: `PND_SUB_INPLACE=0` turns in-place writes off; `PND_SUB_COW_FILE=PATH` turns them off while PATH exists.
