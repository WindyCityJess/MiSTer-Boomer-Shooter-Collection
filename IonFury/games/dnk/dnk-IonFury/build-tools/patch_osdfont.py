"""EDuke32 MiSTer (2026-11-19): the console's character cell is the size of the small font's 'A'
tile (STARTALPHANUM + 32); a game whose ART has no such tile (Electric Highways) made
dukeConsoleGetColumnWidth divide by zero at the first video mode set (SIGFPE, found with
patch_sigpc.py's crash lines). The cell falls back to 8x8 when the tile has no size.
usage: patch_osdfont.py <eduke32 tree>  (idempotent)"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'source/duke3d/src/osdfuncs.cpp'); s = open(p, encoding='utf-8', newline='').read()
old = '''#define OSDCHAR_WIDTH (tilesiz[STARTALPHANUM + 'A' - '!'].x)
#define OSDCHAR_HEIGHT (tilesiz[STARTALPHANUM + 'A' - '!'].y + 1)'''
new = '''// MiSTer: a game whose ART has no 'A' of the small font (Electric Highways) divided by zero here
#define OSDCHAR_WIDTH (tilesiz[STARTALPHANUM + 'A' - '!'].x > 0 ? tilesiz[STARTALPHANUM + 'A' - '!'].x : 8)
#define OSDCHAR_HEIGHT (tilesiz[STARTALPHANUM + 'A' - '!'].y > 0 ? tilesiz[STARTALPHANUM + 'A' - '!'].y + 1 : 9)'''
if new in s:
    print('already'); sys.exit()
assert s.count(old) == 1, 'OSDCHAR defines not found'
s = s.replace(old, new); open(p, 'w', encoding='utf-8', newline='').write(s); print('patched osdfuncs.cpp')
