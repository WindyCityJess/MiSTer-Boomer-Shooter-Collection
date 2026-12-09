/* gfx_pinedra.h — Fast3D rendering backend for the Pinedra GPU core on the MiSTer: fixed-function
 * OpenGL 1.4 (two texture units, GL_COMBINE), no shaders. See PINEDRA.md in games/Turok.
 * MiSTer port, 2026-12-07 (WindyCityJess, written with AI assistance). GPL-2.0-or-later like the rest
 * of port/fast3d. */
#ifndef GFX_PINEDRA_H
#define GFX_PINEDRA_H

#include <stdint.h>
#include "gfx_rendering_api.h"

#ifdef __cplusplus
extern "C" {
#endif

extern struct GfxRenderingAPI gfx_pinedra_api;

/* The window's size in pixels (the window manager tells the renderer; used for clears and overlays). */
void gfx_pinedra_set_window_size(int width, int height);

/* Draws a small cross in the middle of the window over the finished frame (the projected crosshair of
 * the hybrid build); call between the frame's end and the swap. */
void gfx_pinedra_draw_crosshair(void);

/* Forgets what the backend knows of the GL state and sets its arrays again: after other code drew with GL
 * (the hybrid library's overlay, MH_PndOverlay). */
void gfx_pinedra_reset_state(void);

/* Statistics of the last finished frame (TUROK_PND_STATS=1 prints them every 300 frames):
 * draws = glDrawArrays calls, batches = draw_triangles calls from Fast3D, merged = batches that joined
 * the draw before them, vertices, uploads = textures defined, fogcoord = draws on the driver's exact
 * path (fog by fog coordinate), approx = batches drawn with an approximated combiner, prep_us = the
 * time the backend spent repacking (the CPU cost on the game's thread besides the GL calls), gl_us = the time in
 * the draws' GL calls, unique = the vertices computed (a vertex repeated in a batch is computed once). */
struct GfxPinedraStats {
    unsigned draws, batches, merged, vertices, uploads, fogcoord, approx, prep_us;
    unsigned gl_us;        /* the GL calls of the draws (state and glDrawArrays) on the game's thread (2026-12-08) */
    unsigned unique;       /* the distinct vertices among them (each computed once; 2026-12-08) */
};
void gfx_pinedra_stats(struct GfxPinedraStats *out);

/* Reads the window back (after end_frame, before the swap) as a binary PPM. Slow on the driver
 * (glReadPixels waits for the driver thread): for screenshots only. 0 on success. */
int gfx_pinedra_save_ppm(const char *path);

#ifdef __cplusplus
}
#endif

#endif
