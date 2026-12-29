# Local patches to the Pinedra driver (libGL.so.1)

Patches the collection carries on Pinedra's OpenGL 1.x driver (pinedra-gpu, LGPL-3.0). Made on driver 0.5.82 (Pinedra
GPU release 20261218), carried to 0.5.83 on 2026-12-21 (below). Background: `../../docs/PINEDRA_GPU_MEMORY.md`.

Offered upstream on 2026-12-22, from the fork WindyCityJess/pinedra-gpu:
- the overread fix as catallo/pinedra-gpu#43 (branch `fix-decode-texel-overread`);
- the statistics as #44 (branch `stats-texture-heap`, without the in-place figures);
- the in-place sub-images as a proposal, issue #45 (a pull request only if the maintainer wants it).

Once a change is merged and released, drop it from the local patch.

## Status: kept as a backup, not installed (2026-12-29)

WindyCityJess's decision on 2026-12-29: the SS1 stays on the official driver. This folder is the backup of the
patches, kept in case they are wanted again after a later update.

- The overread fix (#43) and the statistics (#44, with catallo's counter reset) are in the official driver since
  `driver-v0.5.84` (checked against the tags 0.5.84, 0.5.85 and 0.5.86). Neither is needed from here any more.
- The only part that is still local is the in-place path for `glTexSubImage2D` (issue #45, open). The Quake
  measurement below showed no gain from it, which is why it is not carried further for now.
- `b1221-texture-heap.patch` and `bin/libGL.so.1` are for driver **0.5.83**. Do not put that build over a newer
  driver (`restore_driver.sh` would do just that: use it only on a 0.5.83 install). To apply the in-place part
  again: take the newer release's source, drop the two merged parts from the patch, build with `build_driver.sh`,
  run `tests/host_check.sh` and `tests/pc_checks.sh`, then install.
- On the SS1 (checked 2026-12-29): the official driver of Pinedra Collection `20261225b` is installed (md5
  `a490d3f4…`, put there by the Update All run of 2026-12-25). The restore copy in
  `/media/fat/Scripts/.ss1tool/pinedra_patch` is deleted and update_all_check_first no longer watches the file, so
  the sections below that mention them describe the past.
- The branches in the fork WindyCityJess/pinedra-gpu hold the two merged changes as they were offered.

## Counters reset with each context (2026-12-22)

catallo merged #43 and #44 on 2026-12-22 and added commit 7ef3d59 to #44: the statistics' counters are static, so a
program that closed its context and opened another printed "4294967291 waits for room" (`waits_mark` above
`g->st.tex_heap_waits`, which starts at 0 again). The fix sets them to 0 in `tex_init`. The local patch now does the
same with its own counter names (`up_full`, `up_sub_cow`, `up_sub_inplace`, `n_sub_cow`, `n_sub_inplace`,
`waits_mark`), with catallo's comment. Neither merge is in a release yet (latest `driver-v0.5.83`), so the patch
still carries all three parts and stays on 0.5.83.
- Built with `build_driver.sh` on the `driver-v0.5.83` tag: the release's build `3729349022c30ad96c2933d0ce925988`
  (the SDK's), the patched one `da7655cd039f399218b37de041ad0fdb` (`bin/libGL.so.1`).
- `tests/host_check.sh`: texseq sha1 `0e358afda47844485766e6a2a63510e2dd454ed4`; subcheck 2,387 checks, 0 mismatches
  and no block changed while bound, both ways. `tests/pc_checks.sh` (run inside the `pinedra-arm` image; the
  distro has no gcc): lumrepro 0 / 0 / 0 / 0; subcheck -O2 and ASan/UBSan clean both ways.
- On the SS1 the b1221 build (`b559bb7d…`) is kept as `libGL.so.1.b1222`; `libGL.so.1.b1221` (the 0.5.82 release)
  stays. The restore copy in `.ss1tool/pinedra_patch` is the new build, and ucf watches its md5.
- Installed 22:37 on 2026-12-22. Check: QuakeSpasm `+timedemo demo3`, `PND_VSYNC=0 PND_STATS=60`, 45 s headless
  (3,480 frames): 59 statistics lines, "0 waits for room" in each and in the summary, texture heap 164 MB free, up
  to 26.5 MB used. Log: `/media/fat/logs/libgl_b1222_quake.log` on the SS1.

## After a Pinedra Collection update (2026-12-22)

An update through Update All puts its own `libGL.so.1` back. Two things on the SS1 cover this:
- **Warning.** update_all_check_first watches the file (`ucf.py --watch pinedra/lib/libGL.so.1`). After every Update
  All, it names the file if that run replaced it.
- **Restore.** A copy of the patched build is kept at `/media/fat/Scripts/.ss1tool/pinedra_patch/libGL.so.1`. Its
  `restore_driver.sh` (also in this folder) puts it back and watches the file again. Run it from the MiSTer menu, with
  no Pinedra game running. The update's own library is kept as `libGL.so.1.update`.

If the update brought a driver newer than 0.5.83, rebuild the patch on it with `build_driver.sh` instead of
restoring the old build.

## Driver 0.5.83 (2026-12-21)

- 0.5.83 (tag `driver-v0.5.83`, 2026-12-19) changed the ES2 profile's driver and `splash.c` (a turned splash for
  vertical games). `gl_tex.c`, `gl_int.h` and `glue.c` are byte for byte 0.5.82's, so all three changes are still
  needed, and the patch applies unchanged (also on `main` at 8cadfa3).
- The unpatched rebuild matches the 0.5.83 SDK's `lib/libGL.so.1`, md5 `3729349022c30ad96c2933d0ce925988`.
- The patched build is md5 `b559bb7d6ff9f906aa5626d3af4e6a98` (`bin/libGL.so.1`).
- Checks on 0.5.83 (`tests/host_check.sh`, `tests/pc_checks.sh`):
  - The release still overreads: lumrepro shows 2 / 2 / 0 / 0 reports, at `decode_texel` (gl_tex.c:2066) called from
    `restore`. Patched: 0 / 0 / 0 / 0.
  - texseq's sha1 is still `0e358afda47844485766e6a2a63510e2dd454ed4`.
  - subcheck: 2,387 checks with 0 mismatches both ways, and no block changed while bound. Under ASan/UBSan it is
    clean (521 checks).
- Installed on the SS1 at 23:07 on 2026-12-21. Quake's attract demo ran at 60 fps with clean lightmaps, and
  NAM, WWII GI, Duke Plus and Duke in D.C. were in play.
  - `libGL.so.1.b1221` (the 0.5.82 release, `75fd67af…`) is still the backup.
  - The SS1's `/media/fat/pinedra/VERSION` still says driver 0.5.82: it is the Pinedra Collection updater's file,
    left alone.

| Patch | What |
|---|---|
| `b1221-texture-heap.patch` | The texture heap's statistics in `PND_STATS=N`'s line, `glTexSubImage2D` updates written in place, and a one-byte overread in `decode_texel` fixed |

## b1221-texture-heap.patch (2026-12-21)

**Statistics.** Each `PND_STATS=N` line gets, after "N textures, X MB on the CPU, Y MB in the core's memory":

    ; texture heap 122.6 MB free (largest block 122.6 MB, 1 free blocks), 0 blocks (0.0 MB) waiting for frames in
    flight; uploads 0.00 MB whole, sub-images 0.06 MB copied whole (1) and 0.02 MB in place (1); 0 waits for room

The upload figures and the waits are for the interval since the last line. `[in place off]` follows the in-place
figures while the in-place path is off. The end-of-run summary (texture heap high-water mark, waits for room) now
prints with any `PND_STATS=N`; before, it printed only when the value started with `1`.

**Sub-images in place.** Before, each change made with `glTexSubImage2D` allocated a new block in the texture heap
and copied the whole image into it (`upload_sub`). That is copy-on-write, because a frame still on the core may read
the old block. Now, when no frame still in flight reads the block, only the rows of 4 x 4 or 8 x 4 texel blocks that
the changed rectangles touch are written into the existing block. "No frame in flight reads it" means the fence after
the last frame that bound the texture has passed; a texture bound in the frame being built is excluded. The
descriptor stays the same, and the core's texture cache starts every frame empty (SPEC section 4.3). Changed areas
come from both places that change the kept image:
- the rectangles `upload_sub` encodes;
- the RGBA/BGRA rectangles `glTexSubImage2D` stores straight into the image, which `sub_rect` never recorded. A new
  field `ip_rect` per level tracks both.

Copy-on-write is kept in these cases:
- a padded non-power-of-two image;
- the canonical log (`PND_CANON`), whose packets name the new block;
- a block still in flight;
- `PND_SUB_INPLACE=0`.

`PND_SUB_COW_FILE=PATH` turns in-place writes off while PATH exists. It is checked every 30 frames, so the two paths
can be compared within one run.

**Checks.**
- `tests/host_check.sh` runs on the PC with the emulated device:
  - texseq's canonical log is unchanged (sha1 `0e358afda47844485766e6a2a63510e2dd454ed4`);
  - `tests/subcheck.c` compares each kept image with its block in the core's memory after every swap. Over 20,000
    random sub-images, parameter changes and swaps: 2,387 checks, 0 mismatches, both ways;
  - `PND_TEX_CHECK=1` reported no block changed while bound;
  - ASan and UBSan were clean on 4,000 steps.
- An earlier version missed the direct RGBA path: the check caught 431 mismatches, now fixed by `ip_rect`.
- `tests/pc_checks.sh` runs the same checks with a plain Linux gcc, without docker, plus `tests/lumrepro.c` (below).

**The `decode_texel` overread (fixed 2026-12-21, the same patch).** `decode_texel` read the second byte of every
texel, even in the 8-bit formats L8 and A8. When `restore` read back a released `GL_LUMINANCE` or `GL_ALPHA` texture,
the level's last texel is the image's last byte, so it read one byte past the `malloc`ed buffer. The value was never
used. The fix reads the second byte only for the 16-bit formats (`fmt_bpp(fmt) == 16`). Proof with
`tests/lumrepro.c` (a 512 x 512 texture defined, then a sub-image, under ASan) and `subcheck` (its last texture is
`GL_LUMINANCE` again):

| Build | lumrepro L8 / A8 / LA88 / RGBA8888 | subcheck under ASan (both ways) |
|---|---|---|
| release 0.5.82 | 2 / 2 / 0 / 0 overread reports (`decode_texel` <- `restore`) | (no in-place path) |
| b1221 before the fix | 2 / 2 / 0 / 0 | aborts in `decode_texel` <- `restore` |
| b1221 with the fix | 0 / 0 / 0 / 0 | clean, 0 mismatches |

texseq's sha1 and the -O2 subcheck (2,387 checks, 0 mismatches, no block changed while bound) are the same with the
fix.

**Measured on the SS1 (2026-12-21), before installing**, with the patched library loaded through `LD_LIBRARY_PATH`:

| Game | Sub-image uploads | Effect |
|---|---|---|
| Half-Life, `+map c1a2`, standing still, 100 fps, vsync-bound | about half of them (391 of 784) written in place, about 15.6 KB each instead of 64 KB each. In the copy-whole phase, 46.5 MB over 9,900 frames; in place, 30.1 MB over 10,440 | Frame time 10.02 ms in both phases (vsync), driver thread 1.23-1.24 ms in both: no difference measurable at this load. Screenshots identical across the phases |
| Ion Fury, E1L1 | none (Polymost here makes no sub-image uploads) | The new statistics only |

**Quake without the vertical sync (2026-12-22, for issue #45).** `tests/ss1_quake_ab.sh` runs QuakeSpasm's
`+timedemo demo3` at 640 x 480 with `PND_VSYNC=0`, `PND_STATS=200` and `PND_FRAMELOG`, once with `PND_SUB_INPLACE=0`
and twice with the in-place path on:

| Run | Timedemo | Sub-image uploads over the demo | Driver thread in the busy parts |
|---|---|---|---|
| copy whole | 1,090 frames, 11.6 s, 93.8 fps | 2,407 copied whole, 0.25 MB each (about 0.55 MB a frame) | 9.2-10.6 ms a frame |
| in place on | 94.2 fps | 2,380 copied whole, 27 in place | 9.2-10.8 ms a frame |
| in place on | (stopped after the demo) | 2,381 copied whole, 26 in place | 9.3-10.7 ms a frame |

- This is the heavy case the issue looked for: two to three lightmap pages a frame, each copied whole.
- The in-place rule applies to about 1 % of them. QuakeSpasm binds its lightmap pages in every frame, and without
  the vertical sync the frame before is still in flight when the next update comes. So there is no gain here.
- In Half-Life half of the updates qualified only because that scene waits for the vertical sync.
- The game's own output is buffered, so the script sees the timedemo's line only minutes after the demo ends; the
  driver's lines of the first 1,200 frames are the demo.
- Logs: `/media/fat/logs/subcow` on the SS1.

**After installing, each game from its menu entry:**
- Quake: the attract demo, 11 screenshots over 50 s at 60 fps, with dynamic lights, muzzle flashes and lightstyles.
  No lightmap garbage or flicker in any of them. The statistics are not available here: Quake's `run.sh` has no
  hook for test variables.
- Half-Life: the main menu, normal.
- Ion Fury: the main menu, normal.

**Installed 2026-12-21:**
- `/media/fat/pinedra/lib/libGL.so.1`, md5 `ba6537f8822e881cb2807972062a4ea4`: the build with the overread fix
  (`bin/libGL.so.1`). It replaced the first b1221 build, `c2e2474388625a04553b61066912e163`, on 2026-12-21.
- Checked after that install: Quake's attract demo (11 screenshots), the Half-Life and Ion Fury menus, Half-Life
  `c1a2` and Ion Fury E1L1 in play.
- The release's library is kept as `libGL.so.1.b1221` (md5 `75fd67afbad7b91a5a8738bc6be2116e`).
- To go back: `cp /media/fat/pinedra/lib/libGL.so.1.b1221 /media/fat/pinedra/lib/libGL.so.1` while no Pinedra game
  runs.
- A Pinedra Collection update replaces the library; apply the patch again after one.

## Building

`build_driver.sh SRC WORK` builds the release's library and the patched one in the `pinedra-arm` docker image, the
same way `ports/runtime/build.sh` builds the `gl` step. The unpatched rebuild must match the installed release
byte for byte; it did, md5 `75fd67afbad7b91a5a8738bc6be2116e`, so the toolchain is the release's.

Tested from a clean state on 2026-12-21 in the `pinedra-build` WSL distro. The script starts docker's daemon if it is
down (it does not start with the distro) and applies the patches inside the image (the distro has no `patch`).
Results: the release's build `75fd67afbad7b91a5a8738bc6be2116e`; b1221 without the overread fix
`c2e2474388625a04553b61066912e163`, the same as the first install; b1221 with it `ba6537f8822e881cb2807972062a4ea4`.
