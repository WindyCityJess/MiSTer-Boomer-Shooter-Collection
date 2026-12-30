/*
 * Stored buffer structure
 */
#ifndef _SBUFFER_H_
#define _SBUFFER_H_

#ifdef __cplusplus
extern "C" {
#endif

#ifdef BR_BUFFER_STORED_PRIVATE

/*
 * Block structure
 */
typedef struct br_buffer_stored {
    /*
     * Dispatch table
     */
    struct br_buffer_stored_dispatch *dispatch;

    /*
     * Standard object identifier
     */
    const char *identifier;

    br_device   *device;
    br_renderer *renderer;

    /*
     * Source pixelmap
     */
    br_pixelmap *source;

    /*
     * Copy of source flags
     */
    br_uint_16 source_flags;

    /*
     * OpenGL texture handle
     */
    GLuint gl_tex;

    GLenum gl_internal_format;
    GLenum gl_format;
    GLenum gl_type;

    br_boolean blended;

    /*
     * Object query templates.
     * FIXME: These should be stored on the device, but that can't
     *  be done until everything's ported to C.
     */
    struct br_tv_template *templates;

    br_boolean paletted_source_dirty;
    br_uint_32 palette_revision;
    struct br_device_clut *palette_pointer;

#ifdef BRENDER_GL1
    /* the fixed-function path (gl1rend.c): the texture has an alpha channel of its own (ARGB 4444); what it was
     * uploaded and last drawn with */
    br_boolean gl1_alpha;
    br_boolean gl1_mipmaps;
    GLint gl1_min_filter;
    GLint gl1_mag_filter;
    /* what the last upload held (a hash of the converted texels, their size) and how often it was uploaded: the same
     * picture is not sent again, and one that changes often goes up without mipmaps (gl1rend.c, upload_rgba) */
    br_uint_32 gl1_hash;
    br_uint_16 gl1_w, gl1_h;
    br_uint_32 gl1_uploads;
#endif

} br_buffer_stored;

#endif

#ifdef __cplusplus
};
#endif
#endif
