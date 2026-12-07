/* gfx_soft.h — the software rendering backend of Fast3D for the MiSTer hybrid core (no GPU).
 * MiSTer port, 2026-11-29. GPL-2.0-or-later like the rest of port/fast3d. */
#ifndef GFX_SOFT_H
#define GFX_SOFT_H

#include <stdint.h>
#include "gfx_rendering_api.h"

#ifdef __cplusplus
extern "C" {
#endif

extern struct GfxRenderingAPI gfx_soft_api;

/* The frame drawn so far: 32-bit pixels, byte order R,G,B,A (little-endian 0xAABBGGRR), row 0 = top. */
const uint32_t *gfx_soft_color_buffer(int *width, int *height);

/* Convert the frame to RGB565 into dst (pitch in bytes), the window surface of the hybrid SDL. */
void gfx_soft_present_rgb565(uint16_t *dst, int pitch);

/* Write the frame as a binary PPM (P6) for a screenshot of a headless run. 0 on success. */
int gfx_soft_save_ppm(const char *path);

/* Statistics of the last frame for the log (TUROK_SOFT_STATS=1 prints them every 300 frames). */
void gfx_soft_stats(unsigned *tris, unsigned *pixels, unsigned *tex_uploads);
unsigned gfx_soft_stat_span(void);
unsigned gfx_soft_stat_fast(void);
unsigned gfx_soft_stat_raster_us(void);   /* the last frame's rasterization (execute_frame), wall microseconds */
void gfx_soft_stat_paths(unsigned px[3], unsigned us[3]);   /* last frame, both threads: pixels and microseconds of the direct (NEON), fast-with-shade() and generic paths */   /* triangles that took the fast path last frame */   /* pixels walked in the spans (shaded or not) last frame */

#ifdef __cplusplus
}
#endif

#endif
