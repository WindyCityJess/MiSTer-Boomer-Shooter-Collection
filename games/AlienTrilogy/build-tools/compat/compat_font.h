#pragma once
// the 8x8 font of the hybrid library (public domain glyphs) for the GDI text of the Linux build
#include "mister_font.h"
inline const unsigned char* compatGlyph(unsigned c) { if (c < 32 || c > 126) c = (c == 0xA0) ? 32 : 63; return mh_font[c - 32]; }
