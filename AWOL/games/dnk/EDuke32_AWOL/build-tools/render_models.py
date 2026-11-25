"""AWOL on the MiSTer (software renderer): sprites for the tiles the game only
draws as OpenGL models or pictures (2026-11-18).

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
dummy, tex, models, mscale = {}, {}, {}, {}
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
def render(frames, surfs, skins, frame_name, W, H, yaw_deg=35.0, pitch_deg=12.0, tpu=None):
    """Orthographic view of one frame, fitted into W x H, RGBA uint8. With
    tpu (texels per model unit) the box is sized to the view instead."""
    fi = frames.index(frame_name) if frame_name in frames else 0
    allv = np.concatenate([s[2][fi] for s in surfs]);
    # model space: z up; the view turns the model by yaw and looks slightly down
    ya, pa = np.radians(yaw_deg), np.radians(pitch_deg)
    cy, sy, cp, sp = np.cos(ya), np.sin(ya), np.cos(pa), np.sin(pa)
    def view(v):
        x = v[:, 0] * cy - v[:, 1] * sy; y = v[:, 0] * sy + v[:, 1] * cy; zz = v[:, 2]
        # camera along +y after yaw: screen x = x, screen up = z*cp - y*sp, depth = y*cp + z*sp
        return np.stack([x, zz * cp + y * sp, y * cp - zz * sp], axis=1)
    pv = view(allv); mn, mx = pv[:, :2].min(0), pv[:, :2].max(0); ext = np.maximum(mx - mn, 1e-3)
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
# ------------------------------------------------- the rotating vehicles
# A single view of a car always faces the player while the shadow decal the
# mappers stretched under it lies along the car's real heading (Jess,
# 2026-11-18: "shadows going the wrong way", "cars floating"). The vehicles
# become CON actors with an 8-view action (mister/awol_views.con, included
# from awol_mods.con): the engine then picks one of eight tiles by the angle
# between the sprite and the camera, like Duke's own enemies. View k is the
# model turned by 90 - 45k degrees (0 = its front toward the camera, 2 = its
# left side, 4 = its back, 6 = its right side), a little from above, standing
# on the bottom edge. The tiles are VIEW_OVERSAMPLE times the size the game's
# repeats would give (a Polymost model of scale s covers 0.64 s texels per
# model unit at any repeat) and the CON shifts the sprite's repeats right by
# 2 on its first tic, so the sprites are four times sharper than the 40x40
# previews. mdflags 1 (SPREXT_NOTMD) makes the engine use the view tiles
# although a model is defined for the tile.
VEHICLES = ['ARMYTANKER', 'HUMVEE', 'ARMYTRUCK', 'ARMYTRUCKSNOW', 'CONTAINER', 'CITYBUS', 'OLDCAR', 'COPCAR',
            'SEMICAB', 'SEMITRAILER', 'TRUCKSUV', 'TAXICAB', 'PANELVAN', 'STATIONWAGON', 'SEDAN', 'ARMYJEEP',
            'PANELVAN2', 'CARDAMAGE2']
# The views are taken level (pitch 0): a billboard stands on the floor at its near edge,
# so anything the camera saw from above (the far wheels, higher in the picture by the
# length times the sine of the pitch) floats in the game. The 6 degree views had the
# rear end of every car off the ground (Jess, 2026-11-18 15:50).
VIEW_OVERSAMPLE, VIEW_PITCH = 4, 0.0
names = {}
for l in z.read(find('data/awol_names.con')).decode('latin1').splitlines():
    m = re.match(r'\s*define\s+(\w+)\s+(\d+)', l)
    if m: names[m.group(1)] = int(m.group(2))
VIEW_BASE = (max([_e] + list(dummy) + list(tex) + list(models)) // 1000 + 1) * 1000
con = ['// AWOL on the MiSTer: the vehicles as 8-view rotating sprites (build-tools/render_models.py,',
       '// 2026-11-18): tiles %d and up, eight per vehicle, in mister/awol_mister.def. Included from' % VIEW_BASE,
       '// awol_mods.con, after every other CON. The actor code runs once per sprite: the repeats go',
       "// down to a quarter (the view tiles are four times the size the game's repeats expect) and",
       "// mdflags 1 keeps the engine from treating the tile as its model, which would draw view 0 only.",
       '// VEH_HX / VEH_HY: half the footprint along and across the sprite angle, in world units per',
       '// 256 of the (quartered) xrepeat. EVENT_ANIMATESPRITES below moves the drawn sprite from the',
       "// center of the footprint to its near edge (a billboard at the center stands on the middle of",
       '// the shadow decal the mappers laid under the car and looks like it floats, 2026-11-18).',
       'var VEH_INIT 0 2', 'var VEH_HX 0 2', 'var VEH_HY 0 2', 'var VEH_T 0 0', '']
nveh = 0
for vi, nm in enumerate(VEHICLES):
    t = names.get(nm)
    if t is None or t not in models:
        print('vehicle skipped (no model):', nm, t); continue
    mf, fname, skins = models[t]; sc = mscale.get(mf, 1.0)
    try:
        if mf not in cache: cache[mf] = load_model(mf)
        frames, surfs = cache[mf]
        sk = {k: load_skin(v) for k, v in skins.items()}
        base = VIEW_BASE + 8 * nveh
        fi = frames.index(fname) if fname in frames else 0
        allv = np.concatenate([s[2][fi] for s in surfs])
        # half footprint in world units per 256 of the quartered repeat: a model unit is
        # 0.01 * scale * (4 * repeat / 64) * 1024 world units = 0.64 * scale * repeat
        hx = int(round((allv[:, 0].max() - allv[:, 0].min()) / 2 * 0.64 * sc * 256))
        hy = int(round((allv[:, 1].max() - allv[:, 1].min()) / 2 * 0.64 * sc * 256))
        for k in range(8):
            img = render(frames, surfs, sk, fname, 0, 0, yaw_deg=90.0 - 45.0 * k, pitch_deg=VIEW_PITCH, tpu=0.64 * sc * VIEW_OVERSAMPLE)
            img.save(os.path.join(out, '%d.png' % (base + k)))
            lines.append('tilefromtexture %d { file "mister/tiles/%d.png" }' % (base + k, base + k))
        con += ['action VIEW_%s %d 1 8 1 1' % (nm, base - t), 'useractor notenemy %s 0 VIEW_%s' % (nm, nm),
                '    ife VEH_INIT 0', '    {', '        set VEH_INIT 1',
                '        geta .xrepeat VEH_T', '        shiftr VEH_T 2', '        seta .xrepeat VEH_T',
                '        geta .yrepeat VEH_T', '        shiftr VEH_T 2', '        seta .yrepeat VEH_T',
                '        seta .mdflags 1', '        set VEH_HX %d' % hx, '        set VEH_HY %d' % hy, '    }', 'enda', '']
        nveh += 1; print('vehicle', nm, t, mf, 'scale', sc, 'tiles', base, '..', base + 7, 'size', img.size)
    except Exception as e:
        print('vehicle failed', nm, mf, e)
con += '''// The drawn sprite moves from the center of the vehicle to the near edge of its footprint
// (a, b: along and across the sprite angle; the offset is a*hx*(a.v) + b*hy*(b.v) with v the
// unit vector toward the player), after the game's own EVENT_ANIMATESPRITES code, which puts
// the sprite back at the stored model position first.
var VEH_I 0 0
var VEH_A 0 0
var VEH_CA 0 0
var VEH_SA 0 0
var VEH_DX 0 0
var VEH_DY 0 0
var VEH_D 0 0
var VEH_DA 0 0
var VEH_DB 0 0
var VEH_HXW 0 0
var VEH_HYW 0 0
var VEH_OX 0 0
var VEH_OY 0 0
appendevent EVENT_ANIMATESPRITES
{
    gettspr .tsprowner VEH_I
    ifg actorvar[VEH_I].VEH_HX 0
    {
        geta[VEH_I].ang VEH_A
        cos VEH_CA VEH_A
        sin VEH_SA VEH_A
        set VEH_DX player[].posx
        sub VEH_DX sprite[VEH_I].x
        set VEH_DY player[].posy
        sub VEH_DY sprite[VEH_I].y
        shiftr VEH_DX 4
        shiftr VEH_DY 4
        set VEH_D VEH_DX
        mul VEH_D VEH_DX
        set VEH_T VEH_DY
        mul VEH_T VEH_DY
        add VEH_D VEH_T
        sqrt VEH_D VEH_D
        ifg VEH_D 0
        {
            set VEH_DA VEH_CA
            mul VEH_DA VEH_DX
            set VEH_T VEH_SA
            mul VEH_T VEH_DY
            add VEH_DA VEH_T
            div VEH_DA VEH_D
            set VEH_DB VEH_SA
            mul VEH_DB VEH_DX
            mul VEH_DB -1
            set VEH_T VEH_CA
            mul VEH_T VEH_DY
            add VEH_DB VEH_T
            div VEH_DB VEH_D
            geta[VEH_I].xrepeat VEH_HXW
            mul VEH_HXW actorvar[VEH_I].VEH_HX
            shiftr VEH_HXW 8
            geta[VEH_I].xrepeat VEH_HYW
            mul VEH_HYW actorvar[VEH_I].VEH_HY
            shiftr VEH_HYW 8
            set VEH_OX VEH_CA
            mul VEH_OX VEH_HXW
            shiftr VEH_OX 14
            mul VEH_OX VEH_DA
            shiftr VEH_OX 14
            set VEH_T VEH_SA
            mul VEH_T VEH_HYW
            shiftr VEH_T 14
            mul VEH_T VEH_DB
            shiftr VEH_T 14
            sub VEH_OX VEH_T
            set VEH_OY VEH_SA
            mul VEH_OY VEH_HXW
            shiftr VEH_OY 14
            mul VEH_OY VEH_DA
            shiftr VEH_OY 14
            set VEH_T VEH_CA
            mul VEH_T VEH_HYW
            shiftr VEH_T 14
            mul VEH_T VEH_DB
            shiftr VEH_T 14
            add VEH_OY VEH_T
            gettspr .tsprx VEH_T
            add VEH_T VEH_OX
            settspr .tsprx VEH_T
            gettspr .tspry VEH_T
            add VEH_T VEH_OY
            settspr .tspry VEH_T
        }
    }
}
endevent
'''.splitlines()
open(os.path.join(setdir, 'mister', 'awol_views.con'), 'w', newline='\n').write('\n'.join(con) + '\n')
print('vehicles with 8 views:', nveh)
open(os.path.join(setdir, 'mister', 'awol_mister.def'), 'w', newline='\n').write('\n'.join(lines) + '\n')
print(done, 'tiles written to', out)
