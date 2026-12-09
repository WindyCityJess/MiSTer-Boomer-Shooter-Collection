/*
gl_draw.c - orthogonal drawing stuff
Copyright (C) 2010 Uncle Mike

This program is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.
*/

#include "r_local.h"

/*
=============
R_GetImageParms
=============
*/
void R_GetTextureParms( int *w, int *h, int texnum )
{
	image_t *glt = R_GetTexture( texnum );

	if( w )
		*w = glt->srcWidth;
	if( h )
		*h = glt->srcHeight;
}

/*
=============
R_StretchRow

One row of R_DrawStretchPicImplementation, a loop for each case
=============
*/
static inline __attribute__(( always_inline )) void R_StretchRowCase( pixel_t *dest, const pixel_t *source, uint fstep, uint w,
	int alpha1, qboolean transparent, qboolean white, pixel_t color, int mode )
{
	uint f = 0;

	for( uint u = 0; u < w; u++ )
	{
		pixel_t src = source[f >> 16];
		int     alpha = alpha1;
		f += fstep;

		if( transparent )
		{
			alpha &= src >> ( 16 - 3 );
			src = src << 3;
		}

		if( alpha == 0 )
			continue;

		if( !white )
			src = vid.modmap[( src & 0xff00 ) | ( color >> 8 )] << 8 | ( src & color & 0xff ) | (( src & 0xff ) >> 3 );

		if( mode == kRenderTransAdd )
		{
			pixel_t screen = dest[u];
			dest[u] = vid.addmap[( src & 0xff00 ) | ( screen >> 8 )] << 8 | ( screen & 0xff ) | (( src & 0xff ) >> 0 );
		}
		else if( mode == kRenderScreenFadeModulate )
		{
			pixel_t screen = dest[u];
			dest[u] = BLEND_COLOR( screen, color );
		}
		else if( alpha < 7 )
		{
			pixel_t screen = dest[u];
			dest[u] = BLEND_ALPHA( alpha, src, screen );
		}
		else
			dest[u] = src;
	}
}

#define STRETCH_MODES( transparent, white ) \
	if( mode == kRenderTransAdd ) \
		R_StretchRowCase( dest, source, fstep, w, alpha1, transparent, white, color, kRenderTransAdd ); \
	else if( mode == kRenderScreenFadeModulate ) \
		R_StretchRowCase( dest, source, fstep, w, alpha1, transparent, white, color, kRenderScreenFadeModulate ); \
	else \
		R_StretchRowCase( dest, source, fstep, w, alpha1, transparent, white, color, kRenderNormal )

static void R_StretchRow( pixel_t *dest, const pixel_t *source, uint fstep, uint w, int alpha1, qboolean transparent, pixel_t color, int mode )
{
	if( transparent )
	{
		if( color == COLOR_WHITE )
			STRETCH_MODES( true, true );
		else
			STRETCH_MODES( true, false );
	}
	else
	{
		if( color == COLOR_WHITE )
			STRETCH_MODES( false, true );
		else
			STRETCH_MODES( false, false );
	}
}

#undef STRETCH_MODES

/*
=============
R_StretchRows

The rows of R_DrawStretchPicImplementation, into dest (pitch in pixels):
height rows of w pixels from the picture's rows t1..t2 (skip of the h rows
left out above) and columns s1..s2
=============
*/
static void R_StretchRows( pixel_t *dest0, uint pitch, int w, int h, int s1, int t1, int s2, int t2, int skip, uint height,
	const pixel_t *buffer, int picwidth, qboolean transparent, int alpha1, pixel_t color, int mode )
{
	const uint   fstep = (( s2 - s1 ) << 16 ) / w;
	const int    dt = t2 - t1;
	// sv = ( skip + v ) * dt / h + t1, stepped: sv_q the quotient, sv_r the remainder
	uint         sv_q = (uint)( skip * dt ) / (uint)h, sv_r = (uint)( skip * dt ) % (uint)h;
	const uint   dq = (uint)dt / (uint)h, dr = (uint)dt % (uint)h;

	// opaque: the picture's pixels as they are (the menu's background),
	// each row from the same columns, their byte offsets worked out once
	qboolean       opaque = !transparent && color == COLOR_WHITE && alpha1 >= 7
		&& mode != kRenderTransAdd && mode != kRenderScreenFadeModulate;
	static uint    *cols;
	static uint    cols_size;

	if( opaque && fstep != 1 << 16 )
	{
		uint f = 0;

		if( cols_size < (uint)w )
		{
			uint *more = realloc( cols, w * sizeof( *cols ));

			if( more )
			{
				cols = more;
				cols_size = w;
			}
		}
		if( cols_size < (uint)w )
			opaque = false; // R_StretchRow's loop does the same
		else
		{
			for( uint u = 0; u < w; u++ )
			{
				cols[u] = ( f >> 16 ) * sizeof( pixel_t );
				f += fstep;
			}
		}
	}

	for( uint v = 0; v < height; v++ )
	{
		pixel_t       *dest = dest0 + v * pitch;
		const pixel_t *source = buffer + ( sv_q + t1 ) * picwidth + s1;

		if( !opaque )
			R_StretchRow( dest, source, fstep, w, alpha1, transparent, color, mode );
		else if( fstep == 1 << 16 )
			memcpy( dest, source, w * sizeof( pixel_t ));
		else
		{
			const byte *row = (const byte *)source;

			for( uint u = 0; u < w; u++ )
				dest[u] = *(const pixel_t *)( row + cols[u] );
		}
		sv_q += dq;
		sv_r += dr;
		if( sv_r >= (uint)h )
		{
			sv_q++;
			sv_r -= h;
		}
	}
}

#ifdef MISTER_HYBRID
/*
=============
R_StretchCached

THE STRETCHED PICTURES' CACHE (MiSTer, WindyCityJess, 2026-12-08). Half-Life's
25th anniversary background (liblist.gam hd_background 1) is 105 pictures of
256x256, a 3840x1600 layout drawn at 0.3 of its size into the menu's 640x480
every frame: each row of the screen reads its own row of a picture, 512 bytes
from 16 cache lines of a 128KB picture for 77 pixels, about 2MB a frame of
13.7MB of pictures, which on the Cortex-A9 come from DRAM line by line. The
menu at 480i takes a frame at every field (59.6 a second), and the SS1 showed
225 of 300 frames late at Half-Life's main menu with its quit question, ~90
without, Blue Shift's (twelve 800x600 pictures at 0.8) ~55, Opposing Force's
none.

A picture drawn the same way again (the same upload of the same picture, the
same place, size, part and screen size) whose pixels do not depend on what is
under it (opaque, or every alpha 7; white, alpha 7, not additive) gets the
same pixels every time: they are kept, w x height in a block of their own,
and copied row by row the next time (memcpy, reading the block straight
through: 600KB for the whole background). Everything else is drawn as before.
The blocks are dropped all together when they would pass 4MB or 512 of them
(the blended draws' below: 8MB).
MISTER_STRETCH_CHECK=1 draws every cached picture both ways and counts the
pixels that differ (the log, every 600 cached draws).
=============
*/
#define STRETCH_CACHE_SLOTS 1024 // a power of 2, twice the entries at most
#define STRETCH_CACHE_MAX   512
#define STRETCH_CACHE_BYTES ( 4 << 20 )

typedef struct
{
	uint    gen; // image_t.drawgen, 0 for an empty slot
	int     x, y, skip, w, h, s1, t1, s2, t2;
	int     vidwidth, vidheight;
	pixel_t *pixels;
} stretchcache_t;

static stretchcache_t stretch_cache[STRETCH_CACHE_SLOTS];
static uint stretch_cache_count;
static size_t stretch_cache_bytes;

static void R_StretchCacheFlush( void )
{
	for( uint i = 0; i < STRETCH_CACHE_SLOTS; i++ )
	{
		free( stretch_cache[i].pixels );
		memset( &stretch_cache[i], 0, sizeof( stretch_cache[i] ));
	}
	stretch_cache_count = 0;
	stretch_cache_bytes = 0;
}

// MISTER_STRETCH_STATS=1: pixels of the draws by kind, every 20000 draws (copied from a block / drawn)
static uint64_t stretch_px[4]; // 0 opaque copied, 1 blended copied, 2 drawn into a new or changed block, 3 drawn plain
static void R_StretchCount( int kind, uint64_t px )
{
	static int on = -1;
	static uint draws;

	if( on < 0 )
		on = getenv( "MISTER_STRETCH_STATS" ) != NULL;
	if( !on )
		return;
	stretch_px[kind] += px;
	if( ++draws % 20000 == 0 )
	{
		gEngfuncs.Con_Printf( "mister: stretch pixels: opaque copied %llu, blended copied %llu, drawn and kept %llu, drawn %llu\n",
			(unsigned long long)stretch_px[0], (unsigned long long)stretch_px[1], (unsigned long long)stretch_px[2],
			(unsigned long long)stretch_px[3] );
		memset( stretch_px, 0, sizeof( stretch_px ));
	}
}

static int R_StretchCacheLevel( void )
{
	static int level = -1;

	if( level < 0 )
		level = getenv( "MISTER_STRETCH_CACHE" ) ? atoi( getenv( "MISTER_STRETCH_CACHE" )) : 2;
	return level;
}

static qboolean R_StretchBlendCacheOff( void )
{
	return R_StretchCacheLevel() < 2;
}

static qboolean R_StretchCached( int x, int y, int w, int h, int s1, int t1, int s2, int t2, int skip, uint height,
	const pixel_t *buffer, qboolean transparent, int alpha1, pixel_t color, int mode, const image_t *pic )
{
	if( R_StretchCacheLevel() < 1 )
		return false;
	static int check = -1;
	static uint checked, differed;
	stretchcache_t *e;
	uint hash, i;
	pixel_t *dest = vid.buffer + y * vid.rowbytes + x;

	if( alpha1 < 7 || color != COLOR_WHITE || mode == kRenderTransAdd || mode == kRenderScreenFadeModulate )
		return false;
	if( transparent && !pic->alpha_full )
		return false; // what is under it shows through
	if( !transparent && s2 - s1 == w && t2 - t1 == h )
		return false; // a copy row by row as it is
	if( w <= 0 || height == 0 || !pic->drawgen )
		return false;

	// the key: the place and part after the clipping at the edges of the screen
	hash = pic->drawgen * 2654435761u ^ ( x * 40503u ) ^ ( y * 9973u ) ^ ( skip * 7919u ) ^ ( w << 16 ) ^ h
		^ ( s1 * 31u ) ^ ( t1 * 131u ) ^ ( s2 * 521u ) ^ ( t2 * 1031u ) ^ ( vid.width << 20 ) ^ vid.height;
	for( i = 0; ; i++ )
	{
		e = &stretch_cache[( hash + i ) & ( STRETCH_CACHE_SLOTS - 1 )];
		if( !e->gen )
			break;
		if( e->gen == pic->drawgen && e->x == x && e->y == y && e->skip == skip && e->w == w && e->h == h && e->s1 == s1 && e->t1 == t1
			&& e->s2 == s2 && e->t2 == t2 && e->vidwidth == vid.width && e->vidheight == vid.height )
		{
			const pixel_t *src = e->pixels;

			R_StretchCount( 0, (uint64_t)w * height );
			for( uint v = 0; v < height; v++ )
				memcpy( dest + v * vid.rowbytes, src + v * w, w * sizeof( pixel_t ));

			if( check < 0 )
				check = getenv( "MISTER_STRETCH_CHECK" ) ? atoi( getenv( "MISTER_STRETCH_CHECK" )) : 0;
			if( check > 0 )
			{
				static pixel_t *tmp;
				static size_t tmp_size;
				size_t need = (size_t)w * height;

				if( tmp_size < need )
				{
					free( tmp );
					tmp = malloc( need * sizeof( pixel_t ));
					tmp_size = tmp ? need : 0;
				}
				if( tmp )
				{
					R_StretchRows( tmp, w, w, h, s1, t1, s2, t2, skip, height, buffer, pic->width, transparent, alpha1, color, mode );
					for( size_t k = 0; k < need; k++ )
						differed += tmp[k] != src[k];
					if( ++checked % 600 == 0 )
						gEngfuncs.Con_Printf( "mister: stretch cache checked %u draws, %u pixels differ\n", checked, differed );
				}
			}
			return true;
		}
	}

	// a new one: drawn into its block, then copied as above
	{
		size_t bytes = (size_t)w * height * sizeof( pixel_t );
		pixel_t *block;

		if( bytes > STRETCH_CACHE_BYTES / 4 )
			return false;
		if( stretch_cache_count >= STRETCH_CACHE_MAX || stretch_cache_bytes + bytes > STRETCH_CACHE_BYTES )
		{
			R_StretchCacheFlush();
			e = &stretch_cache[hash & ( STRETCH_CACHE_SLOTS - 1 )];
		}
		block = malloc( bytes );
		if( !block )
			return false;
		R_StretchCount( 2, (uint64_t)w * height );
		R_StretchRows( block, w, w, h, s1, t1, s2, t2, skip, height, buffer, pic->width, transparent, alpha1, color, mode );
		e->gen = pic->drawgen;
		e->x = x;
		e->y = y;
		e->skip = skip;
		e->w = w;
		e->h = h;
		e->s1 = s1;
		e->t1 = t1;
		e->s2 = s2;
		e->t2 = t2;
		e->vidwidth = vid.width;
		e->vidheight = vid.height;
		e->pixels = block;
		stretch_cache_count++;
		stretch_cache_bytes += bytes;
		for( uint v = 0; v < height; v++ )
			memcpy( dest + v * vid.rowbytes, block + v * w, w * sizeof( pixel_t ));
	}
	return true;
}

/*
=============
R_StretchBlendCached

The pictures drawn over what is under them (an alpha channel, a colour,
additive): Half-Life's animated title (the logo and its three glows, about
85000 pixels blended a frame through the 1.5MB alphamap), the menu's text and
buttons. Their pixels are a function of the picture, the place, the part, the
colour and mode, and of what is under them. Each kept draw has the pixels that
were under it and those it left: when it is drawn again the same way at the
same place over the same pixels (checked row by row, straight reads), its
pixels are copied; otherwise it is drawn as before. One entry per picture and
part, wherever it is drawn; what is under it and what it left are kept only
once it is drawn at the same place twice (a title that moves every frame costs
nothing more). Not for more than 160000 pixels (the dialogs' full-screen fill is
Draw_Fill's anyway).
=============
*/
#define BLEND_CACHE_SLOTS 512
#define BLEND_CACHE_PIXELS 160000
#define BLEND_CACHE_BYTES ( 8 << 20 )

typedef struct
{
	uint    gen; // image_t.drawgen, 0 for an empty slot
	int     w, h, s1, t1, s2, t2, skip, alpha1, mode;
	uint    height;
	pixel_t color;
	qboolean transparent;
	int     x, y, vidwidth, vidheight;
	pixel_t *in, *out;
	size_t  size; // pixels allocated in each of in and out
	qboolean kept; // in and out are those of the last draw
} blendcache_t;

static blendcache_t blend_cache[BLEND_CACHE_SLOTS];
static size_t blend_cache_bytes;

// all of it dropped: a title that moves past the edge of the screen leaves a new size at every step
static void R_BlendCacheFlush( void )
{
	for( uint i = 0; i < BLEND_CACHE_SLOTS; i++ )
	{
		free( blend_cache[i].in );
		free( blend_cache[i].out );
		memset( &blend_cache[i], 0, sizeof( blend_cache[i] ));
	}
	blend_cache_bytes = 0;
}

static qboolean R_StretchBlendCached( int x, int y, int w, int h, int s1, int t1, int s2, int t2, int skip, uint height,
	const pixel_t *buffer, qboolean transparent, int alpha1, pixel_t color, int mode, const image_t *pic )
{
	static int check = -1;
	static uint checked, differed;
	pixel_t *dest = vid.buffer + y * vid.rowbytes + x;
	size_t need = (size_t)w * height;
	blendcache_t *e;
	uint hash;
	qboolean same;

	if( w <= 0 || height == 0 || need > BLEND_CACHE_PIXELS || !pic->drawgen )
		return false;

	hash = pic->drawgen * 2654435761u ^ ( w * 40503u ) ^ ( h * 9973u ) ^ ( s1 * 31u ) ^ ( t1 * 131u ) ^ ( s2 * 521u )
		^ ( t2 * 1031u ) ^ ( skip * 7919u ) ^ ( height * 613u ) ^ ( color * 2246822519u ) ^ ( mode << 3 ) ^ alpha1;
	hash ^= hash >> 15;
	e = &blend_cache[hash & ( BLEND_CACHE_SLOTS - 1 )];

	same = e->gen == pic->drawgen && e->w == w && e->h == h && e->s1 == s1 && e->t1 == t1 && e->s2 == s2 && e->t2 == t2
		&& e->skip == skip && e->height == height && e->alpha1 == alpha1 && e->color == color && e->mode == mode
		&& e->transparent == transparent && e->x == x && e->y == y && e->vidwidth == vid.width && e->vidheight == vid.height;
	if( same && e->kept )
	{
		uint v;

		for( v = 0; v < height; v++ )
		{
			if( memcmp( dest + v * vid.rowbytes, e->in + v * w, w * sizeof( pixel_t )))
				break;
		}
		if( v == height )
		{
			if( check < 0 )
				check = getenv( "MISTER_STRETCH_CHECK" ) ? atoi( getenv( "MISTER_STRETCH_CHECK" )) : 0;
			if( check > 0 )
			{
				static pixel_t *tmp;
				static size_t tmp_size;

				if( tmp_size < need )
				{
					free( tmp );
					tmp = malloc( need * sizeof( pixel_t ));
					tmp_size = tmp ? need : 0;
				}
				if( tmp )
				{
					memcpy( tmp, e->in, need * sizeof( pixel_t ));
					R_StretchRows( tmp, w, w, h, s1, t1, s2, t2, skip, height, buffer, pic->width, transparent, alpha1, color, mode );
					for( size_t k = 0; k < need; k++ )
						differed += tmp[k] != e->out[k];
					if( ++checked % 600 == 0 )
						gEngfuncs.Con_Printf( "mister: blend cache checked %u draws, %u pixels differ\n", checked, differed );
				}
			}
			R_StretchCount( 1, need );
			for( v = 0; v < height; v++ )
				memcpy( dest + v * vid.rowbytes, e->out + v * w, w * sizeof( pixel_t ));
			return true;
		}
	}

	// A draw that is not where it was the last time (the animated title moves nearly every frame) is drawn as
	// before and only its place remembered: keeping it would cost two more copies for nothing. Drawn again at
	// the same place, what was under it and what it left are kept in the slot.
	if( !same )
	{
		e->gen = pic->drawgen;
		e->w = w;
		e->h = h;
		e->s1 = s1;
		e->t1 = t1;
		e->s2 = s2;
		e->t2 = t2;
		e->skip = skip;
		e->height = height;
		e->alpha1 = alpha1;
		e->color = color;
		e->mode = mode;
		e->transparent = transparent;
		e->x = x;
		e->y = y;
		e->vidwidth = vid.width;
		e->vidheight = vid.height;
		e->kept = false;
		R_StretchCount( 3, need );
		R_StretchRows( dest, vid.rowbytes, w, h, s1, t1, s2, t2, skip, height, buffer, pic->width, transparent, alpha1, color, mode );
		return true;
	}
	if( e->size < need )
	{
		size_t bytes = need * sizeof( pixel_t );
		pixel_t *in, *out;

		if( blend_cache_bytes - e->size * 2 * sizeof( pixel_t ) + 2 * bytes > BLEND_CACHE_BYTES )
			R_BlendCacheFlush();
		in = malloc( bytes );
		out = malloc( bytes );
		if( !in || !out )
		{
			free( in );
			free( out );
			e->kept = false;
			return false;
		}
		blend_cache_bytes -= e->size * 2 * sizeof( pixel_t );
		free( e->in );
		free( e->out );
		e->in = in;
		e->out = out;
		e->size = need;
		blend_cache_bytes += 2 * bytes;
	}
	R_StretchCount( 2, need );
	for( uint v = 0; v < height; v++ )
		memcpy( e->in + v * w, dest + v * vid.rowbytes, w * sizeof( pixel_t ));
	R_StretchRows( dest, vid.rowbytes, w, h, s1, t1, s2, t2, skip, height, buffer, pic->width, transparent, alpha1, color, mode );
	for( uint v = 0; v < height; v++ )
		memcpy( e->out + v * w, dest + v * vid.rowbytes, w * sizeof( pixel_t ));
	e->gen = pic->drawgen;
	e->w = w;
	e->h = h;
	e->s1 = s1;
	e->t1 = t1;
	e->s2 = s2;
	e->t2 = t2;
	e->skip = skip;
	e->height = height;
	e->alpha1 = alpha1;
	e->color = color;
	e->mode = mode;
	e->transparent = transparent;
	e->x = x;
	e->y = y;
	e->vidwidth = vid.width;
	e->vidheight = vid.height;
	e->kept = true;
	return true;
}
#endif

/*
=============
Draw_StretchPicImplementation
=============
*/
static void R_DrawStretchPicImplementation( int x, int y, int w, int h, int s1, int t1, int s2, int t2, image_t *pic )
{
	int      skip;
	qboolean transparent = false;
	pixel_t  *buffer;

	if( x < 0 )
	{
		s1 += ( -x ) * ( s2 - s1 ) / w;
		x = 0;
	}
	if( x + w > vid.width )
	{
		s2 -= ( x + w - vid.width ) * ( s2 - s1 ) / w;
		w = vid.width - x;
	}
	if( y + h > vid.height )
	{
		t2 -= ( y + h - vid.height ) * ( t2 - t1 ) / h;
		h = vid.height - y;
	}

	if( !pic->pixels[0] || s1 >= s2 || t1 >= t2 )
		return;

	// gEngfuncs.Con_Printf ("pixels is %p\n", pic->pixels[0] );

	unsigned int height = h;

	if( y < -h ) // out of display, out of bounds
		return;

	if( y < 0 )
	{
		skip = -y;
		height += y;
		y = 0;
	}
	else
		skip = 0;

	if( pic->alpha_pixels )
	{
		buffer = pic->alpha_pixels;
		transparent = true;
	}
	else
		buffer = pic->pixels[0];


	// The rows (MiSTer, 2026-10-28): the menu's 640x480 is a stretched
	// background (twelve pictures, 800x600 to 640x480) and text, about 380000
	// pixels every frame, and the loop read vid.color, vid.rendermode and
	// vid.alpha again for every pixel (a store to a pixel_t may change
	// vid.color) and divided once per row (the Cortex-A9 has no divide
	// instruction). Now the opaque rows are a copy from columns worked out
	// once, every other case has a loop of its own (R_StretchRow), and the
	// rows step without a division: the same pixels.
	{
		const int    alpha1 = vid.alpha;
		const pixel_t color = vid.color;
		const int    mode = vid.rendermode;

		if( alpha1 == 0 )
			return; // every pixel skipped

#ifdef MISTER_HYBRID
		if( R_StretchCached( x, y, w, h, s1, t1, s2, t2, skip, height, buffer, transparent, alpha1, color, mode, pic ))
			return;
		if( !R_StretchBlendCacheOff() && R_StretchBlendCached( x, y, w, h, s1, t1, s2, t2, skip, height, buffer, transparent, alpha1, color, mode, pic ))
			return;
		R_StretchCount( 3, (uint64_t)w * height );
#endif
		R_StretchRows( vid.buffer + y * vid.rowbytes + x, vid.rowbytes, w, h, s1, t1, s2, t2, skip, height,
			buffer, pic->width, transparent, alpha1, color, mode );
	}
}

/*
=============
R_DrawStretchPic
=============
*/
void GAME_EXPORT R_DrawStretchPic( float x, float y, float w, float h, float s1, float t1, float s2, float t2, int texnum )
{
	image_t *pic = R_GetTexture( texnum );
	int     width = pic->width, height = pic->height;
//	GL_Bind( XASH_TEXTURE0, texnum );
	if( s2 > 1.0f || t2 > 1.0f )
		return;
	if( s1 < 0.0f || t1 < 0.0f )
		return;
	if( w < 1.0f || h < 1.0f )
		return;
	R_DrawStretchPicImplementation( x + vid.offset2d[0], y + vid.offset2d[1], w, h, width * s1, height * t1, width * s2, height * t2, pic );
}

void Draw_Fill( int x, int y, int w, int h )
{
	pixel_t src = vid.color;
	int     alpha = vid.alpha;

	if( x < 0 )
		x = 0;

	if( x + w > vid.width )
		w = vid.width - x;

	if( w <= 0 )
		return;

	if( y + h > vid.height )
		h = vid.height - y;

	if( h <= 0 )
		return;

	unsigned int height = h;
	if( y < 0 )
	{
		if( h <= -y )
			return;
		height += y;
		y = 0;
	}

	// the same for every pixel, decided once (MiSTer, 2026-10-28: the loop
	// read vid.rendermode again for each, as in R_DrawStretchPicImplementation)
	const int mode = vid.rendermode;

	if( alpha == 0 )
		return;

	for( uint v = 0; v < height; v++ )
	{
		pixel_t *dest = vid.buffer + ( y + v ) * vid.rowbytes + x;

		if( mode == kRenderTransAdd )
		{
			for( uint u = 0; u < w; u++ )
			{
				pixel_t screen = dest[u];
				dest[u] = vid.addmap[( src & 0xff00 ) | ( screen >> 8 )] << 8 | ( screen & 0xff ) | (( src & 0xff ) >> 0 );
			}
		}
		else if( alpha > 3 && alpha < 7 )
		{
			// BLEND_ALPHA( alpha, src, screen ), its part of the table for src
			const pixel_t *map = vid.alphamap + ((( 7 - 1 - alpha ) << 18 ) | ( src >> 6 ));

			for( uint u = 0; u < w; u++ )
				dest[u] = map[( dest[u] & 0xff00 ) << 2] | ( src & 0x3f );
		}
		else if( alpha < 7 ) // && (vid.rendermode == kRenderTransAlpha || vid.rendermode == kRenderTransTexture ) )
		{
			// the dialogs' darkened screen (alpha 2): BLEND_ALPHA( alpha, src, screen )
			const pixel_t *map = vid.alphamap + ((( alpha - 1 ) << 18 ) | (( src & 0xff00 ) << 2 ));
#ifdef MISTER_HYBRID
			// two pixels a word (MiSTer, WindyCityJess, 2026-12-08): the quit question darkens all 307200
			// pixels of the 640x480 menu every frame; one load and store for two, the same pixels
			pixel_t *d = dest;
			uint    n = w;

			if((uintptr_t)d & 2 )
			{
				pixel_t screen = *d;
				*d++ = map[screen >> 6] | ( screen & 0x3f );
				n--;
			}
			const byte *mapb = (const byte *)map;

			// map[p >> 6] of each half as a byte offset, ( p >> 6 ) * 2: one `and` with a shifted operand each on
			// the ARM; the six low bits of both halves with one mask (map's own six are 0)
			for( ; n >= 2; n -= 2, d += 2 )
			{
				uint32_t two;
				pixel_t  lo, hi;

				memcpy( &two, d, sizeof( two ));
				memcpy( &lo, mapb + (( two >> 5 ) & 0x7fe ), sizeof( lo ));
				memcpy( &hi, mapb + (( two >> 21 ) & 0x7fe ), sizeof( hi ));
				two = ( (uint32_t)lo | (uint32_t)hi << 16 ) | ( two & 0x003f003fu );
				memcpy( d, &two, sizeof( two ));
			}
			if( n )
			{
				pixel_t screen = *d;
				*d = map[screen >> 6] | ( screen & 0x3f );
			}
#else
			for( uint u = 0; u < w; u++ )
			{
				pixel_t screen = dest[u];
				dest[u] = map[screen >> 6] | ( screen & 0x3f );
			}
#endif
		}
		else
		{
			for( uint u = 0; u < w; u++ )
				dest[u] = src;
		}
	}
}

/*
=============
GL_UpdateTexture
=============
*/
void GAME_EXPORT GL_UpdateTexture( int texnum, int cols, int rows, int width, int height, const byte *buffer, pixformat_t fmt )
{
}

/*
===============
R_Set2DMode
===============
*/
void GAME_EXPORT R_Set2DMode( qboolean enable )
{
	vid.color = COLOR_WHITE;
	vid.is2d = enable;
	vid.alpha = 7;

	if( enable )
	{
		RI.currententity = NULL;
		RI.currentmodel = NULL;
	}
}

/*
===============
R_Set2DOffset
===============
*/
void GAME_EXPORT R_Set2DOffset( float x, float y )
{
	Vector2Set( vid.offset2d, x, y );
}
