"""Xash3D on Pinedra, speed: the world's polygons drawn in batches. Applied by build.sh after patch_pinedra.py.

ref_gl draws each world polygon with its own glBegin(GL_POLYGON) ... glEnd(): a vertex call and a texture coordinate
call per corner, and on Pinedra a draw (its setup, its vertex calls replayed one by one) for the driver thread. Here
the plain ones (no water, sky, conveyor or tiled fog) of a texture chain, of a brush entity drawn normally, and of a
lightmap's chain in the lightmap pass, go into one indexed GL_TRIANGLES draw per texture instead (each corner once,
the triangles as indices). The triangles are the ones the driver makes of a GL_POLYGON (corners i, i+1, 0 for
i = 1 .. n-2, gl_fast.c assemble()), in the same order, with the same state, so the picture is the same pixel for
pixel.

Switches (environment): PND_WORLD_BATCH=0 draws as before; PND_WORLD_BATCH_AB=S switches batching on and off every
S seconds of CLOCK_MONOTONIC (on in even periods: the driver's PND_FRAMELOG has the same clock) for an A/B in one run.
WindyCityJess, 2026-12-22; written with the assistance of AI.

usage: patch_perf.py <xash3d tree>"""
import pathlib, sys
root = pathlib.Path(sys.argv[1])


def rep(rel, old, new):
    p = root / rel
    t = p.read_bytes().decode("latin-1")
    nl = "\r\n" if "\r\n" in t else "\n"
    old, new = old.replace("\n", nl), new.replace("\n", nl)
    if new in t:
        print("already", rel); return
    assert t.count(old) == 1, (rel, t.count(old), old[:50])
    p.write_bytes(t.replace(old, new).encode("latin-1"))
    print("ok", rel)


R = "ref/gl/gl_rsurf.c"

# the batch: each polygon's corners once (x y z s t) and its triangles as 16-bit indices, drawn as one client-array
# draw (the driver transforms each corner once, as for a GL_POLYGON)
rep(R, "static void DrawGLPoly( glpoly2_t *p, float xScale, float yScale )\n{",
    r"""#ifdef MISTER_PINEDRA
#include <time.h>
#define WB_MAXV 4096 // corners
#define WB_MAXI 12288 // indices
static float wb_v[WB_MAXV * 5];
static unsigned short wb_i[WB_MAXI];
static int wb_nv, wb_ni;
static int wb_mode = -1; // -1 not read yet, 0 off, 1 on, 2 A/B
static double wb_ab;
static qboolean wb_cur; // this frame's choice (WB_On at the start of the world's texture pass)

// batching or not (the environment read once; with the A/B switch, by the clock)
static qboolean WB_On( void )
{
	if( wb_mode < 0 )
	{
		const char *ab = getenv( "PND_WORLD_BATCH_AB" ), *on = getenv( "PND_WORLD_BATCH" );
		wb_ab = ab ? atof( ab ) : 0.0;
		wb_mode = wb_ab > 0.0 ? 2 : ( on && on[0] == '0' ) ? 0 : 1;
		gEngfuncs.Con_Printf( "pinedra: world polygons in batches %s\n", wb_mode == 2 ? "switched on and off (A/B)" : wb_mode ? "on" : "off" );
	}
	if( wb_mode == 2 )
	{
		struct timespec ts;
		clock_gettime( CLOCK_MONOTONIC, &ts );
		return ((long)(( ts.tv_sec + ts.tv_nsec * 1e-9 ) / wb_ab ) & 1 ) == 0;
	}
	return wb_mode;
}

static void WB_Flush( void )
{
	if( !wb_ni )
		return;
	pglEnableClientState( GL_VERTEX_ARRAY );
	pglVertexPointer( 3, GL_FLOAT, 5 * sizeof( float ), wb_v );
	pglEnableClientState( GL_TEXTURE_COORD_ARRAY );
	pglTexCoordPointer( 2, GL_FLOAT, 5 * sizeof( float ), wb_v + 3 );
	GL_DrawRangeElements( GL_TRIANGLES, 0, wb_nv - 1, wb_ni, GL_UNSIGNED_SHORT, wb_i );
	pglDisableClientState( GL_TEXTURE_COORD_ARRAY );
	pglDisableClientState( GL_VERTEX_ARRAY );
	wb_nv = wb_ni = 0;
}

// a polygon's triangles as the driver splits a GL_POLYGON: corners (i, i + 1, 0), i = 1 .. n - 2;
// st = where the texture coordinate pair is in each corner (3 the texture's, 5 the lightmap's)
static void WB_AddPoly( const glpoly2_t *p, int st )
{
	const int n = p->numverts;
	if( n < 3 )
		return;
	if( n > WB_MAXV || ( n - 2 ) * 3 > WB_MAXI )
	{
		// too big for a batch (never seen): as DrawGLPoly / DrawGLPolyChain draw it
		WB_Flush();
		pglBegin( GL_POLYGON );
		for( int i = 0; i < n; i++ )
		{
			pglTexCoord2f( p->verts[i][st], p->verts[i][st + 1] );
			pglVertex3fv( p->verts[i] );
		}
		pglEnd();
		return;
	}
	if( wb_nv + n > WB_MAXV || wb_ni + ( n - 2 ) * 3 > WB_MAXI )
		WB_Flush();
	float *o = wb_v + wb_nv * 5;
	for( int i = 0; i < n; i++, o += 5 )
	{
		const float *v = p->verts[i];
		o[0] = v[0]; o[1] = v[1]; o[2] = v[2]; o[3] = v[st]; o[4] = v[st + 1];
	}
	unsigned short *x = wb_i + wb_ni;
	const unsigned short b = wb_nv;
	for( int i = 1; i < n - 1; i++, x += 3 )
	{
		x[0] = b + i; x[1] = b + i + 1; x[2] = b;
	}
	wb_nv += n;
	wb_ni += ( n - 2 ) * 3;
}

// a world surface DrawGLPoly( fa->polys, 0, 0 ) would draw with nothing but its texture
static qboolean WB_Plain( const msurface_t *s )
{
	const glpoly2_t *p = s->polys;
	return p && !FBitSet( s->flags, SURF_DRAWSKY | SURF_DRAWTURB ) && !FBitSet( p->flags, SURF_DRAWTILED | SURF_CONVEYOR )
		&& RI.currententity->curstate.rendermode == kRenderNormal;
}
#endif

static void DrawGLPoly( glpoly2_t *p, float xScale, float yScale )
{""")

# the lightmap pass: a lightmap's static surfaces in one draw
rep(R, """			GL_Bind( XASH_TEXTURE0, tr.lightmapTextures[i] );

			for( msurface_t *surf = gl_lms.lightmap_surfaces[i]; surf != NULL; surf = surf->info->lightmapchain )
			{
				DrawGLPolyChain( surf->polys, 0.0f, 0.0f, surf );
			}
""", """			GL_Bind( XASH_TEXTURE0, tr.lightmapTextures[i] );

#ifdef MISTER_PINEDRA
			if( wb_cur )
			{
				for( msurface_t *surf = gl_lms.lightmap_surfaces[i]; surf != NULL; surf = surf->info->lightmapchain )
				{
					if( FBitSet( surf->flags, SURF_DRAWTURB ))
					{
						WB_Flush();
						DrawGLPolyChain( surf->polys, 0.0f, 0.0f, surf );
						continue;
					}
					for( glpoly2_t *p = surf->polys; p != NULL; p = p->chain )
						WB_AddPoly( p, 5 );
				}
				WB_Flush();
				continue;
			}
#endif
			for( msurface_t *surf = gl_lms.lightmap_surfaces[i]; surf != NULL; surf = surf->info->lightmapchain )
			{
				DrawGLPolyChain( surf->polys, 0.0f, 0.0f, surf );
			}
""")

# the choice made once a frame, where the world's texture pass starts
rep(R, """	R_DrawVBO( !r_fullbright->value && !!WORLDMODEL->lightdata, true );

	for( int i = 0; i < WORLDMODEL->numtextures; i++ )""", """	R_DrawVBO( !r_fullbright->value && !!WORLDMODEL->lightdata, true );

#ifdef MISTER_PINEDRA
	wb_cur = WB_On();
#endif
	for( int i = 0; i < WORLDMODEL->numtextures; i++ )""")

# R_RenderBrushPoly's steps with the polygon batched (a surface that is not plain: flushed and drawn as before);
# *bound: the texture the batch is drawn with (-1: none yet)
rep(R, """/*
================
R_DrawTextureChains
================
*/""", """#ifdef MISTER_PINEDRA
static void WB_BrushPoly( msurface_t *s, int cull_type, int *bound )
{
	if( !WB_Plain( s ))
	{
		WB_Flush();
		*bound = -1;
		R_RenderBrushPoly( s, cull_type );
		return;
	}
	texture_t *t = R_TextureAnimation( s );
	if( t->gl_texturenum != *bound )
	{
		WB_Flush();
		GL_Bind( XASH_TEXTURE0, t->gl_texturenum );
		*bound = t->gl_texturenum;
	}
	r_stats.c_world_polys++;
	R_RenderFullbrightForSurface( s, t );
	R_RenderDetailsForSurface( s, t );
	WB_AddPoly( s->polys, 3 );
	R_RenderDecalsForSurface( s, cull_type );
	R_RenderLightmapForSurface( s );
}
#endif

/*
================
R_DrawTextureChains
================
*/""")

# the world's texture pass: a texture chain's plain surfaces in one draw
rep(R, """		for( ; s != NULL; s = s->texturechain )
			R_RenderBrushPoly( s, CULL_VISIBLE );
		t->texturechain = NULL;
	}
}
""", """#ifdef MISTER_PINEDRA
		if( wb_cur )
		{
			int bound = -1;
			for( ; s != NULL; s = s->texturechain )
				WB_BrushPoly( s, CULL_VISIBLE, &bound );
			WB_Flush();
			t->texturechain = NULL;
			continue;
		}
#endif
		for( ; s != NULL; s = s->texturechain )
			R_RenderBrushPoly( s, CULL_VISIBLE );
		t->texturechain = NULL;
	}
}
""")

# a brush entity's surfaces (doors, walls, fans) the same way, in their sorted order
rep(R, """	for( int i = 0; i < num_sorted; i++ )
	{
		if( !allow_vbo || !R_AddSurfToVBO( gpGlobals->draw_surfaces[i].surf, drawlightmap ))
			R_RenderBrushPoly( gpGlobals->draw_surfaces[i].surf, gpGlobals->draw_surfaces[i].cull );
	}
""", """#ifdef MISTER_PINEDRA
	if( wb_cur && !allow_vbo )
	{
		int bound = -1;
		for( int i = 0; i < num_sorted; i++ )
			WB_BrushPoly( gpGlobals->draw_surfaces[i].surf, gpGlobals->draw_surfaces[i].cull, &bound );
		WB_Flush();
	}
	else
#endif
	for( int i = 0; i < num_sorted; i++ )
	{
		if( !allow_vbo || !R_AddSurfToVBO( gpGlobals->draw_surfaces[i].surf, drawlightmap ))
			R_RenderBrushPoly( gpGlobals->draw_surfaces[i].surf, gpGlobals->draw_surfaces[i].cull );
	}
""")

# ---- dynamic lights: the world's marking only where the view can see (2026-12-22) ----
# R_PushDlights marked every world surface near each dynamic light, seen or not (rust1: R_MarkLights 4.8 % of the
# game's thread). The marks are read only while drawing a surface (R_CheckLightMap, R_BuildLightMap,
# R_AddDynamicLights), and a world surface is drawn only from a node of this frame's visible set (R_MarkLeaves:
# node->visframe == tr.visframecount). So the push moves after R_MarkLeaves and the walk stops at world nodes outside
# that set: every drawn surface gets the same marks. Brush entities (their own nodes, no visibility marks) as before.
# PND_DLIGHT_PVS=0: as before; PND_DLIGHT_PVS_AB=S: on and off every S seconds of CLOCK_MONOTONIC.
L = "ref/common/ref_light.c"
rep(L, "static void R_MarkLights( const dlight_t *light, int bit, const mnode_t *node, model_t *model, int dlightframecount )\n{",
    "#ifdef MISTER_PINEDRA\n"
    "const model_t *pnd_dlight_pvs_model; // the world while its marking keeps to the visible nodes (gl_rmain.c)\n"
    "int pnd_dlight_pvs_frame;\n"
    "#endif\n"
    "static void R_MarkLights( const dlight_t *light, int bit, const mnode_t *node, model_t *model, int dlightframecount )\n{")
rep(L, "start:\n\tif( !node || node->contents < 0 )\n\t\treturn;\n",
    "start:\n\tif( !node || node->contents < 0 )\n\t\treturn;\n"
    "#ifdef MISTER_PINEDRA\n"
    "\tif( model == pnd_dlight_pvs_model && node->visframe != pnd_dlight_pvs_frame )\n\t\treturn; // nothing under it is drawn\n"
    "#endif\n")
M = "ref/gl/gl_rmain.c"
rep(M, "\ttr.dlightframecount = R_PushDlights( WORLDMODEL, tr.framecount );\n\n\tR_SetupFrustum();\n"
       "\tR_SetupFrame();\n\tR_SetupGL( true );\n\tR_Clear( ~0 );\n\n\tR_MarkLeaves();\n",
    "#ifdef MISTER_PINEDRA\n"
    "\tconst qboolean pnd_pvs = R_DlightPvsOn();\n"
    "\tif( !pnd_pvs )\n"
    "#endif\n"
    "\ttr.dlightframecount = R_PushDlights( WORLDMODEL, tr.framecount );\n\n\tR_SetupFrustum();\n"
    "\tR_SetupFrame();\n\tR_SetupGL( true );\n\tR_Clear( ~0 );\n\n\tR_MarkLeaves();\n"
    "#ifdef MISTER_PINEDRA\n"
    "\tif( pnd_pvs ) // MiSTer Pinedra: after the visible set is known, the world's walk kept to it (patch_perf.py)\n\t{\n"
    "\t\textern const model_t *pnd_dlight_pvs_model;\n\t\textern int pnd_dlight_pvs_frame;\n"
    "\t\tpnd_dlight_pvs_model = WORLDMODEL;\n\t\tpnd_dlight_pvs_frame = tr.visframecount;\n"
    "\t\ttr.dlightframecount = R_PushDlights( WORLDMODEL, tr.framecount );\n"
    "\t\tpnd_dlight_pvs_model = NULL;\n\t}\n"
    "#endif\n")
rep(M, "void R_RenderScene( void )\n{",
    r"""#ifdef MISTER_PINEDRA
#include <time.h>
static int pnd_pvs_mode = -1; // -1 not read, 0 off, 1 on, 2 A/B
static double pnd_pvs_ab;
static qboolean R_DlightPvsOn( void )
{
	if( pnd_pvs_mode < 0 )
	{
		const char *ab = getenv( "PND_DLIGHT_PVS_AB" ), *on = getenv( "PND_DLIGHT_PVS" );
		pnd_pvs_ab = ab ? atof( ab ) : 0.0;
		pnd_pvs_mode = pnd_pvs_ab > 0.0 ? 2 : ( on && on[0] == '0' ) ? 0 : 1;
		gEngfuncs.Con_Printf( "pinedra: dynamic lights marked in the visible set only %s\n", pnd_pvs_mode == 2 ? "switched on and off (A/B)" : pnd_pvs_mode ? "on" : "off" );
	}
	if( pnd_pvs_mode == 2 )
	{
		struct timespec ts;
		clock_gettime( CLOCK_MONOTONIC, &ts );
		return ((long)(( ts.tv_sec + ts.tv_nsec * 1e-9 ) / pnd_pvs_ab ) & 1 ) == 0;
	}
	return pnd_pvs_mode;
}
#endif

void R_RenderScene( void )
{""")

# ---- studio models: a vertex's light color once per normal (2026-12-23) ----
# R_StudioSetColorArray ran once per strip vertex (vertices shared by strips again each time) and, with no local light
# on the model (R_LightLambert's first case), only scaled the normal's light value to bytes. Those bytes are now made
# once per normal, with the same expression, when R_StudioDrawPoints has the light values, and the alpha byte once per
# blend value: the same bytes. PND_STUDIO_FAST=0: as before; PND_STUDIO_FAST_AB=S: on and off every S seconds.
ST = "ref/gl/gl_studio.c"
rep(ST, "static void R_StudioSetColorArray( short *ptricmds, vec3_t *pstudionorms, byte *color )\n{\n",
    """#ifdef MISTER_PINEDRA
#include <time.h>
static byte pnd_normbytes[MAXSTUDIOVERTS][3];
static qboolean pnd_studio_cur; // this R_StudioDrawPoints' bytes are made (no local light, the switch on)
static float pnd_alpha_blend = -1.0f;
static byte pnd_alpha_byte;
static int pnd_studio_mode = -1; // -1 not read, 0 off, 1 on, 2 A/B
static double pnd_studio_ab;
static qboolean R_StudioFastOn( void )
{
	if( pnd_studio_mode < 0 )
	{
		const char *ab = getenv( "PND_STUDIO_FAST_AB" ), *on = getenv( "PND_STUDIO_FAST" );
		pnd_studio_ab = ab ? atof( ab ) : 0.0;
		pnd_studio_mode = pnd_studio_ab > 0.0 ? 2 : ( on && on[0] == '0' ) ? 0 : ( on && !strcmp( on, "check" )) ? 3 : 1;
		gEngfuncs.Con_Printf( "pinedra: studio light colors once per normal %s\\n", pnd_studio_mode == 2 ? "switched on and off (A/B)" : pnd_studio_mode == 3 ? "on, each checked against the old way" : pnd_studio_mode ? "on" : "off" );
	}
	if( pnd_studio_mode == 2 )
	{
		struct timespec ts;
		clock_gettime( CLOCK_MONOTONIC, &ts );
		return ((long)(( ts.tv_sec + ts.tv_nsec * 1e-9 ) / pnd_studio_ab ) & 1 ) == 0;
	}
	return pnd_studio_mode;
}
#endif

static void R_StudioSetColorArray( short *ptricmds, vec3_t *pstudionorms, byte *color )
{
#ifdef MISTER_PINEDRA
	if( pnd_studio_cur )
	{
		const byte *c = pnd_normbytes[ptricmds[1]];
		if( tr.blend != pnd_alpha_blend )
		{
			pnd_alpha_blend = tr.blend;
			pnd_alpha_byte = tr.blend * 255;
		}
		color[0] = c[0]; color[1] = c[1]; color[2] = c[2];
		color[3] = pnd_alpha_byte;
		if( pnd_studio_mode == 3 ) // PND_STUDIO_FAST=check: the old way too, the bytes compared
		{
			static unsigned long pnd_checked, pnd_differ;
			byte old[4];
			old[3] = tr.blend * 255;
			R_LightLambert( g_studio.lightpos[ptricmds[0]], pstudionorms[ptricmds[1]], (float *)g_studio.lightvalues[ptricmds[1]], old );
			pnd_checked++;
			if( memcmp( old, color, 4 ))
				pnd_differ++;
			if(( pnd_checked & 0xfffff ) == 0 )
				gEngfuncs.Con_Printf( "pinedra: studio colors checked %lu, differ %lu\\n", pnd_checked, pnd_differ );
		}
		return;
	}
#endif
""")
rep(ST, "\tif( r_studio_sort_textures.value && need_sort )\n",
    """#ifdef MISTER_PINEDRA
	// the light values' bytes once per normal (R_LightLambert without local lights: VectorScale( color, 255, out ))
	pnd_studio_cur = !g_studio.numlocallights && R_StudioFastOn();
	if( pnd_studio_cur )
	{
		for( int n = 0; n < k; n++ )
			VectorScale( g_studio.lightvalues[n], 255.0f, pnd_normbytes[n] );
	}
#endif
	if( r_studio_sort_textures.value && need_sort )
""")
