"""Witchaven (2026-11-19, Jess: "Press / for settings is wrapped around the screen, it should
be right aligned"): the title menu's settings prompt is placed from the right edge with 8 pixels
a character, but in the core's 640x200/640x240 modes printext256 draws every font column two
pixels wide (patch_text.py), so the text ran off the right edge and wrapped. The width now
follows the font's scale in those modes.
usage: patch_whprompt.py <jfwhaven tree>  (idempotent)"""
import os, sys
root = sys.argv[1]
p = os.path.join(root, 'src/whmenu.c'); s = open(p, encoding='utf-8', errors='replace').read()
old = 'xdim-(svgaxoff>>16)-8*sizeof(settingsstr)-18'
new = 'xdim-(svgaxoff>>16)-((xdim == 640 && ydim <= 240) ? 16 : 8)*(int)(sizeof(settingsstr)-1)-18'
if new in s:
    print('already')
else:
    assert s.count(old) == 2, s.count(old)
    open(p, 'w', encoding='utf-8', newline='\n').write(s.replace(old, new)); print('patched whmenu.c (settings prompt right-aligned)')
