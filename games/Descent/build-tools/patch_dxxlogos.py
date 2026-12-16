"""Descent / Descent II (DXX-Rebirth) on the MiSTer: the company and bundler screens at start are skipped, the game's own
title and story stay (QOL.txt "Auto skip all game Manufacturer, Developer or Publisher startup animations, keep all game
story start up animations", Jess, 2026-12-16). show_titles leaves out, in Descent: the Interplay screen (iplogo1 /
the Mac ones) and the Parallax logo (logo.pcx); descent.pcx (the title) stays. In Descent II: the bundler screens and
films (pre_i, oem) and the Interplay / Parallax logos of the no-intro case; the intro film (the story) stays.
DXX_LOGO=1 in the game's environment brings them back. WindyCityJess, written with AI assistance, 2026-12-16.
Idempotent. usage: patch_dxxlogos.py <dxxrebirth tree>"""
import os, sys
TAG = 'patch_dxxlogos.py'
p = os.path.join(sys.argv[1], 'similar', 'main', 'titles.cpp')
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
if TAG in s:
    print('titles.cpp already'); sys.exit(0)

def rep(old, new):
    global s
    old, new = old.replace('\n', nl), new.replace('\n', nl)
    assert s.count(old) == 1, (old[:60], s.count(old))
    s = s.replace(old, new)

HELPER = ('// MiSTer: the company and bundler screens skipped at start; DXX_LOGO=1 brings them back (' + TAG + ')\n'
          'static bool mister_logos()\n{\n'
          '#if DXX_USE_MISTER_HYBRID\n'
          '\tconst char *e = getenv("DXX_LOGO");\n'
          '\treturn e && atoi(e);\n'
          '#else\n\treturn true;\n#endif\n}\n\n')
rep('void show_titles(void)\n{\n', HELPER + 'void show_titles(void)\n{\n')
# Descent 1: Interplay screen and Parallax logo
rep('\tif (PlayMovie({}, "starta.mve", play_movie_warn_missing::verbose) == movie_play_status::skipped)\n\t{\n',
    '\tif (mister_logos() && PlayMovie({}, "starta.mve", play_movie_warn_missing::verbose) == movie_play_status::skipped)\n\t{\n')
rep('\t\tshow_title_screen((resolution_at_least_640_480 && PHYSFS_exists(logo_hires_pcx)) ? logo_hires_pcx : "logo.pcx", title_load_location::from_hog_only);\n',
    '\t\tif (mister_logos())\n'
    '\t\t\tshow_title_screen((resolution_at_least_640_480 && PHYSFS_exists(logo_hires_pcx)) ? logo_hires_pcx : "logo.pcx", title_load_location::from_hog_only);\n')
# Descent 2: bundler screens, logos of the no-intro case, OEM screens
rep('\t{       //show bundler screens\n\t\tconst auto played = PlayMovie({}, "pre_i.mve", play_movie_warn_missing::verbose);\n',
    '\tif (mister_logos())\n\t{       //show bundler screens\n\t\tconst auto played = PlayMovie({}, "pre_i.mve", play_movie_warn_missing::verbose);\n')
rep('\t\t\tcon_puts(CON_DEBUG, "Showing logo screens...");\n\n\t\t\tshow_first_found_title_screen(\n\t\t\t\thiresmode ? "iplogo1b.pcx" : "iplogo1.pcx", // OEM\n',
    '\t\t\tcon_puts(CON_DEBUG, "Showing logo screens...");\n\n\t\t\tif (mister_logos())\n\t\t\tshow_first_found_title_screen(\n\t\t\t\thiresmode ? "iplogo1b.pcx" : "iplogo1.pcx", // OEM\n')
rep('\t\t\tshow_first_found_title_screen(\n\t\t\t\thiresmode ? "logob.pcx" : "logo.pcx", // OEM\n',
    '\t\t\tif (mister_logos())\n\t\t\tshow_first_found_title_screen(\n\t\t\t\thiresmode ? "logob.pcx" : "logo.pcx", // OEM\n')
rep('\t{       //show bundler movie or screens\n',
    '\tif (mister_logos())\n\t{       //show bundler movie or screens\n')
open(p, 'w', encoding='utf-8', newline='').write(s)
print('titles.cpp patched')
