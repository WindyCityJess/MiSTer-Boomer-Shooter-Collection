"""Extreme Paintbrawl on EDuke32 (MiSTer, 2026-11-19): the loose files that make the game draw.

The GRP's scripts number the player sprite, the font and a few other things the DOS exe's
way (APLAYER 532, the big font at 1025 in its own A-Z,1-9,0,!..  order) and have no art at
all for what EDuke32 draws itself: its small font, menu font, HUD digits, menu screen and
cursor, status bar, crosshair, the pistol in hand. So, next to PAINTB.GRP in the set folder
(loose files win over the GRP):

  PAINT.CON   the GRP's script with "dynamicremap" as its first line (EDuke32 then takes the
              engine's tile numbers from the script's defines: APLAYER 532 and all) and a
              MiSTer block at the end: episode/skill names, Duke's standard quotes, the
              paint gun as weapon 1 (fires BLUESHOT, the game's own sound), BLUESHOT/REDSHOT
              as hitscan projectiles leaving paint splats
  DEFS.CON    the GRP's defines with the engine-drawn tiles pointed at TILES015.ART
  TILES015.ART  tiles 3840..4349: the small font and mini font (rendered), the big font from
              the game's 1025 glyphs in Duke's layout, HUD digits, menu screen/bar/logos/cursor
              from back24.bmp (the launcher's cover art) and tile 50, the pistol frames from
              tile 631 (the PGP marker), HUD icons from the hearts and the paintball, splats
  logos/PAINTBRAWL.png  the loader logo (lettering of back24.bmp) -> make_logo.py

usage: make_pbmister.py <game folder> <set folder>   (game folder: ExtremePaintbrawl/data, with engine/PAINTB.GRP, back24.bmp)"""
import os, struct, sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter

GAME, SET = sys.argv[1], sys.argv[2]
HERE = os.path.dirname(os.path.abspath(__file__))

# ---- the GRP
g = open(os.path.join(GAME, 'engine', 'PAINTB.GRP'), 'rb').read()
n = struct.unpack_from('<I', g, 12)[0]; off = 16 + 16 * n; files = {}
for i in range(n):
    nm, sz = struct.unpack_from('<12sI', g, 16 + 16 * i); nm = nm.rstrip(b'\0').decode('latin1')
    files[nm.upper()] = g[off:off + sz]; off += sz
# Head Games' v1.01/v1.91 patch (patches/pbfix/engine, the RTCM archive's PBPatch; WindyCityJess, 2026-12-04: "Apply these
# patches to paintbrawl", "Maps + v1.91 tuning"): its arenas replace the GRP's. Castle, Desert and Forest differ
# by a few sprites, Space is reworked (603 sectors, the GRP's 501); Urban is the same. They go next to the GRP in
# the set folder (loose files win), and the spawn points below are read from them. The patch's PAINT.CON is not
# taken whole (its AI is what make_pbgame.py replaced): only its numbers, below (V191).
PATCH = os.path.join(GAME, 'patches', 'pbfix', 'engine')
if not os.path.isdir(PATCH):   # the patches next to data/ (2026-12-05 layout: GAME is ExtremePaintbrawl/data)
    PATCH = os.path.join(GAME, '..', 'patches', 'pbfix', 'engine')
LOOSE_MAPS = set()   # the maps written next to the GRP (below, after the animated-tile remap)
if os.path.isdir(PATCH):
    for nm in sorted(os.listdir(PATCH)):
        if nm.lower() in ('castle.map', 'desert.map', 'forest.map', 'space.map'):
            files[nm.upper()] = open(os.path.join(PATCH, nm), 'rb').read()
            LOOSE_MAPS.add(nm.upper())
            print('v1.91 map', nm.lower())
PAL =[v * 4 for v in files['PALETTE.DAT'][:768]]
tiles = {}
for nm in sorted(files):
    if not nm.endswith('.ART'): continue
    d = files[nm]; ver, numt, ls, le = struct.unpack_from('<iiii', d, 0); cnt = le - ls + 1
    xs = struct.unpack_from('<%dh' % cnt, d, 16); ys = struct.unpack_from('<%dh' % cnt, d, 16 + 2 * cnt); p = 16 + 8 * cnt
    for i in range(cnt):
        w, h = xs[i], ys[i]
        if w and h: tiles[ls + i] = (w, h, d[p:p + w * h])
        p += w * h

def tile_rgba(t):
    """A GRP tile as RGBA (index 255 transparent)."""
    w, h, d = tiles[t]; px = bytearray(w * h)
    for x in range(w): px[x::w] = d[x * h:(x + 1) * h]
    im = Image.frombytes('P', (w, h), bytes(px)); im.putpalette(PAL)
    rgba = im.convert('RGBA'); a = Image.frombytes('L', (w, h), bytes(0 if v == 255 else 255 for v in px))
    rgba.putalpha(a); return rgba

# nearest palette index (never 255, the transparent one)
import math
_cache = {}
def nearest(rgb):
    if rgb in _cache: return _cache[rgb]
    r, g_, b = rgb; best, bd = 0, 1 << 30
    for i in range(255):
        pr, pg, pb = PAL[3 * i], PAL[3 * i + 1], PAL[3 * i + 2]
        dd = (pr - r) * (pr - r) + (pg - g_) * (pg - g_) + (pb - b) * (pb - b)
        if dd < bd: best, bd = i, dd
    _cache[rgb] = best; return best

def to_tile(rgba):
    """RGBA -> (w, h, column-major index bytes), alpha < 128 transparent."""
    rgba = rgba.convert('RGBA'); w, h = rgba.size; px = rgba.load(); out = bytearray(w * h)
    for x in range(w):
        for y in range(h):
            r, g_, b, a = px[x, y]
            out[x * h + y] = 255 if a < 128 else nearest((r, g_, b))
    return w, h, bytes(out)

new = {}   # tile number -> (w, h, bytes)
def put(t, rgba): new[t] = to_tile(rgba)
def blank(t): new[t] = (1, 1, b'\xff')

# ---- fonts
def font(size):
    try: return ImageFont.load_default(size=size)
    except TypeError: return ImageFont.load_default()

def glyph(ch, fnt, color, outline=(10, 10, 10), pad=1):
    l, t, r, b = fnt.getbbox(ch)
    w, h = max(1, r - l), max(1, b - t)
    im = Image.new('RGBA', (w + 2 * pad, h + 2 * pad), (0, 0, 0, 0)); dr = ImageDraw.Draw(im)
    for dx, dy in ((-1, 0), (1, 0), (0, -1), (0, 1)):
        dr.text((pad - l + dx, pad - t + dy), ch, font=fnt, fill=outline + (255,))
    dr.text((pad - l, pad - t), ch, font=fnt, fill=color + (255,))
    # keep the alpha crisp
    a = im.split()[3].point(lambda v: 255 if v >= 110 else 0); im.putalpha(a)
    return im

ASCII = [chr(c) for c in range(33, 127)]
# small font (STARTALPHANUM .. ENDALPHANUM): ASCII order, about 8 px tall, Duke's light grey
STARTALPHANUM = 3840
f_small = font(11)
for i, ch in enumerate(ASCII):
    put(STARTALPHANUM + i, glyph(ch, f_small, (220, 220, 220)))
ENDALPHANUM = STARTALPHANUM + len(ASCII) - 1       # 3933

# mini font (MINIFONT): ASCII order, tiny
MINIFONT = 4240
f_mini = font(8)
for i, ch in enumerate(ASCII):
    put(MINIFONT + i, glyph(ch, f_mini, (230, 230, 230), pad=0))

# big font from the game's 1025 glyphs: A-Z 1025-1050, 1-9 1051-1059, 0 1060, then
# ! @ # $ % ^ & * ( ) - = _ +  at 1061-1074
BIG = 3960                                          # 'A'; digits at BIG-10.., '-' at BIG-11
big_src = {}
for i in range(26): big_src[chr(65 + i)] = 1025 + i
for i in range(9): big_src[str(i + 1)] = 1051 + i
big_src['0'] = 1060
for i, ch in enumerate('!@#$%^&*()-=_+'): big_src[ch] = 1061 + i
RED = (176, 56, 12)
f_big = font(19)
def big_glyph(ch):
    if ch in big_src: return tile_rgba(big_src[ch])
    return glyph(ch, f_big, RED, outline=(28, 16, 28))
for i in range(10): put(BIG - 10 + i, big_glyph(str(i)))
for i in range(26): put(BIG + i, big_glyph(chr(65 + i))); put(BIG + 26 + i, big_glyph(chr(65 + i)))   # lowercase = upper
put(BIG - 11, big_glyph('-'))
BIGPERIOD, BIGCOMMA, BIGX_, BIGQ, BIGSEMI, BIGCOLIN, BIGAPPOS = range(4012, 4019)
for t, ch in ((BIGPERIOD, '.'), (BIGCOMMA, ','), (BIGX_, '!'), (BIGQ, '?'), (BIGSEMI, ';'), (BIGCOLIN, ':'), (BIGAPPOS, "'")):
    put(t, big_glyph(ch))
put(BIG + 68, big_glyph('/')); put(BIG + 69, big_glyph('%'))

# HUD digits (DIGITALNUM 0..9): the big digits at 60%
DIGITALNUM = 3936
for i in range(10):
    im = big_glyph(str(i)); put(DIGITALNUM + i, im.resize((max(1, im.width * 3 // 5), max(1, im.height * 3 // 5)), Image.LANCZOS))

# ---- screens from the cover art
cover = Image.open(os.path.join(GAME, 'back24.bmp')).convert('RGB')          # 800x600
scr = cover.resize((320, 240), Image.LANCZOS).crop((0, 20, 320, 220))
MENUSCREEN, LOADSCREEN, MENUBAR = 4140, 4180, 4141
put(MENUSCREEN, scr); put(LOADSCREEN, scr)
bar = Image.new('RGBA', (260, 16), (40, 36, 48, 255)); put(MENUBAR, bar)
# the lettering, white keyed out
let = cover.crop((80, 0, 730, 215)).convert('RGBA'); lp = let.load()
for y in range(let.height):
    for x in range(let.width):
        r, g_, b, a = lp[x, y]
        if r > 225 and g_ > 225 and b > 225: lp[x, y] = (r, g_, b, 0)
DUKENUKEM, THREEDEE, INGAMEDUKETHREEDEE = 4142, 4143, 4144
logo_menu = let.resize((240, 240 * let.height // let.width), Image.LANCZOS)
put(DUKENUKEM, logo_menu); blank(THREEDEE)
put(INGAMEDUKETHREEDEE, let.resize((160, 160 * let.height // let.width), Image.LANCZOS))

# ---- cursor, widgets
SPINNINGNUKEICON = 4150
ball = tile_rgba(638)
for i in range(7): put(SPINNINGNUKEICON + i, ball)
SELECTDIR = 4170
arrow = Image.new('RGBA', (8, 8), (0, 0, 0, 0)); ImageDraw.Draw(arrow).polygon([(1, 1), (7, 4), (1, 7)], fill=(220, 220, 220, 255))
put(SELECTDIR, arrow); put(SELECTDIR + 1, arrow.transpose(Image.FLIP_LEFT_RIGHT))
SLIDEBAR = 4172
sb = Image.new('RGBA', (74, 10), (30, 30, 30, 255)); ImageDraw.Draw(sb).rectangle([0, 0, 73, 9], outline=(160, 160, 160, 255)); put(SLIDEBAR, sb)
knob = Image.new('RGBA', (8, 8), (200, 200, 200, 255)); put(SLIDEBAR + 1, knob)
TEXTBOX = 4174
tb = Image.new('RGBA', (120, 14), (30, 30, 30, 255)); ImageDraw.Draw(tb).rectangle([0, 0, 119, 13], outline=(160, 160, 160, 255)); put(TEXTBOX, tb)
WINDOWBORDER1, WINDOWBORDER2 = 4175, 4176; blank(WINDOWBORDER1); blank(WINDOWBORDER2)
BIGFNTCURSOR, SMALLFNTCURSOR = 4198, 4199
put(BIGFNTCURSOR, Image.new('RGBA', (10, 18), (220, 220, 220, 255))); put(SMALLFNTCURSOR, Image.new('RGBA', (5, 8), (220, 220, 220, 255)))
MENUPLAYER, INVENTORYBOX = 4196, 4197; blank(MENUPLAYER); blank(INVENTORYBOX)
# the arenas' sky is tile 80 = Duke's MOONSKY1, the outer-space sky: EDuke32 kills a player under it (actors.h
# G_CheckForSpaceCeiling/Floor, 'player killed by space sector!'); the two space names move to blank tiles
MOONSKY1_, BIGORBIT1_ = 4186, 4187; blank(MOONSKY1_); blank(BIGORBIT1_)

# ---- HUD
BOTTOMSTATUSBAR = 4185
put(BOTTOMSTATUSBAR, Image.new('RGBA', (320, 32), (36, 36, 44, 255)))
COLA, SHIELD, AMMO = 4190, 4191, 4192
heart = tile_rgba(651); put(COLA, heart.resize((20, 20), Image.LANCZOS))
blank(SHIELD)
put(AMMO, ball.resize((26, 24), Image.LANCZOS))
CROSSHAIR = 11
# paint splats (decals): blue for BLUESHOT, red for REDSHOT; BIGHOLE too
def splat(color, seed):
    import random
    rnd = random.Random(seed); im = Image.new('RGBA', (24, 24), (0, 0, 0, 0)); dr = ImageDraw.Draw(im)
    dr.ellipse([6, 6, 17, 17], fill=color + (255,))
    for _ in range(9):
        x, y = rnd.randint(2, 19), rnd.randint(2, 19); r = rnd.randint(1, 3)
        dr.ellipse([x - r, y - r, x + r, y + r], fill=color + (255,))
    return im
SPLATBLUE, SPLATRED = 4195, 4194
put(SPLATBLUE, splat((40, 70, 220), 1)); put(SPLATRED, splat((210, 30, 30), 2))
PLAYERSHOT = 4193   # the player's own paintball: the bots' BLUESHOT hurts nobody (friendly fire)
put(PLAYERSHOT, ball)
# the engine inserts every hitscan's impact sprite as SHOTSPARK1 (Proj_InsertShotspark), xrepeat 10/24; the
# game's DEFS.CON left it at Duke's 2595, a player picture in PAINTB.GRP, so each hit drew a mini player
SHOTSPARK = 4189
put(SHOTSPARK, ball)
# the bots' paintball at each other (make_pbgame.py pb_botfire): a flying projectile the script aims, since an
# actor's shot is aimed at the human by the engine; and the splash it leaves where it lands
BOTBALL, BOTSPLASH = 4198, 4199   # (4190/4191 until 2026-11-24: COLA's and SHIELD's tiles, the HUD's health icon was a ball)
put(BOTBALL, ball); put(BOTSPLASH, ball)
# a paint pickup (make_pbgame.py pb_spawnwave drops four on the arena every two minutes): a crate with balls on it
PAINTBOX = 4186
_pb = Image.new('RGBA', (28, 24), (0, 0, 0, 0)); _d = ImageDraw.Draw(_pb)
_d.rectangle([1, 9, 26, 23], fill=(120, 84, 40, 255), outline=(60, 40, 16, 255))
_d.line([1, 16, 26, 16], fill=(60, 40, 16, 255))
for _i, _c in enumerate([(40, 70, 220), (230, 200, 40), (210, 30, 30), (40, 170, 60)]):
    _d.ellipse([2 + _i * 6, 2, 8 + _i * 6, 8], fill=_c + (255,))
put(PAINTBOX, _pb)
# the red team's marker over each red's head (make_pbgame.py pb_redmark / PB_REDMARK; WindyCityJess 2026-11-25: "a red
# triangle shape with grey shadow"): a triangle pointing down at the head, its shadow 2 px right and down
REDMARK = 4210   # free between the gun frames (..4208) and MINIFONT (4240); 4187 is BIGORBIT1_'s blank
assert REDMARK not in new
_rm = Image.new('RGBA', (32, 28), (0, 0, 0, 0)); _d = ImageDraw.Draw(_rm)
_d.polygon([(4, 3), (29, 3), (17, 26)], fill=(96, 96, 96, 255))
_d.polygon([(2, 1), (27, 1), (15, 24)], fill=(210, 30, 30, 255), outline=(120, 10, 10, 255))
put(REDMARK, _rm)
# the pistol: tile 631 (the PGP marker) for the idle and both firing frames, and the reload frames
FIRSTGUN, FIRSTGUNRELOAD = 4200, 4204
gun = tile_rgba(631)
for i in range(9): put(FIRSTGUN + i, gun)

# ---- the engine's animated-wall names on blank tiles. G_SetupSpecialWalls() lists every wall whose texture is
# one of Duke's SCREENBREAK/W_TECHWALL/FEMPIC/forcefield/fan tiles and quits past 512 of them; FOREST.MAP has
# 1072 walls of tile 305, W_TECHWALL4 in DEFS.CON's Duke numbering ("Too many 'anim' walls", 2026-11-24).
import re
ANIMWALL_NAMES = {}
_t = LO = 3840
for _nm in re.findall(r'^define (\w+) ', files['DEFS.CON'].decode('latin1'), re.M):
    if re.match(r'(W_FORCEFIELD|BIGFORCE|FANSHADOW|FANSPRITE|W_TECHWALL\d+|SCREENBREAK\d+|W_SCREENBREAK|FEMPIC\d+|ATM|ATMBROKE)$', _nm):
        while _t in new: _t += 1
        blank(_t); ANIMWALL_NAMES[_nm] = _t; _t += 1
print('animated-wall names moved to blank tiles: %d' % len(ANIMWALL_NAMES))

# ---- DEFS.CON: the engine-drawn names to the new tiles (dynamicremap follows the defines)
defs = files['DEFS.CON'].decode('latin1')
import re
values = {
    'STARTALPHANUM': STARTALPHANUM, 'ENDALPHANUM': ENDALPHANUM, 'MINIFONT': MINIFONT,
    'BIGALPHANUM': BIG, 'BIGPERIOD': BIGPERIOD, 'BIGCOMMA': BIGCOMMA, 'BIGX': BIGX_, 'BIGQ': BIGQ,
    'BIGSEMI': BIGSEMI, 'BIGCOLIN': BIGCOLIN, 'BIGAPPOS': BIGAPPOS, 'DIGITALNUM': DIGITALNUM,
    'MENUSCREEN': MENUSCREEN, 'MENUBAR': MENUBAR, 'LOADSCREEN': LOADSCREEN,
    'DUKENUKEM': DUKENUKEM, 'THREEDEE': THREEDEE, 'INGAMEDUKETHREEDEE': INGAMEDUKETHREEDEE,
    'SPINNINGNUKEICON': SPINNINGNUKEICON, 'SELECTDIR': SELECTDIR, 'SLIDEBAR': SLIDEBAR, 'TEXTBOX': TEXTBOX,
    'WINDOWBORDER1': WINDOWBORDER1, 'WINDOWBORDER2': WINDOWBORDER2, 'BIGFNTCURSOR': BIGFNTCURSOR,
    'SMALLFNTCURSOR': SMALLFNTCURSOR, 'MENUPLAYER': MENUPLAYER, 'INVENTORYBOX': INVENTORYBOX,
    'BOTTOMSTATUSBAR': BOTTOMSTATUSBAR, 'COLA': COLA, 'SHIELD': SHIELD, 'AMMO': AMMO, 'CROSSHAIR': CROSSHAIR,
    'BIGHOLE': SPLATBLUE, 'FIRSTGUN': FIRSTGUN, 'FIRSTGUNRELOAD': FIRSTGUNRELOAD,
    'SHOTSPARK1': SHOTSPARK, 'PB_BOTBALL': BOTBALL, 'PB_BOTSPLASH': BOTSPLASH, 'PB_PAINTBOX': PAINTBOX, 'PB_REDMARK': REDMARK,
    'MOONSKY1': MOONSKY1_, 'BIGORBIT1': BIGORBIT1_,
}
values.update(ANIMWALL_NAMES)
done = set()
def repl(m):
    name = m.group(2)
    if name in values:
        done.add(name); return '%s%s %d // MiSTer (was %s)' % (m.group(1), name, values[name], m.group(3))
    return m.group(0)
defs2 = re.sub(r'^(\s*define\s+)(\w+)\s+(-?\d+)', repl, defs, flags=re.M)
extra = ''.join('define %s %d // MiSTer\n' % (k, v) for k, v in values.items() if k not in done)
defs2 = defs2.rstrip('\r\n') + '\n\n// MiSTer: names the script did not define\n' + extra
open(os.path.join(SET, 'DEFS.CON'), 'w', newline='\r\n').write(defs2)
print('DEFS.CON: %d values changed, %d added' % (len(done), len(values) - len(done)))

# ---- the maps' tiles that ARE Duke's animated-wall numbers (2026-12-04; WindyCityJess: "stop some of Forest's walls
# counting as animated"). Moving the names (above) was not enough: tileGetMapping() returns a tile's own number
# when no define maps it, so a map tile that is not named in DEFS.CON but equals a Duke constant still reads as
# that Duke tile. FOREST.MAP's 1072 walls of tile 305 were Duke's W_TECHWALL4 (and its 268/269/271/275 the
# SCREENBREAKs, Urban's and Castle's 412 Duke's FANSHADOW): past 512 "Too many 'anim' walls" ended the game on
# loading Forest, and the rest would have flickered as Duke's tech walls / broken screens. Each such tile gets a
# copy in TILES015.ART and the maps' walls, floors, ceilings and sprites use the copy; the maps go next to the GRP.
DYN = {nm: int(v) for nm, v in re.findall(r'^(\w+) (\d+)$', open(os.path.join(HERE, 'duke_dynnames.txt')).read(), re.M)}
ANIMRE = r'(W_FORCEFIELD|BIGFORCE|FANSHADOW|FANSPRITE|W_TECHWALL\d+|SCREENBREAK\d+|W_SCREENBREAK|FEMPIC\d+)$'
DUKE_ANIM = {v: nm for nm, v in DYN.items() if re.match(ANIMRE, nm)}
# a tile that a Duke name maps (a define of one of DYN's names in the final DEFS.CON) reads as that name instead
_named = {int(v) for nm, v in re.findall(r'^\s*define\s+(\w+)\s+(-?\d+)', defs2, re.M) if nm in DYN}

def map_tiles(m):
    """(kind, byte offset) of every picnum in a v7 map: walls (picnum, overpicnum), sectors, sprites"""
    out = []; p = 20; nsec = struct.unpack_from('<H', m, p)[0]; p += 2
    for i in range(nsec): out += [('sector', p + 16), ('sector', p + 24)]; p += 40   # ceilingpicnum, floorpicnum
    nw = struct.unpack_from('<H', m, p)[0]; p += 2
    for i in range(nw): out += [('wall', p + 16), ('wall', p + 18)]; p += 32   # picnum, overpicnum
    ns = struct.unpack_from('<H', m, p)[0]; p += 2
    for i in range(ns): out.append(('sprite', p + 14)); p += 44
    return out
MAPNAMES = [fn.upper() for fn in re.findall(r'^definelevelname\s+0\s+\d+\s+(\S+)', files['USER.CON'].decode('latin1'), re.M)]
used = {}
for nm in MAPNAMES:
    for kind, o in map_tiles(files[nm]):
        t = struct.unpack_from('<h', files[nm], o)[0]
        if t in DUKE_ANIM and t not in _named and t in tiles: used.setdefault(t, set()).add(nm)
ANIMCOPY = {}
_t = LO
for t in sorted(used):
    while _t in new: _t += 1
    new[_t] = tiles[t]; ANIMCOPY[t] = _t; _t += 1
for nm in MAPNAMES:
    m = bytearray(files[nm]); k = 0
    for kind, o in map_tiles(m):
        t = struct.unpack_from('<h', m, o)[0]
        if t in ANIMCOPY: struct.pack_into('<h', m, o, ANIMCOPY[t]); k += 1
    if k:
        files[nm] = bytes(m); LOOSE_MAPS.add(nm)
        print('%s: %d animated-number tiles to their copies' % (nm.lower(), k))
print('tiles copied off Duke\'s animated numbers: %s' % ', '.join('%d (%s) -> %d' % (t, DUKE_ANIM[t], ANIMCOPY[t])
                                                                    for t in sorted(ANIMCOPY)))
for nm in sorted(LOOSE_MAPS):
    open(os.path.join(SET, nm.lower()), 'wb').write(files[nm])   # the name USER.CON uses

# ---- TILES015.ART
LO, HI = 3840, 4349
assert all(LO <= t <= HI for t in new), sorted(t for t in new if not LO <= t <= HI)
cnt = HI - LO + 1
hdr = struct.pack('<iiii', 1, cnt, LO, HI)
sx = struct.pack('<%dh' % cnt, *[new[t][0] if t in new else 0 for t in range(LO, HI + 1)])
sy = struct.pack('<%dh' % cnt, *[new[t][1] if t in new else 0 for t in range(LO, HI + 1)])
pa = b'\0' * (4 * cnt)
body = b''.join(new[t][2] for t in range(LO, HI + 1) if t in new)
os.makedirs(SET, exist_ok=True)
open(os.path.join(SET, 'TILES015.ART'), 'wb').write(hdr + sx + sy + pa + body)
print('TILES015.ART: %d tiles, %d bytes' % (len(new), len(hdr + sx + sy + pa + body)))

# ---- duke3d.def (EDuke32 loads it by that name from the set folder): tile 80 keeps Duke's four-panel MOONSKY1
# sky layout (earth, mountains, sun: GRP tiles 80..83) now that the MOONSKY1 name sits on a blank tile; 84 likewise
open(os.path.join(SET, 'duke3d.def'), 'w', newline='\r\n').write('''// MiSTer (make_pbmister.py): the arenas' sky, tile 80, is Duke's MOONSKY1, the outer-space sky that
// kills a player under it; DEFS.CON moves that name away, this keeps the sky's four-panel layout
multipsky 80 { lognumtiles 3 horizfrac 32768 tile 1 2 tile 2 3 tile 4 2 tile 6 1 }
multipsky 84 { lognumtiles 3 horizfrac 32768 tile 5 1 tile 6 2 tile 7 3 tile 2 4 }
// the title sequence draws the game's lettering (DUKENUKEM) under TITLEPAL, the 3D Realms screen
// under DREALMSPAL: LOOKUP.DAT's 3rd and 4th base palettes, which the exe never used for them
// (the lettering came out in negative-looking colors). Both are the normal palette here.
basepalette 3 { copy 0 }
basepalette 4 { copy 0 }
''')
print('duke3d.def written')

# ---- PAINT.CON: dynamicremap first, the MiSTer block last
paint = files['PAINT.CON'].decode('latin1').replace('\r\n', '\n')
# v1.91's numbers (patches/pbfix/engine/PAINT.CON, Head Games, 1998-11-07) on the GRP's script: the bots' actions
# animate at 25 tics a frame instead of 10 (the hit-the-deck one, which v1.91 dropped, keeps its 50), they walk
# at 104 / 112 / 140 instead of 124 / 142 / 180, and the player actor's actions at 34 / 24 instead of 14 / 14. The
# three speeds v1.91 no longer has (the slow walker, the "chick" team's two) are scaled the same way. v1.91's AI
# flow itself is not taken: make_pbgame.py replaced that (path, ambushes, the red hunt, rounds).
V191 = [(r'^(action PB_(?!PLAYERHITDECK)\w+\s+-?\d+\s+4 5 1) 10\b', r'\g<1> 25', 9),
        (r'^(move PB_PLAYERSLOWVEL\s+)98\b', r'\g<1>82', 1),
        (r'^(move PB_PLAYERVELS\s+)124\b', r'\g<1>104', 1),
        (r'^(move PB_PLAYERFASTVELS\s+)142\b', r'\g<1>112', 1),
        (r'^(move PB_PLAYERFLEEVELS\s+)180\b', r'\g<1>140', 1),
        (r'^(move PB_CHICKSPEED\s+)180\b', r'\g<1>140', 1),
        (r'^(move PB_CHICKFASTSPEED\s+)210\b', r'\g<1>163', 1),
        (r'^(action PCRUZING\s+35 4 5 1) 14\b', r'\g<1> 34', 1),
        (r'^(action PRETREAT\s+0\s+4 5 1) 14\b', r'\g<1> 24', 1)]
import re
for pat, rep, cnt in V191:
    paint, k = re.subn(pat, rep, paint, flags=re.M)
    assert k == cnt, (pat, k)
# the bots' "shoot" runs every tic their attack action is on (the DOS exe's shots were its own
# code; as hitscan projectiles here that is 30 hits a second): about one paintball a second each
paint = re.sub(r'(?<![\w])shoot (REDSHOT|BLUESHOT)', r'ifrnd 8 shoot \1', paint)
# the game's APLAYER actor pushes the player sprite along every tic ("move PFASTVELS", "pstomp"),
# the DOS exe's doing; EDuke32 runs it on the player too. An empty actor with full health instead.
i = paint.index('actor APLAYER'); j = paint.index('enda', i) + 4
paint = paint[:i] + 'actor APLAYER 100 PCRUZING\nenda // MiSTer: the original body (move PFASTVELS, pstomp) pushed the player around' + paint[j:]
quotes = open(os.path.join(HERE, 'duke_quotes.con')).read()
# spawn: a map's start point (its header) is where the editor's camera was left (Urban: high in
# the sky sector, a fatal fall); the DOS exe spawned the teams at the maps' player sprites (tile
# 532). EVENT_ENTERLEVEL puts the player on the first of them, eye height above its floor.
def map_spawn(name):
    m = files[name.upper()]
    p = 20; nsec = struct.unpack_from('<H', m, p)[0]; p += 2; secs = []
    for i in range(nsec): secs.append(struct.unpack_from('<hhiihhhhhhbbbbbbhhh', m, p)); p += 40
    nw = struct.unpack_from('<H', m, p)[0]; p += 2 + 32 * nw
    ns = struct.unpack_from('<H', m, p)[0]; p += 2
    for i in range(ns):
        sp = struct.unpack_from('<iiihhbBbbBBbbhhhhhhhhhh', m, p); p += 44
        if sp[4] == 532: return sp[0], sp[1], secs[sp[13]][3] - 8192, sp[15]
    return None
spawn_con = ''
for num, fn in re.findall(r'^definelevelname\s+0\s+(\d+)\s+(\S+)', files['USER.CON'].decode('latin1'), re.M):
    sp = map_spawn(fn)
    if sp: spawn_con += '  ifvare MISTER_L %s { setvar MISTER_X %d setvar MISTER_Y %d setvar MISTER_Z %d setvar MISTER_A %d }\n' % (num, sp[0], sp[1], sp[2], sp[3])
    print('spawn', num, fn, sp)
block = '''

// ---- MiSTer (make_pbmister.py): what EDuke32 needs that the DOS exe did in its own code
definevolumename 0 PAINTBRAWL
defineskillname 0 ROOKIE
defineskillname 1 AMATEUR
defineskillname 2 PRO
defineskillname 3 EXTREME
// Duke's standard quotes (the engine's messages; the GRP defines none)
%s
// Duke's USER.CON numbers and its gamestartup line: the ammo maximums, health, item amounts come
// from gamestartup, which this game's scripts never give (the pistol had 0 ammo)
%s
%s
// the maps' start point is the editor's parked camera (Urban: high in the sky, a fatal fall); the
// player starts on the map's first player sprite (tile 532) instead, as the DOS exe placed the teams
gamevar MISTER_X 0 0
gamevar MISTER_Y 0 0
gamevar MISTER_Z 0 0
gamevar MISTER_A 0 0
gamevar MISTER_S 0 0
gamevar MISTER_I 0 0
gamevar MISTER_L 0 0
onevent EVENT_ENTERLEVEL
  setvar MISTER_X 0
  getuserdef[THISACTOR].level_number MISTER_L
%s  ifvarn MISTER_X 0
  {
    setplayer[THISACTOR].posx MISTER_X
    setplayer[THISACTOR].posy MISTER_Y
    setplayer[THISACTOR].posz MISTER_Z
    setplayer[THISACTOR].oposx MISTER_X
    setplayer[THISACTOR].oposy MISTER_Y
    setplayer[THISACTOR].oposz MISTER_Z
    setplayer[THISACTOR].bobposx MISTER_X
    setplayer[THISACTOR].bobposy MISTER_Y
    setplayer[THISACTOR].ang MISTER_A
    updatesector MISTER_X MISTER_Y MISTER_S
    setplayer[THISACTOR].cursectnum MISTER_S
    getplayer[THISACTOR].i MISTER_I
    setactor[MISTER_I].x MISTER_X
    setactor[MISTER_I].y MISTER_Y
    addvar MISTER_Z 8192
    setactor[MISTER_I].z MISTER_Z
    changespritesect MISTER_I MISTER_S
  }
endevent
// the paint gun: weapon 1 (the pistol slot) fires BLUESHOT, no clip/reload, the game's own sound
gamevar WEAPON1_CLIP 0 GAMEVAR_PERPLAYER
gamevar WEAPON1_RELOAD 0 GAMEVAR_PERPLAYER
gamevar WEAPON1_SHOOTS %d GAMEVAR_PERPLAYER
gamevar WEAPON1_SPAWN 0 GAMEVAR_PERPLAYER
gamevar WEAPON1_FIRESOUND 396 GAMEVAR_PERPLAYER
gamevar WEAPON1_RELOADSOUND1 0 GAMEVAR_PERPLAYER
gamevar WEAPON1_RELOADSOUND2 0 GAMEVAR_PERPLAYER
gamevar WEAPON1_SELECTSOUND 0 GAMEVAR_PERPLAYER
gamevar WEAPON1_FLASHCOLOR 0 GAMEVAR_PERPLAYER
// BLUESHOT / REDSHOT (the teams' paintballs the bots shoot): hitscan, a paint splat where they hit;
// the friendly team's BLUESHOT does no damage (it hit the player too), the player's own shot does
defineprojectile %d PROJ_WORKSLIKE 1
defineprojectile %d PROJ_EXTRA 5
defineprojectile %d PROJ_DECAL %d
defineprojectile %d PROJ_SPAWNS -1
defineprojectile %d PROJ_SOUND 400
defineprojectile %d PROJ_XREPEAT 8
defineprojectile %d PROJ_YREPEAT 8
defineprojectile 638 PROJ_WORKSLIKE 1
defineprojectile 638 PROJ_EXTRA 0
defineprojectile 638 PROJ_DECAL %d
defineprojectile 638 PROJ_SPAWNS -1
defineprojectile 638 PROJ_SOUND 400
defineprojectile 638 PROJ_XREPEAT 8
defineprojectile 638 PROJ_YREPEAT 8
defineprojectile 639 PROJ_WORKSLIKE 1
defineprojectile 639 PROJ_EXTRA 5
defineprojectile 639 PROJ_DECAL %d
defineprojectile 639 PROJ_SPAWNS -1
defineprojectile 639 PROJ_SOUND 400
defineprojectile 639 PROJ_XREPEAT 8
defineprojectile 639 PROJ_YREPEAT 8
''' % (quotes, open(os.path.join(HERE, 'duke_defines.con')).read(), open(os.path.join(HERE, 'duke_gamestartup.con')).read(),
       spawn_con, PLAYERSHOT, PLAYERSHOT, PLAYERSHOT, PLAYERSHOT, SPLATBLUE, PLAYERSHOT, PLAYERSHOT, PLAYERSHOT, PLAYERSHOT, SPLATBLUE, SPLATRED)
# the impact sprite (SHOTSPARK1) stays in the world until actor code kills it (G_MoveWeapons runs the tile's
# actor, nothing else deletes it): a 3-tic splash, then gone. The decal on the wall is the lasting mark.
# the main menu's Help and Credits showed nothing (the GRP has none of Duke's pages): Credits hidden with the
# LOGO_FLAGS bit LOGO_NOCREDITS 0x04000000 on top of the default 255. Help was hidden too (LOGO_NOHELP 0x02000000)
# until 2026-12-04: it now opens the RTCM help pages of help/ (EDuke32/build-tools/patch_rtcmhelp.py)
block += '''
// no Credits entry in the main menu (LOGO_NOCREDITS | the default 255); Help is back since 2026-12-04: it opens the
// RTCM help pages of help/ (the GRP has no Help pictures of its own; EDuke32/build-tools/patch_rtcmhelp.py)
gamevar LOGO_FLAGS 67109119 0
'''
# the engine plays Duke's own sounds by number at a few fixed points; the GRP's USER.CON defines six sounds
# (396..401), so the log said "Invalid sound #N" for each. Guesses from the GRP's 15 VOCs (WindyCityJess, 11/23):
#   0  KICK_HIT          menu accept + the kick landing     RELOAD   (a click)
#   14 PIPEBOMB_EXPLODE  the title lettering slams (x3)     SPLAT    (paint hits the lettering)
#   244 FLY_BY           the title's fly-by whoosh          AIR      (the compressed-air hiss)
#   213 NITEVISION_ONOFF the menu's reveal after the title  DOOR1    (a latch)
#   226 JIBBED_ACTOR5    the skill picked                   M-GRUNT  ("let's go")
#   200 DUKE_LAND_HURT   a hard landing                     M-GRUNT
#   33/208/215 DUKE_CRACK*  idle with weapon slot 1 (fists), every 26 s   RELOAD (fiddles with the marker)
block += '''
// the engine's fixed Duke sounds (title, menu, kick, landing, idle): the GRP's own VOCs stand in
definesound 0 RELOAD.VOC 0 0 3 16 100
definesound 14 SPLAT.VOC -16 16 4 16 100
definesound 244 AIR.VOC 0 0 4 16 100
definesound 213 DOOR1.VOC 0 0 4 16 100
definesound 226 M-GRUNT.VOC 0 0 4 16 100
definesound 200 M-GRUNT.VOC 0 0 4 4 100
definesound 215 RELOAD.VOC 0 0 3 4 60
definesound 33 RELOAD.VOC -8 8 3 4 60
definesound 208 RELOAD.VOC -8 8 3 4 60
'''
block += '''
// the hitscan impact sprite (SHOTSPARK1, the paintball tile): a brief splash, then gone
actor SHOTSPARK1 0
  ifcount 3 killit
enda

// the bots' paintball at each other (pb_botfire, make_pbgame.py): a flying ball at 1200 a tic that the
// script aims at its target (the engine aims an actor's shot at the human); the splash where it lands
defineprojectile PB_BOTBALL PROJ_WORKSLIKE 2
defineprojectile PB_BOTBALL PROJ_VEL 1200
defineprojectile PB_BOTBALL PROJ_EXTRA 1
defineprojectile PB_BOTBALL PROJ_HITRADIUS 0
defineprojectile PB_BOTBALL PROJ_SPAWNS PB_BOTSPLASH
defineprojectile PB_BOTBALL PROJ_DECAL 4195
defineprojectile PB_BOTBALL PROJ_ISOUND 400
defineprojectile PB_BOTBALL PROJ_XREPEAT 8
defineprojectile PB_BOTBALL PROJ_YREPEAT 8
defineprojectile PB_BOTBALL PROJ_CLIPDIST 8
actor PB_BOTSPLASH 0
  ifcount 3 killit else sizeat 12 12
enda
'''
open(os.path.join(SET, 'PAINT.CON'), 'w', newline='\r\n').write('dynamicremap // MiSTer: the engine takes the tile numbers from the defines\n' + paint.rstrip('\n') + block)
print('PAINT.CON written')

# ---- loader logo 440x200
logo = Image.new('RGBA', (440, 200), (0, 0, 0, 0))
art = let.resize((420, 420 * let.height // let.width), Image.LANCZOS)
logo.paste(art, (10, 200 - art.height - 16), art)
os.makedirs(os.path.join(SET, 'logos'), exist_ok=True)
logo.save(os.path.join(SET, 'logos', 'PAINTBRAWL.png')); print('logo png', art.size)

# ---- the game on top: paths, ambush spots, tagging, the HUD count and the round (make_pbgame.py)
import subprocess
subprocess.run([sys.executable, "-I", os.path.join(HERE, "make_pbgame.py"), SET], check=True)
subprocess.run([sys.executable, "-I", os.path.join(HERE, "make_pbseason.py"), SET], check=True)
