"""Electric Highways on the MiSTer: an OPTIONS item in the game's own menu (Jess, 2026-12-16).

The game's menu (the title's, actor GAME_SPRITE in AGAME_SPRITE_LOADGAME2, and the in-game one, actor MENU_SPRITE)
had five items: CONTINUE / NEW GAME, LOAD GAME, INVERT AIM, EDUKE32 CREDITS, QUIT. The game takes Esc for its own
menu, so EDuke32's menus (Display Setup with view bob, weapon sway, screen shake and flashes; sound; controls) were
out of reach. OPTIONS, between INVERT AIM and EDUKE32 CREDITS, opens EDuke32's Options page (cmenu 202, as LOAD GAME
opens EDuke32's load check with cmenu 1000); leaving it (back from the Options page) closes EDuke32's menu and the
game's own menu is there again (EVENT_CHANGEMENU turns the step back to EDuke32's main menu into a close).
The six items are 24 lines apart instead of 30 (text at y 40, 64, 88, 112, 136, 160; the pointer's boxes and the
d-pad stops of patch_ehmenu.py's ehnav_step moved with them).
Run after patch_ehmenu.py and patch_ehmenua.py. Edits the set's DEFS.CON, SCREEN.CON and GAME.CON. Idempotent.
WindyCityJess, written with AI assistance, 2026-12-16.   usage: patch_ehoptions.py <set folder>"""
import os, sys
setdir = sys.argv[1]
TAG = 'patch_ehoptions.py'


def edit(name, pairs):
    p = os.path.join(setdir, name)
    s = open(p, encoding='latin1', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    if TAG in s:
        print(name, 'already'); return
    for old, new, count in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        assert s.count(old) == count, '%s: %r x%d (want %d)' % (name, old[:70], s.count(old), count)
        s = s.replace(old, new)
    open(p, 'w', encoding='latin1', newline='').write(s)
    print(name, 'patched')


edit('DEFS.CON', [
    ('gamevar myz 0 0\n', 'gamevar myz 0 0\ngamevar EH_OPTB 20 0   // MiSTer (' + TAG + '): OPTIONS item brightness\n'
     'gamevar EH_OPTS 0 0   // EDuke32\'s Options page opened from the game\'s menu\n', 1),
])

# the first version put its mark after the quote, which then read OPTIONS //MISTER (...): fixed in place
p = os.path.join(setdir, 'SCREEN.CON'); s = open(p, encoding='latin1', newline='').read()
bad = 'definequote 900       @OPTIONS   // MiSTer (' + TAG + ')'
if bad in s:
    s = s.replace(bad, '// MiSTer (' + TAG + '): the OPTIONS item' + ('\r\n' if '\r\n' in s else '\n') + 'definequote 900       @OPTIONS')
    open(p, 'w', encoding='latin1', newline='').write(s); print('SCREEN.CON: quote fixed')

edit('SCREEN.CON', [
    # (a quote takes the rest of its line: the mark goes on a line of its own)
    ('definequote 344       @CONTINUE', 'definequote 344       @CONTINUE\n// MiSTer (' + TAG + '): the OPTIONS item\ndefinequote 900       @OPTIONS', 1),
    (' 320 70 274 ', ' 320 64 274 ', 2),
    (' 320 70 275 ', ' 320 64 275 ', 2),
    (' 320 100 129 ', ' 320 88 129 ', 2),
    (' 320 100 130 ', ' 320 88 130 ', 2),
    (' 320 100 131 ', ' 320 88 131 ', 2),
    (' 320 100 132 ', ' 320 88 132 ', 2),
    ('gametextz 4870 320 130 343 TEXTBRIGHTNESS4',
     'gametextz 4870 320 112 900 EH_OPTB pal 0 0 0 xdim ydim 50000\ngametextz 4870 320 136 343 TEXTBRIGHTNESS4', 2),
])

# the item's block, in the chain of else-ifs, before EDUKE32 CREDITS; the pointer box is LOAD GAME's width
OPT = '''//options (MiSTer, ''' + TAG + '''): EDuke32's Options page
ifvarg mousex 6815744 ifvarg mousey 6569984 ifvarl mousex 13959168 ifvarl mousey 7454720 ifvare PRESS_VAR 0
{
setvar TEXTBRIGHTNESS 20
ifvare SAVEDGAME_VAR 1 setvar TEXTBRIGHTNESS2 20 else setvar TEXTBRIGHTNESS2 28
setvar TEXTBRIGHTNESS33 20
setvar TEXTBRIGHTNESS4 20
setvar TEXTBRIGHTNESS5 20
setvar EH_OPTB 0

ifvare COUNTER 0 { setvar COUNTER 1  globalsound SOUND8 }
ifvare EH_A 1 ifvare PRESS_VAR 0 {
globalsound SOUND9 setvar PRESS_VAR 1 setvar EH_OPTS 1
cmenu 202 setplayer[THISACTOR].gm 1
}
}

else

//eduke 32 credits
'''
NAV_OLD = '''setvar EH_ITEM 4
ifvarl mousey 9191424 setvar EH_ITEM 3
ifvarl mousey 7241728 setvar EH_ITEM 2
ifvarl mousey 5259264 setvar EH_ITEM 1
ifvarl mousey 3309568 setvar EH_ITEM 0
addvarvar EH_ITEM EH_DIR
ifvarl EH_ITEM 0 setvar EH_ITEM 4
ifvarg EH_ITEM 4 setvar EH_ITEM 0
'''
NAV_NEW = '''setvar EH_ITEM 5   // MiSTer (''' + TAG + '''): six items, 24 lines apart
ifvarl mousey 9371648 setvar EH_ITEM 4
ifvarl mousey 7798784 setvar EH_ITEM 3
ifvarl mousey 6225920 setvar EH_ITEM 2
ifvarl mousey 4653056 setvar EH_ITEM 1
ifvarl mousey 3080192 setvar EH_ITEM 0
addvarvar EH_ITEM EH_DIR
ifvarl EH_ITEM 0 setvar EH_ITEM 5
ifvarg EH_ITEM 5 setvar EH_ITEM 0
'''
STOPS_OLD = '''ifvare EH_ITEM 0 setvar mousey 2310144
ifvare EH_ITEM 1 setvar mousey 4276224
ifvare EH_ITEM 2 setvar mousey 6242304
ifvare EH_ITEM 3 setvar mousey 8241152
ifvare EH_ITEM 4 setvar mousey 10174464
'''
STOPS_NEW = '''ifvare EH_ITEM 0 setvar mousey 2293760
ifvare EH_ITEM 1 setvar mousey 3866624
ifvare EH_ITEM 2 setvar mousey 5439488
ifvare EH_ITEM 3 setvar mousey 7012352
ifvare EH_ITEM 4 setvar mousey 8585216
ifvare EH_ITEM 5 setvar mousey 10158080
'''
EVENT = '''

// MiSTer (''' + TAG + '''): back from EDuke32's Options page (to its main menu) closes EDuke32's menu: the game's own
// menu, which opened it, is there again
onevent EVENT_CHANGEMENU
ifvare EH_OPTS 1
{
ifvare RETURN 0 { setvar RETURN -2 setvar EH_OPTS 0 }
ifvare RETURN 50 { setvar RETURN -2 setvar EH_OPTS 0 }
}
endevent
'''
p = os.path.join(setdir, 'GAME.CON')
s = open(p, encoding='latin1', newline='').read()
if TAG in s:
    print('GAME.CON already')
else:
    nl = '\r\n' if '\r\n' in s else '\n'
    for old, new, count in [
            ('ifvarg mousey 3866624 ifvarl mousex 13959168 ifvarl mousey 4685824', 'ifvarg mousey 3424256 ifvarl mousex 13959168 ifvarl mousey 4308992', 2),
            ('ifvarg mousey 5832704 ifvarl mousex 15400960 ifvarl mousey 6651904', 'ifvarg mousey 4997120 ifvarl mousex 15400960 ifvarl mousey 5881856', 2),
            ('ifvarg mousey 7831552 ifvarl mousex 15990784 ifvarl mousey 8650752', 'ifvarg mousey 8142848 ifvarl mousex 15990784 ifvarl mousey 9027584', 2),
            ('//eduke 32 credits\n', OPT, 2),
            ('//continue\n', 'setvar EH_OPTB 20\n//continue\n', 1),
            ('//new game\n', 'setvar EH_OPTB 20\n//new game\n', 1),
            (NAV_OLD, NAV_NEW, 1),
            (STOPS_OLD, STOPS_NEW, 1)]:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        assert s.count(old) == count, 'GAME.CON: %r x%d (want %d)' % (old[:70], s.count(old), count)
        s = s.replace(old, new)
    s = s.rstrip() + EVENT.replace('\n', nl)
    open(p, 'w', encoding='latin1', newline='').write(s)
    print('GAME.CON patched')

# EDuke32's own menu fonts are empty tiles in this game's art (it draws its menus with its own font, tile 4870),
# so the Options page opened above was there but invisible. Copy the game's font into EDuke32's three fonts' empty
# tiles: STARTALPHANUM (2822, the small font), BIGALPHANUM (2940, the menu font, digits at 2930) and its marks;
# lower case uses the upper-case letters (the game's font has none). Into the mister def module (pack_art.py
# writes it, and runs this script again afterwards).
GAMEFONT, START, BIG = 4870, 2822, 2940
FONT_TAG = '// MiSTer (' + TAG + '): EDuke32\'s menu fonts from the game\'s font'
dp = os.path.join(setdir, 'mister', 'ehighways_mister.def')
if os.path.isfile(dp):
    ds = open(dp, encoding='latin1', newline='').read()
    if FONT_TAG in ds:
        print('ehighways_mister.def already')
    else:
        g = lambda c: GAMEFONT + ord(c.upper()) - ord('!')
        pairs = [(START + i, g(chr(ord('!') + i))) for i in range(94) if not ('a' <= chr(ord('!') + i) <= 'z')]
        pairs += [(START + ord(c) - ord('!'), g(c)) for c in 'abcdefghijklmnopqrstuvwxyz']
        pairs += [(BIG - 10 + i, g(chr(ord('0') + i))) for i in range(10)]
        pairs += [(BIG + i, g(chr(ord('A') + i))) for i in range(26)]
        pairs += [(BIG + 26 + i, g(chr(ord('A') + i))) for i in range(26)]
        pairs += [(BIG - 11, g('-')), (3002, g('.')), (3003, g(',')), (3004, g('!')), (3005, g('?')),
                  (3006, g(';')), (3007, g(':')), (BIG + 68, g('/')), (BIG + 69, g('%')), (3022, g("'"))]
        nl = '\r\n' if '\r\n' in ds else '\n'
        block = nl + FONT_TAG + nl + nl.join('copytile %d { tile %d }' % p for p in pairs) + nl
        open(dp, 'w', encoding='latin1', newline='').write(ds.rstrip() + nl + block)
        print('ehighways_mister.def: %d font tiles' % len(pairs))
else:
    print('no mister/ehighways_mister.def (run pack_art.py first): the Options page will be invisible')

# The game draws its own menu every frame; while EDuke32's Options pages are open it showed through them. Darken
# the screen under EDuke32's menu (EVENT_DISPLAYMENU runs before the menu is drawn) with the game's own
# translucent box, twice, while EH_OPTS is set.
BG_TAG = '// MiSTer (' + TAG + '): a dark box under EDuke32\'s Options pages'
p = os.path.join(setdir, 'GAME.CON')
s = open(p, encoding='latin1', newline='').read()
if BG_TAG in s:
    print('GAME.CON background already')
else:
    nl = '\r\n' if '\r\n' in s else '\n'
    old = 'onevent EVENT_DISPLAYMENU' + nl + 'endevent'
    assert s.count(old) == 1, 'GAME.CON: EVENT_DISPLAYMENU x%d' % s.count(old)
    new = nl.join(['onevent EVENT_DISPLAYMENU', BG_TAG, 'ifvare EH_OPTS 1',
                   '{', 'rotatesprite 160 100 200000 0 3280 0 4 0 0 0 xdim ydim',
                   'rotatesprite 160 100 200000 0 3280 0 4 0 0 0 xdim ydim', '}', 'endevent'])
    open(p, 'w', encoding='latin1', newline='').write(s.replace(old, new))
    print('GAME.CON: background under the Options pages')

# Leaving the Options pages: the game opens EDuke32's menus with gm = MODE_MENU alone (as LOAD GAME does), and
# EDuke32 refuses to close a menu while no game mode is set, so "close" left the Options page on screen and the
# next Back went on to EDuke32's own main menu. Keep the player's gm from before OPTIONS and put it back on the way
# out, then close.
GM_TAG = 'EH_GMSAVE'
p = os.path.join(setdir, 'DEFS.CON')
s = open(p, encoding='latin1', newline='').read()
if GM_TAG not in s:
    nl = '\r\n' if '\r\n' in s else '\n'
    old = 'gamevar EH_OPTS 0 0'
    assert s.count(old) == 1
    s = s.replace(old, 'gamevar EH_GMSAVE 0 0   // MiSTer (' + TAG + '): the player\'s gm before OPTIONS' + nl + old)
    open(p, 'w', encoding='latin1', newline='').write(s)
    print('DEFS.CON: EH_GMSAVE')
p = os.path.join(setdir, 'GAME.CON')
s = open(p, encoding='latin1', newline='').read()
if GM_TAG not in s:
    old_open = 'cmenu 202 setplayer[THISACTOR].gm 1'
    assert s.count(old_open) == 2, 'GAME.CON: OPTIONS x%d' % s.count(old_open)
    s = s.replace(old_open, 'getplayer[THISACTOR].gm EH_GMSAVE cmenu 202 setplayer[THISACTOR].gm 1')
    for r in ('0', '50'):
        old = 'ifvare RETURN %s { setvar RETURN -2 setvar EH_OPTS 0 }' % r
        assert s.count(old) == 1, 'GAME.CON: %r' % old
        s = s.replace(old, 'ifvare RETURN %s { setplayer[THISACTOR].gm EH_GMSAVE setvar RETURN -2 setvar EH_OPTS 0 }' % r)
    open(p, 'w', encoding='latin1', newline='').write(s)
    print('GAME.CON: gm kept and put back')
else:
    print('GAME.CON gm already')

# The game's font is 16 pixels wide where Duke's menu fonts are about 12, so long lines ran into their values
# ("ASPECT RATIO:" into "STRETCHED", claude-qol 2026-12-16). Replace the copytile block above with art files of the
# same glyphs narrowed to three quarters of their width (nearest column), in the tiles of EDuke32's fonts.
FONT2_TAG = '// MiSTer (' + TAG + '): EDuke32\'s menu fonts, the game\'s font narrowed'
import glob
import struct


def read_art(folder):
    tiles = {}
    for f in sorted(glob.glob(os.path.join(folder, 'TILES*.ART'))):
        d = open(f, 'rb').read()
        _, _, a, b = struct.unpack_from('<4i', d, 0)
        n = b - a + 1
        xs = struct.unpack_from('<%dh' % n, d, 16)
        ys = struct.unpack_from('<%dh' % n, d, 16 + 2 * n)
        pic = struct.unpack_from('<%dI' % n, d, 16 + 4 * n)
        o = 16 + 8 * n
        for i in range(n):
            size = xs[i] * ys[i]
            if size > 0:
                tiles[a + i] = (xs[i], ys[i], pic[i], d[o:o + size])
            o += size
    return tiles


def write_art(path, first, last, tiles):
    n = last - first + 1
    xs, ys, pics, data = [], [], [], b''
    for t in range(first, last + 1):
        w, h, pic, px = tiles.get(t, (0, 0, 0, b''))
        xs.append(w); ys.append(h); pics.append(pic); data += px
    open(path, 'wb').write(struct.pack('<4i', 1, 0, first, last) + struct.pack('<%dh' % n, *xs) +
                           struct.pack('<%dh' % n, *ys) + struct.pack('<%dI' % n, *pics) + data)


def narrow(tile):
    w, h, pic, px = tile
    nw = max(1, (w * 3 + 2) // 4)
    cols = [px[(x * w // nw) * h:(x * w // nw) * h + h] for x in range(nw)]
    return (nw, h, pic, b''.join(cols))


if os.path.isfile(dp):
    ds = open(dp, encoding='latin1', newline='').read()
    if FONT2_TAG in ds:
        print('ehighways_mister.def narrowed font already')
    else:
        art = read_art(setdir)
        g = lambda c: GAMEFONT + ord(c.upper()) - ord('!')
        want = {}
        want.update({START + i: g(chr(ord('!') + i)) for i in range(94)})
        want.update({BIG - 10 + i: g(chr(ord('0') + i)) for i in range(10)})
        want.update({BIG + i: g(chr(ord('A') + i)) for i in range(26)})
        want.update({BIG + 26 + i: g(chr(ord('A') + i)) for i in range(26)})
        want.update({BIG - 11: g('-'), 3002: g('.'), 3003: g(','), 3004: g('!'), 3005: g('?'), 3006: g(';'),
                     3007: g(':'), BIG + 68: g('/'), BIG + 69: g('%'), 3022: g("'")})
        new = {dst: narrow(art[src]) for dst, src in want.items() if src in art}
        os.makedirs(os.path.join(setdir, 'mister', 'art'), exist_ok=True)
        files = [('ehmenu_small.art', START, START + 93), ('ehmenu_big.art', BIG - 11, BIG + 69),
                 ('ehmenu_apos.art', 3022, 3022)]
        for name, a, b in files:
            write_art(os.path.join(setdir, 'mister', 'art', name), a, b, new)
        nl = '\r\n' if '\r\n' in ds else '\n'
        if FONT_TAG in ds:   # drop the copytile block
            i = ds.index(FONT_TAG)
            j = ds.find(nl + nl, i)
            ds = ds[:i] + (ds[j + len(nl) * 2:] if j >= 0 else '')
        ds = ds.rstrip() + nl + FONT2_TAG + nl + nl.join('artfile { file "mister/art/%s" }' % f[0] for f in files) + nl
        open(dp, 'w', encoding='latin1', newline='').write(ds)
        print('ehighways_mister.def: %d narrowed font tiles in %d art files' % (len(new), len(files)))
