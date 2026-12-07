"""AWOL on the MiSTer (software renderer): sprites for the tiles the game only
draws as OpenGL models or pictures (2026-11-18; every model as a rotating
sprite with eight views and a top view, 2026-12-04).

AWOL defines ~130 sprite tiles as blank `dummytile` boxes (plus 34 tiles with
no art at all) and layers an MD3/MD2 model or a hightile picture on them for
the OpenGL renderers. The MiSTer core only has the 8-bit software renderer:
a dummy tile draws as a black box (the cars, props, muzzle flashes, pickups
Jess saw) and a tile without art draws nothing. This tool makes 8-bit
stand-ins at build time:
- a tile with a model: the model's first frame of that tile, rendered from a
  three-quarter front view with its skin, fitted into the tile's box, the
  rest transparent (alpha 0 -> index 255 through tilefromtexture);
- a tile with only a picture: the picture, unless it is a Mapster editor
  preview (cyan grid background), which becomes a transparent tile;
- a dummy tile with neither: transparent (invisible instead of black).
Output: <set>/mister/tiles/<tile>.png and <set>/mister/awol_mister.def with
one `tilefromtexture` line per tile; the launcher loads the DEF after the
game's own with `-mh mister/awol_mister.def`.
usage: render_models.py <awol.grp> <set folder>"""
import io, os, re, struct, sys, zipfile
import numpy as np
from PIL import Image

grp, setdir = sys.argv[1], sys.argv[2]
out = os.path.join(setdir, 'mister', 'tiles'); os.makedirs(out, exist_ok=True)
z = zipfile.ZipFile(grp); names = set(z.namelist())
lower = {n.lower(): n for n in names}

def find(name):
    n = name.replace('\\', '/')
    return lower.get(n.lower())

# ---------------------------------------------------------------- the DEFs
dummy, tex, models, mscale, mzadd = {}, {}, {}, {}, {}
for n in [x for x in z.namelist() if x.lower().endswith('.def')]:
    d = z.read(n).decode('latin1')
    for t, w, h in re.findall(r'^\s*dummytile\s+(\d+)\s+(\d+)\s+(\d+)', d, re.M):
        dummy[int(t)] = (int(w), int(h))
    for t, body in re.findall(r'^\s*texture\s+(\d+)\s*\{(.*?)\}\s*\}', d, re.M | re.S):
        f = re.search(r'file\s+"([^"]+)"', body)
        if f: tex.setdefault(int(t), f.group(1))
    # model blocks: model "file" { ... }  (braces may be on the next line)
    for m in re.finditer(r'\bmodel\s+"([^"]+)"\s*\{', d):
        i = m.end(); depth = 1
        while depth and i < len(d):
            depth += {'{': 1, '}': -1}.get(d[i], 0); i += 1
        body = d[m.end():i - 1]; mf = m.group(1)
        scale = re.search(r'\bscale\s+([\d.]+)', body); zadd = re.search(r'\bzadd\s+(-?[\d.]+)', body)
        mscale[mf] = float(scale.group(1)) if scale else 1.0
        mzadd[mf] = float(zadd.group(1)) if zadd else 0.0
        skins = {}
        for sk in re.finditer(r'skin\s*\{([^}]*)\}', body):
            sb = sk.group(1)
            if re.search(r'\bpal\s+(\d+)', sb) and int(re.search(r'\bpal\s+(\d+)', sb).group(1)) != 0: continue
            surf = re.search(r'\bsurface\s+(\d+)', sb); f = re.search(r'file\s+"([^"]+)"', sb)
            if f: skins[int(surf.group(1)) if surf else 0] = f.group(1)
        for fr in re.finditer(r'frame\s*\{([^}]*)\}', body):
            fb = fr.group(1); fname = re.search(r'name\s+"([^"]+)"', fb)
            t = re.search(r'\btile\s+(\d+)', fb); r = re.search(r'\btile0\s+(\d+)\s+tile1\s+(\d+)', fb)
            tiles = [int(t.group(1))] if t else list(range(int(r.group(1)), int(r.group(2)) + 1)) if r else []
            for tt in tiles:
                models.setdefault(tt, (mf, fname.group(1) if fname else None, skins))

# --------------------------------------------------------------- the models
def load_md3(data):
    (ident, ver, name, flags, nframes, ntags, nsurf, nskins, ofr, otag, osurf, oeof) = struct.unpack('<4si64siiiiiiiii', data[:108])
    frames = []
    for i in range(nframes):
        o = ofr + i * 56; mn = struct.unpack('<3f', data[o:o + 12]); mx = struct.unpack('<3f', data[o + 12:o + 24])
        fn = data[o + 40:o + 56].split(b'\0')[0].decode('latin1', 'replace'); frames.append((fn, mn, mx))
    surfs = []; o = osurf
    for s in range(nsurf):
        (sid, sname, sflags, snf, nsh, nv, ntri, otri, osh, ost, oxyz, oend) = struct.unpack('<4s64siiiiiiiiii', data[o:o + 108])
        tris = np.frombuffer(data, dtype='<i4', count=ntri * 3, offset=o + otri).reshape(-1, 3)
        st = np.frombuffer(data, dtype='<f4', count=nv * 2, offset=o + ost).reshape(-1, 2)
        xyz = np.frombuffer(data, dtype='<i2', count=snf * nv * 4, offset=o + oxyz).reshape(snf, nv, 4)
        surfs.append((tris, st, xyz[:, :, :3].astype(np.float32) / 64.0)); o += oend
    return [f[0] for f in frames], surfs

MD2_NORMALS = None
def load_md2(data):
    h = struct.unpack('<4siiiiiiiiiiiiiiiii', data[:72])
    (ident, ver, skinw, skinh, framesize, nskins, nxyz, nst, ntri, ngl, nfr, oskins, ost, otri, ofr, ogl, oend) = h[:17]
    st = np.frombuffer(data, dtype='<i2', count=nst * 2, offset=ost).reshape(-1, 2).astype(np.float32) / [max(skinw, 1), max(skinh, 1)]
    tri = np.frombuffer(data, dtype='<u2', count=ntri * 6, offset=otri).reshape(-1, 6)
    frames = []; xyzs = []
    for i in range(nfr):
        o = ofr + i * framesize; sc = struct.unpack('<3f', data[o:o + 12]); tr = struct.unpack('<3f', data[o + 12:o + 24])
        fn = data[o + 24:o + 40].split(b'\0')[0].decode('latin1', 'replace')
        v = np.frombuffer(data, dtype='u1', count=nxyz * 4, offset=o + 40).reshape(-1, 4)[:, :3].astype(np.float32)
        frames.append(fn); xyzs.append(v * sc + tr)
    # md2 vertices and st are indexed separately: expand per triangle corner
    vt = tri[:, :3]; stt = tri[:, 3:]
    nv = len(vt) * 3
    xyz = np.stack([x[vt.reshape(-1)] for x in xyzs])          # frames x nv x 3
    st2 = st[stt.reshape(-1)]
    tris = np.arange(nv).reshape(-1, 3)
    return frames, [(tris, st2, xyz)]

def load_model(path):
    data = z.read(find(path))
    return load_md3(data) if data[:4] == b'IDP3' else load_md2(data)

def load_skin(path):
    n = find(path)
    if not n: return None
    try: return np.asarray(Image.open(io.BytesIO(z.read(n))).convert('RGBA'), dtype=np.float32)
    except Exception: return None

# --------------------------------------------------------------- rendering
def render(frames, surfs, skins, frame_name, W, H, yaw_deg=35.0, pitch_deg=12.0, tpu=None, zbase=None):
    """Orthographic view of one frame, fitted into W x H, RGBA uint8. With
    tpu (texels per model unit) the box is sized to the view instead. With zbase
    (a model z, level views only) the bottom edge is that height: what is below
    it (under the floor) is cut off, a model above it hangs in the air."""
    fi = frames.index(frame_name) if frame_name in frames else 0
    allv = np.concatenate([s[2][fi] for s in surfs]);
    # model space: z up; the view turns the model by yaw and looks slightly down
    ya, pa = np.radians(yaw_deg), np.radians(pitch_deg)
    cy, sy, cp, sp = np.cos(ya), np.sin(ya), np.cos(pa), np.sin(pa)
    def view(v):
        x = v[:, 0] * cy - v[:, 1] * sy; y = v[:, 0] * sy + v[:, 1] * cy; zz = v[:, 2]
        # camera along +y after yaw: screen x = x, screen up = z*cp - y*sp, depth = y*cp + z*sp
        return np.stack([x, zz * cp + y * sp, y * cp - zz * sp], axis=1)
    pv = view(allv); mn, mx = pv[:, :2].min(0), pv[:, :2].max(0)
    if zbase is not None:
        mn[1] = zbase; mx[1] = max(mx[1], zbase + 1e-3)
    ext = np.maximum(mx - mn, 1e-3)
    S = 4  # supersampling
    if tpu is not None:
        W, H = int(np.ceil(ext[0] * tpu)) + 2, int(np.ceil(ext[1] * tpu)) + 2
    sw, sh = W * S, H * S
    scale = tpu * S if tpu is not None else min((sw - 2 * S) / ext[0], (sh - 2 * S) / ext[1])
    # centred across, standing on the bottom edge: a Build sprite's bottom is
    # where its z is, so a model centred in the box floated above the floor
    cxo = (sw - ext[0] * scale) / 2 - mn[0] * scale; cyo = S
    color = np.zeros((sh, sw, 4), np.float32); depth = np.full((sh, sw), -1e9, np.float32)
    light = np.array([0.3, -0.5, 0.8]); light /= np.linalg.norm(light)
    for si, (tris, st, xyz) in enumerate(surfs):
        v = view(xyz[fi]); skin = skins.get(si, skins.get(0)) if skins else None
        sx = v[:, 0] * scale + cxo; sy_ = sh - (v[:, 1] - mn[1]) * scale - cyo; sz = v[:, 2]
        for a, b, c in tris:
            xa, ya_, xb, yb, xc, yc = sx[a], sy_[a], sx[b], sy_[b], sx[c], sy_[c]
            x0, x1 = int(max(0, np.floor(min(xa, xb, xc)))), int(min(sw - 1, np.ceil(max(xa, xb, xc))))
            y0, y1 = int(max(0, np.floor(min(ya_, yb, yc)))), int(min(sh - 1, np.ceil(max(ya_, yb, yc))))
            if x1 < x0 or y1 < y0: continue
            det = (xb - xa) * (yc - ya_) - (xc - xa) * (yb - ya_)
            if abs(det) < 1e-9: continue
            xs, ys = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
            l1 = ((xb - xs) * (yc - ys) - (xc - xs) * (yb - ys)) / det
            l2 = ((xc - xs) * (ya_ - ys) - (xa - xs) * (yc - ys)) / det
            l3 = 1 - l1 - l2
            inside = (l1 >= 0) & (l2 >= 0) & (l3 >= 0)
            if not inside.any(): continue
            zz = l1 * sz[a] + l2 * sz[b] + l3 * sz[c]
            sub = depth[y0:y1 + 1, x0:x1 + 1]; win = inside & (zz > sub)
            if not win.any(): continue
            # flat normal in view space for the light
            n = np.cross(v[b] - v[a], v[c] - v[a]); nl = np.linalg.norm(n)
            shade = 0.55 + 0.45 * abs(np.dot(n / nl, light)) if nl > 0 else 0.8
            if skin is not None:
                u = (l1 * st[a, 0] + l2 * st[b, 0] + l3 * st[c, 0]) % 1.0; vv = (l1 * st[a, 1] + l2 * st[b, 1] + l3 * st[c, 1]) % 1.0
                tx = np.clip((u * skin.shape[1]).astype(int), 0, skin.shape[1] - 1); ty = np.clip((vv * skin.shape[0]).astype(int), 0, skin.shape[0] - 1)
                texel = skin[ty, tx]; win = win & (texel[:, :, 3] > 64)
                if not win.any(): continue
                rgba = texel.copy(); rgba[:, :, :3] *= shade; rgba[:, :, 3] = 255
            else:
                rgba = np.zeros(win.shape + (4,), np.float32); rgba[:, :, :3] = 160 * shade; rgba[:, :, 3] = 255
            color[y0:y1 + 1, x0:x1 + 1][win] = rgba[win]; sub[win] = zz[win]
    img = Image.fromarray(np.clip(color, 0, 255).astype(np.uint8), 'RGBA').resize((W, H), Image.LANCZOS)
    # a resized edge pixel is half transparent: keep it solid where it mostly is
    a = np.asarray(img)[:, :, 3]; px = np.asarray(img).copy(); px[:, :, 3] = np.where(a > 96, 255, 0)
    # the camera sits on +y looking at -y with z up, so its right-hand side is -x: the raster
    # above puts +x on the right, which is a mirror image (the eight views ran the wrong way
    # round: "cars turn when I move around them", 2026-11-18)
    return Image.fromarray(px, 'RGBA').transpose(Image.FLIP_LEFT_RIGHT)

def is_editor_preview(im):
    px = im.convert('RGB'); w, h = px.size
    corners = [px.getpixel((0, 0)), px.getpixel((w - 1, 0)), px.getpixel((0, h - 1)), px.getpixel((w - 1, h - 1))]
    def cyan(c): return 90 <= c[0] <= 170 and 170 <= c[1] <= 235 and 170 <= c[2] <= 235 and c[1] - c[0] > 40
    return sum(1 for c in corners if cyan(c)) >= 3

# -------------------------------------------------------------------- main
# Only the tiles the software renderer shows as black boxes or nothing: the
# dummy tiles, and model tiles with neither art nor a picture. A tile with
# real 8-bit art, or a picture-only tile the engine already shows (the
# cutscene panels), is left alone (the first run replaced those too and
# shrank them to 40x40: fonts, panels, 2026-11-18).
af = z.open('tiles000.art'); _hdr = af.read(16)
if _hdr[:8] == b'BUILDART': _hdr = _hdr[8:] + af.read(8)   # EDuke32's ART with the magic in front (AWOL's)
_v, _n, _s, _e = struct.unpack('<iiii', _hdr); _c = _e - _s + 1
_xs = struct.unpack('<%dh' % _c, af.read(2 * _c)); _ys = struct.unpack('<%dh' % _c, af.read(2 * _c)); af.close()
def artsize(t): return (_xs[t - _s], _ys[t - _s]) if _s <= t <= _e else (0, 0)
lines = ['// AWOL on the MiSTer: 8-bit stand-ins for the dummy tiles and the art-less model tiles',
         '// (build-tools/render_models.py, 2026-11-18). Loaded after awol.def with -mh.']
done = {'model': 0, 'picture': 0, 'transparent': 0, 'failed': 0}
tiles = sorted(set(dummy) | set(t for t in models if t not in tex and artsize(t) == (0, 0)))
cache = {}
for t in tiles:
    W, H = dummy.get(t, (40, 40))
    W, H = max(1, min(W, 512)), max(1, min(H, 512))   # the tile's size sets the sprite's size in play
    img = None; kind = None
    # the CRT scanline sheet the HUD script lays over the view: an alpha effect
    # the 8-bit renderer cannot do, so empty (the HUD frame hudos.png is kept:
    # the game draws it with rotatesprite translucency, which classic has)
    if t in tex and tex[t] and tex[t].rsplit('/', 1)[-1].lower() in ('scanlines.png',):
        img = Image.new('RGBA', (W, H), (0, 0, 0, 0)); kind = 'transparent'
    if img is None and t in models:
        mf, fname, skins = models[t]
        try:
            if mf not in cache: cache[mf] = load_model(mf)
            frames, surfs = cache[mf]
            sk = {k: load_skin(v) for k, v in skins.items()}
            img = render(frames, surfs, sk, fname, W, H); kind = 'model'
        except Exception as e:
            print('model failed', t, mf, e); done['failed'] += 1
    if img is None and t in tex and find(tex[t]):
        try:
            src = Image.open(io.BytesIO(z.read(find(tex[t]))))
            if is_editor_preview(src):
                img = Image.new('RGBA', (W, H), (0, 0, 0, 0)); kind = 'transparent'
            else:
                img = src.convert('RGBA').resize((W, H), Image.LANCZOS); kind = 'picture'
                a = np.asarray(img).copy(); a[:, :, 3] = np.where(a[:, :, 3] > 96, 255, 0); img = Image.fromarray(a, 'RGBA')
        except Exception as e:
            print('picture failed', t, tex[t], e); done['failed'] += 1
    if img is None:
        if t not in dummy: continue            # a real tile with its own art: leave it
        img = Image.new('RGBA', (W, H), (0, 0, 0, 0)); kind = 'transparent'
    img.save(os.path.join(out, '%d.png' % t))
    lines.append('tilefromtexture %d { file "mister/tiles/%d.png" }' % (t, t))
    done[kind] += 1
# The comic cutscene panels (tiles/cutscenes/*.png, picture-only tiles) are
# drawn at 1/8 of their size (CMX_ZOOM_DEFAULT 8192) and the engine scales
# them nearest-neighbour, which turns their captions into a smear at 200
# lines. Each panel is pre-shrunk to 1/4 with a proper filter here and
# awol_customize.con raises CMX_ZOOM_DEFAULT to 32768 (x4): the same size on
# screen, the lettering anti-aliased instead of dropped.
PANEL_SHRINK = 4
npanel = 0
for t in sorted(tex):  # with r_hightile 0 in settings.cfg: the engine's classic-hightile path (tileLoadHigh) otherwise draws the originals over these
    if t in dummy or not tex[t] or '/cutscenes/' not in tex[t].replace('\\', '/').lower() or not find(tex[t]):
        continue
    try:
        src = Image.open(io.BytesIO(z.read(find(tex[t])))).convert('RGBA')
        w, h = max(1, src.width // PANEL_SHRINK), max(1, src.height // PANEL_SHRINK)
        img = src.resize((w, h), Image.LANCZOS)
        a = np.asarray(img).copy(); a[:, :, 3] = np.where(a[:, :, 3] > 96, 255, 0); img = Image.fromarray(a, 'RGBA')
        img.save(os.path.join(out, '%d.png' % t))
        lines.append('tilefromtexture %d { file "mister/tiles/%d.png" }' % (t, t)); npanel += 1
    except Exception as e:
        print('panel failed', t, tex[t], e)
print('cutscene panels pre-shrunk:', npanel)
# The captions of the cutscenes (the speech bubbles and boxes the scripts
# draw with "set CMX_PANEL n") are plain 8-bit ART tiles, 500 to 6700 pixels
# wide, drawn with the same CMX_ZOOM_DEFAULT: pre-shrunk to 1/4 as well, or
# the x4 zoom puts them four times too big (Jess, 2026-11-18: "text is still
# not fitting on screen"). The ART (EDuke32's, "BUILDART" in front) is read
# whole: 350 MB, one inflate instead of one per tile.
want = set()
for n in z.namelist():
    if re.match(r'(?i)data/awol_cutscene_script\d+\.con$', n.replace('\\', '/')):
        want.update(int(x) for x in re.findall(r'set\s+CMX_PANEL\s+(\d+)', z.read(n).decode('latin1')))
have = set(int(re.search(r'tilefromtexture (\d+)', l).group(1)) for l in lines if l.startswith('tilefromtexture'))
want = sorted(t for t in want if t not in have and artsize(t) != (0, 0))
ncap = 0
if want:
    pal = z.read(find('palette.dat')); palette = [min(255, (pal[i] << 2) | (pal[i] >> 4)) for i in range(768)]
    art = z.read('tiles000.art'); pos = (24 if art[:8] == b'BUILDART' else 16) + 8 * _c
    offs = {}
    for i in range(_c): offs[_s + i] = pos; pos += _xs[i] * _ys[i]
    for t in want:
        w, h = artsize(t)
        px = np.ascontiguousarray(np.frombuffer(art, np.uint8, w * h, offs[t]).reshape(w, h).T)   # the ART is column-major
        im = Image.fromarray(px, 'P'); im.putpalette(palette); rgba = np.asarray(im.convert('RGBA')).copy()
        rgba[:, :, 3] = np.where(px == 255, 0, 255)   # index 255 is the transparent one
        img = Image.fromarray(rgba, 'RGBA').resize((max(1, w // PANEL_SHRINK), max(1, h // PANEL_SHRINK)), Image.LANCZOS)
        a = np.asarray(img).copy(); a[:, :, 3] = np.where(a[:, :, 3] > 96, 255, 0); img = Image.fromarray(a, 'RGBA')
        img.save(os.path.join(out, '%d.png' % t))
        lines.append('tilefromtexture %d { file "mister/tiles/%d.png" }' % (t, t)); ncap += 1
    del art
print('cutscene caption tiles pre-shrunk:', ncap)
# ------------------------------------------------- the props as rotating sprites
# A single view of a model always faces the player and turns as the player walks
# around it; a billboard standing at the center of the footprint also stands on
# the middle of the shadow decal the mappers laid under it and looks like it
# floats (Jess, 2026-11-18 cars, 2026-12-04 "awol sprites still floating in the
# air, need to be anchored at the bottom to the floor", "render all the sprites
# from 8 different angles"). Every model tile gets nine tiles: eight level views
# (view k = the model turned by 90 - 45k degrees: 0 its front toward the camera,
# 2 its left side, 4 its back, 6 its right side) with the bottom edge at the
# floor (model z = -zadd, where Polymost puts the sprite's z), and a top view for
# floor-aligned sprites (the model's front up in the picture). The tiles are
# OVERSAMPLE times the size the game's repeats would give (a Polymost model of
# scale s covers 0.64 s texels per model unit at any repeat), the largest of 4,
# 2, 1 that keeps a view within VIEW_MAX pixels. mister/awol_views.con (included
# from awol_mods.con, after every other CON) picks the view and the size when
# the sprite is drawn, in EVENT_ANIMATESPRITES, so no actor of the game is
# redefined: the drawn tile becomes the view the camera angle asks for (the
# engine's viewtype 8 arithmetic), the drawn repeats shrink by the oversample,
# a center-aligned sprite (cstat 128) is anchored at the bottom of its tile like
# the model was, and a sprite near its floor moves from the center of the
# footprint to its near edge. EVENT_SPAWN gives every such sprite the tsprite
# access the event needs (mdflags 16, the event is skipped without it: the
# 2026-11-18 vehicle code set mdflags 1 only and its shift never ran).
VIEW_MAX = 256
names = {}
for l in z.read(find('data/awol_names.con')).decode('latin1').splitlines():
    m = re.match(r'\s*define\s+(\w+)\s+(\d+)', l)
    if m: names.setdefault(int(m.group(2)), m.group(1))
VIEW_BASE = (max([_e] + list(dummy) + list(tex) + list(models)) // 1000 + 1) * 1000
rows = []        # (tile, base, shift, dummy height, cx, cy, hx, hy)
viewcache = {}   # (model, frame) -> (base tile of the first tile that rendered it, shift, footprint)
nview = 0
for t in sorted(models):
    mf, fname, skins = models[t]; sc = mscale.get(mf, 1.0); zadd = mzadd.get(mf, 0.0)
    key = (mf, fname)
    try:
        if key in viewcache:
            base, sh, fp = viewcache[key]
            rows.append((t, base, sh, dummy.get(t, (0, 0))[1]) + fp); continue
        if mf not in cache: cache[mf] = load_model(mf)
        frames, surfs = cache[mf]
        sk = {k: load_skin(v) for k, v in skins.items()}
        fi = frames.index(fname) if fname in frames else 0
        allv = np.concatenate([s[2][fi] for s in surfs])
        xmin, xmax = allv[:, 0].min(), allv[:, 0].max(); ymin, ymax = allv[:, 1].min(), allv[:, 1].max()
        zfloor = -zadd; zmax = max(allv[:, 2].max(), zfloor + 1e-3)
        # the oversample: the largest of 4, 2, 1 with the widest level view and the height within VIEW_MAX
        diag = float(np.hypot(xmax - xmin, ymax - ymin)); height = float(zmax - zfloor)
        over = next((o for o in (4, 2, 1) if max(diag, height) * 0.64 * sc * o <= VIEW_MAX), 1)
        tpu = 0.64 * sc * over
        base = VIEW_BASE + nview * 9
        for k in range(8):
            img = render(frames, surfs, sk, fname, 0, 0, yaw_deg=90.0 - 45.0 * k, pitch_deg=0.0, tpu=tpu, zbase=zfloor)
            img.save(os.path.join(out, '%d.png' % (base + k)))
            lines.append('tilefromtexture %d { file "mister/tiles/%d.png" }' % (base + k, base + k))
        # the top view: camera above, the model's front (+x) up in the picture, its left (+y) on the left
        img = render(frames, surfs, sk, fname, 0, 0, yaw_deg=-90.0, pitch_deg=-90.0, tpu=tpu)
        img.save(os.path.join(out, '%d.png' % (base + 8)))
        lines.append('tilefromtexture %d { file "mister/tiles/%d.png" }' % (base + 8, base + 8))
        # the footprint in world units per 1024 of the sprite's xrepeat: a model unit is 0.16 * scale
        # world units per unit of repeat (0.01 * scale * repeat / 64 * 1024)
        wu = 0.16 * sc * 1024
        fp = (int(round((xmin + xmax) / 2 * wu)), int(round((ymin + ymax) / 2 * wu)),
              int(round((xmax - xmin) / 2 * wu)), int(round((ymax - ymin) / 2 * wu)))
        sh = {4: 2, 2: 1, 1: 0}[over]
        viewcache[key] = (base, sh, fp); nview += 1
        rows.append((t, base, sh, dummy.get(t, (0, 0))[1]) + fp)
        print('views', t, names.get(t, ''), mf, 'scale', sc, 'zadd', zadd, 'over', over, 'tiles', base, '..', base + 8, 'top', img.size)
    except Exception as e:
        print('views failed', t, mf, e)
con = ['// AWOL on the MiSTer: every model prop as a rotating sprite (build-tools/render_models.py, 2026-12-04):',
       '// tiles %d and up, nine per model (eight level views, then a top view for floor-aligned sprites), in' % VIEW_BASE,
       '// mister/awol_mister.def. Included from awol_mods.con, after every other CON. Nothing of the game is',
       '// redefined: EVENT_SPAWN gives the model sprites tsprite access (mdflags 16) and EVENT_ANIMATESPRITES,',
       "// run last, swaps the drawn tile for the view the camera angle asks for (the engine's viewtype 8",
       '// arithmetic), shrinks the drawn repeats by the oversample of the views, anchors a center-aligned',
       '// sprite (cstat 128) at the bottom of its tile where Polymost put the model, and moves a sprite',
       '// near its floor from the center of its footprint to the near edge, so it stands on the front of',
       '// the shadow decal under it instead of floating over the middle. The table: view base tile, repeat',
       '// shift, dummy tile height, footprint center (along, across the sprite angle) and half extents, in',
       "// world units per 1024 of the sprite's xrepeat.",
       'var MH_I 0 0', 'var MH_P 0 0', 'var MH_T 0 0', 'var MH_VB 0 0', 'var MH_SH 0 0', 'var MH_H 0 0',
       'var MH_CX 0 0', 'var MH_CY 0 0', 'var MH_HX 0 0', 'var MH_HY 0 0', 'var MH_C 0 0', 'var MH_XR 0 0',
       'var MH_YR 0 0', 'var MH_X 0 0', 'var MH_Y 0 0', 'var MH_Z 0 0', 'var MH_A 0 0', 'var MH_CA 0 0',
       'var MH_SA 0 0', 'var MH_VA 0 0', 'var MH_K 0 0', 'var MH_UX 0 0', 'var MH_UY 0 0', 'var MH_DA 0 0',
       'var MH_DB 0 0', 'var MH_AL 0 0', 'var MH_AC 0 0', 'var MH_OX 0 0', 'var MH_OY 0 0', 'var MH_S 0 0',
       'var MH_FZ 0 0', '',
       '// the sprites of these tiles get tsprite access, or EVENT_ANIMATESPRITES is not run for them',
       'appendevent EVENT_SPAWN', '{', '    switch sprite[].picnum', '    {']
con += ['        case %d' % r[0] for r in rows]
con += ['            geta .mdflags MH_T', '            or MH_T 16', '            seta .mdflags MH_T', '            break',
        '    }', '    endswitch', '}', 'endevent', '',
        'appendevent EVENT_ANIMATESPRITES', '{', '    gettspr .tsprowner MH_I', '    ifl MH_I 0 break', '    ifge MH_I 16384 break',
        '    gettspr .tsprpicnum MH_P', '    set MH_VB 0', '    switch MH_P', '    {']
for t, base, sh, h, cx, cy, hx, hy in rows:
    con += ['        case %d' % t, '            set MH_VB %d' % base, '            set MH_SH %d' % sh, '            set MH_H %d' % h,
            '            set MH_CX %d' % cx, '            set MH_CY %d' % cy, '            set MH_HX %d' % hx, '            set MH_HY %d' % hy,
            '            break']
con += '''    }
    endswitch
    ife MH_VB 0 break
    gettspr .tsprcstat MH_C
    // the drawn size: the views are 1 << MH_SH times the size the repeats expect
    gettspr .tsprxrepeat MH_XR
    set MH_T MH_XR
    shiftr MH_T MH_SH
    ifl MH_T 1 set MH_T 1
    settspr .tsprxrepeat MH_T
    gettspr .tspryrepeat MH_YR
    set MH_T MH_YR
    shiftr MH_T MH_SH
    ifl MH_T 1 set MH_T 1
    settspr .tspryrepeat MH_T
    // a center-aligned sprite: Polymost put the model's floor at the bottom of the (dummy) tile
    ifand MH_C 128
    {
        set MH_T MH_H
        mul MH_T MH_YR
        shiftl MH_T 1
        gettspr .tsprz MH_Z
        add MH_Z MH_T
        settspr .tsprz MH_Z
        and MH_C -129
        settspr .tsprcstat MH_C
    }
    gettspr .tsprx MH_X
    gettspr .tspry MH_Y
    gettspr .tsprang MH_A
    cos MH_CA MH_A
    sin MH_SA MH_A
    // the footprint in world units: center and half extents along and across the sprite angle
    set MH_T MH_XR
    mul MH_T MH_CX
    shiftr MH_T 10
    set MH_AL MH_T
    set MH_T MH_XR
    mul MH_T MH_CY
    shiftr MH_T 10
    set MH_AC MH_T
    ifand MH_C 32
    {
        // floor aligned: the top view, centered on the footprint
        set MH_T MH_VB
        add MH_T 8
        settspr .tsprpicnum MH_T
    }
    else
    {
        // the view the camera angle asks for, as the engine picks viewtype 8 frames
        set MH_UX MH_X
        sub MH_UX player[].posx
        set MH_UY MH_Y
        sub MH_UY player[].posy
        getangle MH_VA MH_UX MH_UY
        set MH_K MH_A
        sub MH_K MH_VA
        add MH_K 3072
        and MH_K 2047
        shiftl MH_K 3
        add MH_K 1024
        shiftr MH_K 11
        and MH_K 7
        add MH_K MH_VB
        settspr .tsprpicnum MH_K
        // a sprite standing on its floor (not wall aligned) moves to the near edge of its footprint
        set MH_S 0
        ifand MH_C 16 nullop else
        {
            gettspr .tsprsectnum MH_T
            ifge MH_T 0
            {
                gettspr .tsprz MH_Z
                getflorzofslope MH_T MH_X MH_Y MH_FZ
                sub MH_FZ MH_Z
                ifl MH_FZ 0 mul MH_FZ -1
                ifl MH_FZ 2048 set MH_S 1
            }
        }
        ife MH_S 1
        {
            // the unit vector toward the camera, and its parts along (MH_DA) and across (MH_DB) the sprite angle
            add MH_VA 1024
            cos MH_UX MH_VA
            sin MH_UY MH_VA
            set MH_DA MH_UX
            mul MH_DA MH_CA
            set MH_T MH_UY
            mul MH_T MH_SA
            add MH_DA MH_T
            shiftr MH_DA 14
            set MH_DB MH_UX
            mul MH_DB MH_SA
            set MH_T MH_UY
            mul MH_T MH_CA
            sub MH_DB MH_T
            shiftr MH_DB 14
            set MH_T MH_XR
            mul MH_T MH_HX
            shiftr MH_T 10
            mul MH_T MH_DA
            shiftr MH_T 14
            add MH_AL MH_T
            set MH_T MH_XR
            mul MH_T MH_HY
            shiftr MH_T 10
            mul MH_T MH_DB
            shiftr MH_T 14
            add MH_AC MH_T
        }
    }
    // along = (cos a, sin a), across (the model's left) = (sin a, -cos a)
    set MH_OX MH_CA
    mul MH_OX MH_AL
    set MH_T MH_SA
    mul MH_T MH_AC
    add MH_OX MH_T
    shiftr MH_OX 14
    set MH_OY MH_SA
    mul MH_OY MH_AL
    set MH_T MH_CA
    mul MH_T MH_AC
    sub MH_OY MH_T
    shiftr MH_OY 14
    add MH_X MH_OX
    settspr .tsprx MH_X
    add MH_Y MH_OY
    settspr .tspry MH_Y
}
endevent
'''.splitlines()
open(os.path.join(setdir, 'mister', 'awol_views.con'), 'w', newline='\n').write('\n'.join(con) + '\n')
print('model tiles with views:', len(rows), 'models rendered:', nview)
open(os.path.join(setdir, 'mister', 'awol_mister.def'), 'w', newline='\n').write('\n'.join(lines) + '\n')
print(done, 'tiles written to', out)
