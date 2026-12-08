"""EC7Wolf on the MiSTer (2026-12-07, Jess: "Corridor 7 menu text is unreadable"; after patch_ec7text.py of
2026-11-19, which made the items 9 px on 200 lines). Seen at 640x200 (HDMI to an LCD: every line scaled up about
five times, nothing softened): the menu's TrueType face at 9 px anti-aliased onto 256 palette colors is mud, its
small lines (ALIEN INVASION, the key hints, the counter) are 3-4 px tall, and disabled items (96,96,96) vanish.
A first try (the same face hard-edged and larger) was "much worse". This one, under MISTER_HYBRID (whose screens
are 200 or 240 lines):
1. Text under 14 px is drawn in the game's own pixel fonts, the ones its 320x200 screens were drawn with (BigFont,
   the "Exit building?" font, for the 10 px page headers; SmallFont for the items, values and hints, since
   BigFont's items ran off the screen), each pixel two wide on a 640-wide screen
   (g_ttXStretch), in the menu's colors (stencil) over a one-pixel black shadow (g_ttBitmap, v_ttf.cpp). The
   title (18 px and more) keeps its TrueType face.
2. The menu's column starts at 42% of the width (61% before) and the splash art fades out before it, so the
   wider pixel letters fit: "Resume Current Mission" is about 330 of the 352 pixels.
3. Disabled items and dim lines (150,150,150) instead of (96,96,96); the subtitle "ALIEN INVASION" without the
   letter spacing; the key hints name the pad's buttons ("A Select  B Back").
4. The hairline under the current item sits at the row's bottom.
usage: patch_ec7menutext.py <EC7Wolf tree>  (idempotent; run after patch_ec7text.py)"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel); s = open(p, encoding='utf-8', errors='replace', newline='').read(); crlf = '\r\n' in s
    for old, new in pairs:
        if crlf: old, new = old.replace('\n', '\r\n'), new.replace('\n', '\r\n')
        if new in s: continue
        if s.count(old) == 0: sys.exit(f'{rel}: not found:\n{old}')
        s = s.replace(old, new)
    open(p, 'w', encoding='utf-8', newline='').write(s)

edit('src/c7_menu.cpp', [
    ("\tconst double kLabelX  = 786.0 / kDesignW;\t// label column left edge\n"
     "\tconst double kValueX  = 1215.0 / kDesignW;\t// value column right edge\n"
     "\tconst double kFadeIn  = 0.38;\t// art fully opaque left of here\n"
     "\tconst double kFadeOut = 0.66;\t// fully black right of here\n",
     "#if defined(MISTER_HYBRID)\n"
     "\t// MiSTer (200/240 lines): a wider column for the game's pixel fonts (patch_ec7menutext.py)\n"
     "\tconst double kLabelX  = 0.42;\n"
     "\tconst double kValueX  = 0.97;\n"
     "\tconst double kFadeIn  = 0.20;\n"
     "\tconst double kFadeOut = 0.40;\n"
     "#else\n"
     "\tconst double kLabelX  = 786.0 / kDesignW;\t// label column left edge\n"
     "\tconst double kValueX  = 1215.0 / kDesignW;\t// value column right edge\n"
     "\tconst double kFadeIn  = 0.38;\t// art fully opaque left of here\n"
     "\tconst double kFadeOut = 0.66;\t// fully black right of here\n"
     "#endif\n"),
    ("\tconst int kDimR = 96, kDimG = 96, kDimB = 96;\n",
     "#if defined(MISTER_HYBRID)\n"
     "\tconst int kDimR = 150, kDimG = 150, kDimB = 150;\t// (96,96,96) vanished (patch_ec7menutext.py)\n"
     "#else\n"
     "\tconst int kDimR = 96, kDimG = 96, kDimB = 96;\n"
     "#endif\n"),
    ("\t\tg_ttXStretch = (SCREENWIDTH * 3 >= SCREENHEIGHT * 4 * 2) ? 2 : 1;\n",
     "\t\tg_ttXStretch = (SCREENWIDTH * 3 >= SCREENHEIGHT * 4 * 2) ? 2 : 1;\n"
     "\t\tg_ttBitmap = SCREENHEIGHT <= 240;\n"),
    # every path draws after LoadFonts(), not all of them after SetTextStretch()
    ("\t\treturn g_regular != NULL && g_bold != NULL;\n\t}\n",
     "#if defined(MISTER_HYBRID)\n"
     "\t\tSetTextStretch();\n"
     "#endif\n"
     "\t\treturn g_regular != NULL && g_bold != NULL;\n\t}\n"),
    # the subtitle and the hairline under the title moved down (the pixel font is taller than the 4 px face was)
    ("\t\tV_TTDrawText(g_regular, TextPx(13), labelX + Scaled(3), ty + Scaled(62),\n",
     "#if defined(MISTER_HYBRID)\n"
     "\t\tV_TTDrawText(g_regular, TextPx(13), labelX + Scaled(3), ty + Scaled(64),\n"
     "#else\n"
     "\t\tV_TTDrawText(g_regular, TextPx(13), labelX + Scaled(3), ty + Scaled(62),\n"
     "#endif\n"),
    ("\t\tDrawRule(labelX, ty + Scaled(88), ruleW, Scaled(2));\n",
     "#if defined(MISTER_HYBRID)\n"
     "\t\tDrawRule(labelX, ty + Scaled(108), ruleW, Scaled(2));\n"
     "#else\n"
     "\t\tDrawRule(labelX, ty + Scaled(88), ruleW, Scaled(2));\n"
     "#endif\n"),
    ("\t\t\t\"A L I E N   I N V A S I O N\", kDimR, kDimG, kDimB);\n",
     "#if defined(MISTER_HYBRID)\n"
     "\t\t\t\"ALIEN INVASION\", kDimR, kDimG, kDimB);\n"
     "#else\n"
     "\t\t\t\"A L I E N   I N V A S I O N\", kDimR, kDimG, kDimB);\n"
     "#endif\n"),
    ("\t\t\tscreen->Clear(labelX, y + rowStep - Scaled(12),\n\t\t\t\tlabelX + ruleW, y + rowStep - Scaled(12) + 1,\n",
     "#if defined(MISTER_HYBRID)\n"
     "\t\t\tconst int ruleGap = 1;\n"
     "#else\n"
     "\t\t\tconst int ruleGap = Scaled(12);\n"
     "#endif\n"
     "\t\t\tscreen->Clear(labelX, y + rowStep - ruleGap,\n\t\t\t\tlabelX + ruleW, y + rowStep - ruleGap + 1,\n"),
    ("\t\t\t\"ENTER  Select      ESC  Back      F12  Restore Defaults\" :\n"
     "\t\t\t\"ENTER  Select      ESC  Back\", kDimR, kDimG, kDimB);\n",
     "#if defined(MISTER_HYBRID)\n"
     "\t\t\t\"A  Select    B  Back    F12  Defaults\" :\n"
     "\t\t\t\"A  Select    B  Back\", kDimR, kDimG, kDimB);\n"
     "#else\n"
     "\t\t\t\"ENTER  Select      ESC  Back      F12  Restore Defaults\" :\n"
     "\t\t\t\"ENTER  Select      ESC  Back\", kDimR, kDimG, kDimB);\n"
     "#endif\n"),
])

edit('src/v_ttf.h', [
    ("extern int g_ttXStretch;\n",
     "extern int g_ttXStretch;\n"
     "// MiSTer: text under 14 px in the game's pixel fonts (patch_ec7menutext.py)\n"
     "extern int g_ttBitmap;\n"),
])

edit('src/v_ttf.cpp', [
    ("int g_ttXStretch = 1;\n", "int g_ttXStretch = 1;\nint g_ttBitmap = 0;\n"),
    ("#include \"stb_truetype.h\"\n",
     "#include \"stb_truetype.h\"\n"
     "\n"
     "#if defined(MISTER_HYBRID)\n"
     "#include \"v_font.h\"\n"
     "// MiSTer: the game's own pixel font for a size under 14 px (patch_ec7menutext.py), NULL for TrueType\n"
     "static FFont *BitmapFont(int pixelHeight)\n"
     "{\n"
     "\tif(!g_ttBitmap || pixelHeight >= 14)\n"
     "\t\treturn NULL;\n"
     "\tFFont *f = pixelHeight >= 10 ? BigFont : SmallFont;\n"
     "\treturn f != NULL ? f : (BigFont != NULL ? BigFont : SmallFont);\n"
     "}\n"
     "#endif\n"),
    ("\tif(font == NULL || !font->IsOk())\n\t\treturn 0;\n\treturn font->GetSize(pixelHeight)->ascent;\n",
     "#if defined(MISTER_HYBRID)\n"
     "\tif(FFont *bf = BitmapFont(pixelHeight))\n"
     "\t\treturn bf->GetHeight();\n"
     "#endif\n"
     "\tif(font == NULL || !font->IsOk())\n\t\treturn 0;\n\treturn font->GetSize(pixelHeight)->ascent;\n"),
    ("\tif(font == NULL || !font->IsOk() || text == NULL)\n\t\treturn 0;\n",
     "#if defined(MISTER_HYBRID)\n"
     "\tif(FFont *bf = BitmapFont(pixelHeight))\n"
     "\t\treturn text != NULL ? bf->StringWidth(text) * (g_ttXStretch > 1 ? g_ttXStretch : 1) : 0;\n"
     "#endif\n"
     "\tif(font == NULL || !font->IsOk() || text == NULL)\n\t\treturn 0;\n"),
    ("\tif(font == NULL || !font->IsOk() || text == NULL || screen == NULL)\n\t\treturn;\n",
     "#if defined(MISTER_HYBRID)\n"
     "\tif(FFont *bf = BitmapFont(pixelHeight))\n"
     "\t{\n"
     "\t\tif(text == NULL || screen == NULL)\n"
     "\t\t\treturn;\n"
     "\t\t// each font pixel g_ttXStretch wide: drawn on a virtual screen that much narrower\n"
     "\t\tconst int xs = g_ttXStretch > 1 ? g_ttXStretch : 1;\n"
     "\t\tconst int vw = screen->GetWidth() / xs, vh = screen->GetHeight();\n"
     "\t\tscreen->DrawText(bf, CR_UNTRANSLATED, x / xs + 1, y + 1, text, DTA_VirtualWidth, vw,\n"
     "\t\t\tDTA_VirtualHeight, vh, DTA_FillColor, MAKERGB(0, 0, 0), TAG_DONE);\n"
     "\t\tscreen->DrawText(bf, CR_UNTRANSLATED, x / xs, y, text, DTA_VirtualWidth, vw,\n"
     "\t\t\tDTA_VirtualHeight, vh, DTA_FillColor, MAKERGB(r, g, b), TAG_DONE);\n"
     "\t\treturn;\n"
     "\t}\n"
     "#endif\n"
     "\tif(font == NULL || !font->IsOk() || text == NULL || screen == NULL)\n\t\treturn;\n"),
])
print('patch_ec7menutext: done')
