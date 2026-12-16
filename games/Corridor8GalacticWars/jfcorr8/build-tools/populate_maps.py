"""Corridor 8: content for the mission maps (c8design.c plays ABLEV1-10, LES and
LES2 as three missions of four maps). ablev2-10 of the prototype are bare
geometry (no enemies, items, switches or exits) and no map has an exit. ablev5's
start drops into a sunken hall whose lifts were never tagged; they are tagged here
(LIFTS) and ablev5 is the second map of mission 2, before the developers' big test
map testa (2026-12-15). This
script adds, by rule and the same way every time:
- an exit switch (sprite switch, hitag 9999) in the room farthest from the start
- enemies (ablev maps only: les and les2 have theirs), health, ammo, armor,
  one or two new weapons, power-ups
- a FIRST AID station and an AMMO BAY on walls (wall lo-tag 4110, charge in extra)
- secret rooms in dead ends, with the mission's secondary objectives
- a Camera Eye from the second map of each mission on
- on maps with doors: one door on the way to the exit locked with a pass card,
  and the card on this side of it
usage: populate_maps.py <set folder>   (the prototype's maps stay as <map>.orig)
WindyCityJess, 2026-12-14, developed with the assistance of AI."""
import os, sys, math, random, zlib, collections, shutil
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from c8map import Map

MISSIONS = [['ablev1', 'ablev2', 'ablev3', 'les'], ['ablev4', 'testa', 'ablev6', 'les2'],
            ['ablev7', 'ablev8', 'ablev9', 'ablev10']]
# maps played between the ones above: (name, mission, the map it follows); filled like that map's
# successor, so the maps of MISSIONS keep the content they had (2026-12-15)
EXTRA = [('ablev5', 1, 0)]
# lifts the prototype left untagged: map -> {sector: lotag}. ablev5's start drops into a sunken hall whose
# four small pads (sectors 1, 4, 24, 29) stand at the floor of the rooms around it: platform lifts (204),
# down on Use and back up; sector 28, a pad at the hall's floor under an alcove, rises (221).
LIFTS = {'ablev5': {1: 204, 4: 204, 24: 204, 29: 204, 28: 221}}
LIFTTAGS = {204, 210, 221}
DOORS = {200, 201, 202, 203, 205, 206, 207}
AVOID = {4, 5, 7, 11, 16, 204, 208, 209, 210, 211, 212, 213, 214, 215, 216, 217, 218, 219, 220, 221}
ENEMYPIC = 3883
# pickups: lotag -> (picture, repeat)
PIC = {2011: (1031, 40), 2012: (4023, 30), 2007: (1029, 26), 2008: (1029, 26), 2010: (283, 32), 2047: (282, 32),
       2048: (1028, 20), 2018: (263, 36), 2019: (264, 36), 2015: (265, 28), 8: (284, 36), 17: (285, 36),
       2005: (286, 40), 2001: (287, 40), 82: (288, 40), 2003: (289, 40), 2004: (290, 40), 2006: (291, 40),
       2022: (256, 36), 2023: (257, 36), 2024: (258, 36), 2025: (259, 36), 2026: (260, 36), 2045: (261, 36),
       4102: (262, 36), 5: (266, 28), 13: (267, 28), 6: (268, 28), 4103: (269, 28), 4104: (270, 28),
       4100: (271, 40), 4105: (278, 40)}
WEAPONS = [2005, 2001, 82, 2003, 2004, 2006]
POWERS = [2022, 2026, 2024, 2045, 2025, 4102, 2023, 2022, 2026, 2024, 2045, 2025]
CARDS = {'ablev1': (5, 0), 'les': (4103, 3), 'les2': (4104, 4)}   # card sprite tag, INV_ number

def sprite(**kw):
    s = dict(x=0, y=0, z=0, cstat=0, picnum=0, shade=0, pal=0, clipdist=32, filler=0, xrepeat=40, yrepeat=40,
             xoffset=0, yoffset=0, sectnum=0, statnum=0, ang=0, owner=-1, xvel=0, yvel=0, zvel=0, lotag=0, hitag=0,
             extra=-1)
    s.update(kw); return s

def seglen(m, w):
    a = m.walls[w]; b = m.walls[a['point2']]; return math.hypot(b['x'] - a['x'], b['y'] - a['y'])

def segdist(px, py, a, b):
    ax, ay, bx, by = a['x'], a['y'], b['x'], b['y']; dx, dy = bx - ax, by - ay; L = dx * dx + dy * dy
    t = 0 if L == 0 else max(0, min(1, ((px - ax) * dx + (py - ay) * dy) / L))
    return math.hypot(px - ax - t * dx, py - ay - t * dy)

def clear_of_walls(m, s, x, y, r):
    for w in m.sector_walls(s):
        if segdist(x, y, m.walls[w], m.walls[m.walls[w]['point2']]) < r: return False
    return True

def graph(m, skip=None):
    """walkable links between sectors: steps a player can climb, openings to pass, doors"""
    g = collections.defaultdict(set)
    for s, sec in enumerate(m.sectors):
        for w in m.sector_walls(s):
            n = m.walls[w]['nextsector']
            if n < 0 or n == skip or s == skip: continue
            ns = m.sectors[n]
            door = sec['lotag'] in DOORS or ns['lotag'] in DOORS
            if getattr(m, 'lifts', False) and (sec['lotag'] in LIFTTAGS or ns['lotag'] in LIFTTAGS):
                door = True                # a lift reaches the floors on both sides
            up = sec['floorz'] - ns['floorz']
            gap = min(sec['floorz'], ns['floorz']) - max(sec['ceilingz'], ns['ceilingz'])
            if door or (up <= 40 << 8 and gap >= 40 << 8): g[s].add(n)
    return g

def bfs(g, start):
    d = {start: 0}; q = collections.deque([start])
    while q:
        s = q.popleft()
        for n in g[s]:
            if n not in d: d[n] = d[s] + 1; q.append(n)
    return d

def point_in(m, s, rnd, r=192, tries=60):
    xs = [m.walls[w]['x'] for w in m.sector_walls(s)]; ys = [m.walls[w]['y'] for w in m.sector_walls(s)]
    cx, cy = m.center(s)
    if m.inside(cx, cy, s) and clear_of_walls(m, s, cx, cy, r) and rnd.random() < 0.3: return cx, cy
    for _ in range(tries):
        x = rnd.randint(min(xs), max(xs)); y = rnd.randint(min(ys), max(ys))
        if m.inside(x, y, s) and clear_of_walls(m, s, x, y, r): return x, y
    return None

def tag_doors(m):
    """the prototype's untagged doors: closed sectors (ceiling on the floor) between two rooms"""
    n = 0
    for s, sec in enumerate(m.sectors):
        if sec['lotag'] == 0 and sec['floorz'] - sec['ceilingz'] < 8 << 8 and len(m.neighbors(s)) >= 2:
            sec['lotag'] = 200; sec['extra'] = 25; n += 1
    return n

# tiles with see-through (255) pixels that the prototype put on walls Build draws solid, so the see-through color
# showed as magenta bars (2026-12-16): 23 = the "5-A Storage Center" sign (ablev1's step edges, testa), 42 = a
# sloped railing (testa). Those walls take the texture of the wall next to them.
SEETHROUGH = {23, 42}

def fix_seethrough(m):
    n = 0
    for s in range(len(m.sectors)):
        ws = list(m.sector_walls(s))
        for i, w in enumerate(ws):
            if m.walls[w]['picnum'] not in SEETHROUGH: continue
            pic = None
            for d in range(1, len(ws)):
                for c in (ws[(i - d) % len(ws)], ws[(i + d) % len(ws)]):
                    if m.walls[c]['picnum'] not in SEETHROUGH: pic = m.walls[c]['picnum']; break
                if pic is not None: break
            nw = m.walls[w]['nextwall']
            if pic is None and nw >= 0 and m.walls[nw]['picnum'] not in SEETHROUGH:
                pic = m.walls[nw]['picnum']   # a sector walled only with them: the other side's texture
            if pic is None and nw >= 0:
                for c in m.sector_walls(m.walls[w]['nextsector']):
                    if m.walls[c]['picnum'] not in SEETHROUGH: pic = m.walls[c]['picnum']; break
            if pic is not None: m.walls[w]['picnum'] = pic; n += 1
    return n

def populate(m, name, mi, k, seed):
    rnd = random.Random(seed)
    m.seethrough = fix_seethrough(m)
    doors = tag_doors(m) if name.startswith(('ablev', 'test')) else 0
    if name in LIFTS:
        for s, tag in LIFTS[name].items():
            sec = m.sectors[s]
            if sec['lotag'] or sec['hitag']: raise SystemExit('%s: sector %d is tagged already' % (name, s))
            sec['lotag'] = tag; sec['extra'] = 25
        m.lifts = True
    g = graph(m); depth = bfs(g, m.sect)
    used = collections.Counter()
    def ok(s):
        sec = m.sectors[s]
        return (sec['lotag'] not in DOORS and sec['lotag'] not in AVOID and sec['floorz'] - sec['ceilingz'] >= 48 << 8
                and m.area(s) >= 192 * 192)
    cand = sorted([s for s in depth if ok(s)], key=lambda s: depth[s])
    if not cand: raise SystemExit('%s: no room for anything' % name)
    far = max(cand, key=lambda s: (depth[s], m.area(s)))
    added = collections.Counter()
    if doors: added['door'] = doors
    added['reach'] = '%d/%d' % (len(depth), len(m.sectors))

    def put(s, lotag, **kw):
        p = point_in(m, s, rnd)
        if p is None: return False
        pic, rep = PIC.get(lotag, (0, 40))
        m.sprites.append(sprite(x=p[0], y=p[1], z=m.sectors[s]['floorz'], sectnum=s, picnum=pic, xrepeat=rep,
                                yrepeat=rep, lotag=lotag, ang=rnd.randrange(2048), **kw))
        used[s] += 1; added[lotag] += 1; return True

    def spread(n, lotag, mind=1, cap=2, **kw):
        pool = [s for s in cand if depth[s] >= mind and s != m.sect] or cand
        for _ in range(n * 6):
            if n <= 0: break
            s = rnd.choice(pool)
            if used[s] >= cap: continue
            if put(s, lotag, **kw): n -= 1

    # the exit: a keypad switch on a wall of the farthest room, facing in
    walls = [w for w in m.sector_walls(far) if m.walls[w]['nextwall'] < 0 and seglen(m, w) >= 256]
    w = max(walls, key=lambda w: seglen(m, w)) if walls else None
    if w is not None:
        a = m.walls[w]; b = m.walls[a['point2']]
        mx, my = (a['x'] + b['x']) // 2, (a['y'] + b['y']) // 2
        ang = (int(round(math.atan2(b['y'] - a['y'], b['x'] - a['x']) * 1024 / math.pi)) - 512) & 2047
        nx, ny = int(round(math.cos(ang * math.pi / 1024) * 8)), int(round(math.sin(ang * math.pi / 1024) * 8))
        m.sprites.append(sprite(x=mx + nx, y=my + ny, z=m.sectors[far]['floorz'] - (24 << 8), sectnum=far,
                                picnum=766, cstat=16, xrepeat=10, yrepeat=12, ang=ang, lotag=4004, hitag=9999, extra=0))
    else:
        put(far, 4004, hitag=9999, extra=0); m.sprites[-1].update(picnum=766, cstat=16, xrepeat=10, yrepeat=12)
    added['exit'] += 1

    # enemies on the empty prototype maps
    have = sum(1 for s in m.sprites if s['picnum'] == ENEMYPIC)
    if have < 8:
        n = max(6, min(26, len(cand) // 3 + 2 * k)) - have
        pool = [s for s in cand if depth[s] >= 2] or cand
        for _ in range(n * 6):
            if n <= 0: break
            s = rnd.choice(pool)
            if used[s] >= 2: continue
            p = point_in(m, s, rnd, r=160)
            if p is None: continue
            st = rnd.choice((260, 261, 261, 260, 258))
            m.sprites.append(sprite(x=p[0], y=p[1], z=m.sectors[s]['floorz'], sectnum=s, picnum=ENEMYPIC, cstat=257,
                                    xrepeat=48, yrepeat=36, statnum=st, ang=rnd.randrange(2048),
                                    xvel=rnd.choice((130, 130, 450)), yvel=256, extra=1000))
            used[s] += 1; added['enemy'] += 1; n -= 1

    # supplies
    spread(3, 2011); spread(1 + (k >= 2), 2012, mind=2); spread(3, 2007); spread(2, 2008); spread(1, 2010)
    spread(2, 2047); spread(1, 2048, mind=2); spread(1, 2018); spread(3, 2015)
    if k >= 2: spread(1, 2019, mind=3)
    if k == 1: spread(1, 8, mind=2)
    if k == 3: spread(1, 17, mind=2)
    for wt in (WEAPONS[(mi * 2 + k) % len(WEAPONS)], WEAPONS[(mi * 2 + k + 1) % len(WEAPONS)]): spread(1, wt, mind=1)
    spread(1, POWERS[(mi * 4 + k) % len(POWERS)], mind=2)

    # wall units: FIRST AID and AMMO BAY on solid walls of mid-distance rooms
    mid = [s for s in cand if 1 <= depth[s] <= max(2, depth[far] // 2) and s != far] or cand
    def unit(pic, charge):
        best = None
        for s in mid:
            h = m.sectors[s]['floorz'] - m.sectors[s]['ceilingz']
            for w in m.sector_walls(s):
                if m.walls[w]['nextwall'] >= 0 or m.walls[w]['lotag']: continue
                L = seglen(m, w)
                if 600 <= L <= 2400:
                    score = abs(L - 1408) + rnd.random() * 300
                    if best is None or score < best[0]: best = (score, w, h)
        if best is None: return
        _, w, h = best; wal = m.walls[w]
        wal.update(picnum=pic, lotag=4110, extra=charge, xrepeat=11, yrepeat=max(2, min(255, round(262144 / max(h, 4096)))),
                   xpanning=0, ypanning=0, cstat=wal['cstat'] & ~(1 | 4 | 8 | 256))
        added['unit%d' % pic] += 1
    unit(1032, 600); unit(279, 300)

    # secret rooms in dead ends, the objectives there (or in the farthest places)
    dead = [s for s in cand if len(g[s]) == 1 and s not in (m.sect, far) and depth[s] >= 2]
    rnd.shuffle(dead)
    secrets = [s for s in dead if m.sectors[s]['lotag'] == 0][:2]
    for s in secrets: m.sectors[s]['lotag'] = 9; added['secret'] += 1
    spots = secrets + sorted([s for s in cand if s not in secrets and s != far], key=lambda s: -depth[s])[:4]
    n = 2
    for s in spots:
        if n and put(s, 4100): n -= 1
    for s in secrets: put(s, POWERS[(mi * 4 + k + 3) % len(POWERS)])

    # the Camera Eye
    if k >= 1:
        big = sorted([s for s in cand if depth[s] >= 2], key=lambda s: -m.area(s))[:3] or cand
        s = rnd.choice(big); cx, cy = m.center(s); p = (cx, cy) if m.inside(cx, cy, s) else None
        for s2 in [s] + [b for b in big if b != s]:   # an L-shaped room: a point inside it instead
            if p is not None: break
            p = point_in(m, s2, rnd, r=256); s = s2
        if p is not None:
            cx, cy = p
            m.sprites.append(sprite(x=cx, y=cy, z=(m.sectors[s]['floorz'] + m.sectors[s]['ceilingz']) // 2, sectnum=s,
                                    picnum=278, lotag=4105, ang=rnd.randrange(2048)))
            added['eye'] += 1

    # a door on the way to the exit locked with a pass card, the card on this side
    if name in CARDS:
        tag, inv = CARDS[name]
        doors = [s for s in depth if m.sectors[s]['lotag'] in DOORS]
        best = None
        for d in doors:
            reach = bfs(graph(m, skip=d), m.sect)
            if far in reach or d == m.sect: continue
            here = [s for s in cand if s in reach and s != m.sect]
            if len(here) < 3: continue
            if best is None or len(here) < len(best[1]): best = (d, here)
        behind = []
        if not best:                       # no door guards the exit (les: many ways round): lock the door to the
            for d in doors:                # biggest side area instead, a power-up waits behind it (2026-12-15)
                if d == m.sect: continue
                reach = bfs(graph(m, skip=d), m.sect)
                cut = [s for s in cand if s not in reach and s != d]
                here = [s for s in cand if s in reach and s != m.sect]
                if len(cut) >= 1 and len(here) >= 3 and (not behind or len(cut) > len(behind)):
                    best, behind = (d, here), cut
        if best:
            d, here = best; sec = m.sectors[d]
            speed = sec['extra'] & 0xFF if sec['extra'] >= 0 else 25
            v = ((125 + inv) << 8) | speed; sec['extra'] = v - 65536 if v >= 32768 else v
            far_here = sorted(here, key=lambda s: -depth[s])
            for s in far_here:
                if put(s, tag): break
            for s in sorted(behind, key=lambda s: -m.area(s)):
                if put(s, POWERS[(mi * 4 + k + 6) % len(POWERS)]): added['behind lock'] += 1; break
            added['lock'] += 1
    return added

def main():
    c = sys.argv[1]
    order = [(mi, k, name) for mi, maps in enumerate(MISSIONS) for k, name in enumerate(maps)]
    order += [(mi, k + 1, name) for name, mi, k in EXTRA]
    for mi, k, name in order:
        p = os.path.join(c, name + '.map'); o = p + '.orig'
        if not os.path.exists(o): shutil.copy(p, o)
        m = Map(o)
        added = populate(m, name, mi, k, zlib.crc32(name.encode()))
        if len(m.sprites) > 4096: raise SystemExit('%s: too many sprites' % name)
        m.save(p)
        extra = ' see-through walls fixed %d' % m.seethrough if m.seethrough else ''
        print('%-8s %s%s' % (name, dict(sorted(added.items(), key=lambda kv: str(kv[0]))), extra))

if __name__ == '__main__':
    main()
