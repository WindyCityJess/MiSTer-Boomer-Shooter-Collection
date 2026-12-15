"""Corridor 8 map files (Build map version 7): read, change and write them.
usage: c8map.py <map>...   prints what each map holds (enemies, items, keys, exits).
WindyCityJess, 2026-12-14, developed with the assistance of AI."""
import struct, sys, os, collections

SEC = ('wallptr wallnum ceilingz floorz ceilingstat floorstat ceilingpicnum ceilingheinum ceilingshade '
       'ceilingpal ceilingxpanning ceilingypanning floorpicnum floorheinum floorshade floorpal floorxpanning '
       'floorypanning visibility filler lotag hitag extra').split()
SECF = '<hhiiHHhhbBBBhhbBBBBBhhh'
WAL = ('x y point2 nextwall nextsector cstat picnum overpicnum shade pal xrepeat yrepeat xpanning ypanning '
       'lotag hitag extra').split()
WALF = '<iihhhHhhbBBBBBhhh'
SPR = ('x y z cstat picnum shade pal clipdist filler xrepeat yrepeat xoffset yoffset sectnum statnum ang '
       'owner xvel yvel zvel lotag hitag extra').split()
SPRF = '<iiiHhbBBBBBbbhhhhhhhhhh'
assert struct.calcsize(SECF) == 40 and struct.calcsize(WALF) == 32 and struct.calcsize(SPRF) == 44


class Map:
    def __init__(self, path):
        d = open(path, 'rb').read(); o = 0
        self.version, self.x, self.y, self.z, self.ang, self.sect = struct.unpack_from('<iiiihh', d, o); o += 20
        def block(fmt, names):
            nonlocal o
            n, = struct.unpack_from('<H', d, o); o += 2; sz = struct.calcsize(fmt); out = []
            for i in range(n):
                out.append(dict(zip(names, struct.unpack_from(fmt, d, o)))); o += sz
            return out
        self.sectors = block(SECF, SEC); self.walls = block(WALF, WAL); self.sprites = block(SPRF, SPR)

    def save(self, path):
        out = [struct.pack('<iiiihh', self.version, self.x, self.y, self.z, self.ang, self.sect)]
        for fmt, names, rows in ((SECF, SEC, self.sectors), (WALF, WAL, self.walls), (SPRF, SPR, self.sprites)):
            out.append(struct.pack('<H', len(rows)))
            out += [struct.pack(fmt, *[r[k] for k in names]) for r in rows]
        open(path, 'wb').write(b''.join(out))

    # geometry helpers
    def sector_walls(self, s):
        sec = self.sectors[s]; return range(sec['wallptr'], sec['wallptr'] + sec['wallnum'])

    def inside(self, x, y, s):
        c = 0
        for w in self.sector_walls(s):
            a = self.walls[w]; b = self.walls[a['point2']]
            y1, y2 = a['y'] - y, b['y'] - y
            if (y1 ^ y2) < 0:
                x1, x2 = a['x'] - x, b['x'] - x
                if (x1 ^ x2) >= 0: c ^= x1 < 0
                else: c ^= ((x1 * y2 - x2 * y1) ^ y2) < 0
        return bool(c)

    def area(self, s):
        a = 0
        for w in self.sector_walls(s):
            p = self.walls[w]; q = self.walls[p['point2']]; a += p['x'] * q['y'] - q['x'] * p['y']
        return abs(a) / 2

    def center(self, s):
        ws = [self.walls[w] for w in self.sector_walls(s)]
        return sum(w['x'] for w in ws) // len(ws), sum(w['y'] for w in ws) // len(ws)

    def neighbors(self, s):
        return {self.walls[w]['nextsector'] for w in self.sector_walls(s) if self.walls[w]['nextsector'] >= 0}


ENEMY = {7: 'spider boss', 9: 'sergeant', 16: 'cyber boss', 58: 'spectre', 64: 'archvile', 65: 'chaingunner',
         66: 'revenant', 67: 'mancubus', 68: 'arachnotron', 69: 'hellknight', 71: 'pain elemental', 84: 'wolfss',
         88: 'boss brain', 89: 'boss shooter', 3001: 'imp', 3002: 'demon', 3003: 'baron', 3004: 'former human',
         3005: 'cacodemon', 3006: 'lost soul'}
KEY = {5: 'blue key', 6: 'yellow key', 13: 'red key', 38: 'red skull', 39: 'yellow skull', 40: 'blue skull'}
START = {1, 2, 3, 4, 11, 4000, 4001, 4002, 4003}


def summary(m):
    c = collections.Counter(); keys = collections.Counter(); items = collections.Counter(); other = collections.Counter()
    for s in m.sprites:
        t = s['lotag']
        if t in ENEMY: c[ENEMY[t]] += 1
        elif t in KEY: keys[KEY[t]] += 1
        elif 2001 <= t <= 2049 or t in (8, 17, 82, 83): items[t] += 1
        elif t in START: other['start%d' % t] += 1
        elif t: other[t] += 1
    exits = [('sprite', i) for i, s in enumerate(m.sprites) if s['lotag'] == 4004 and s['hitag'] == 9999]
    exits += [('wall', i) for i, w in enumerate(m.walls) if w['lotag'] == 203 and w['hitag'] == 9999]
    secret = sum(1 for s in m.sectors if s['lotag'] == 9)
    return dict(sectors=len(m.sectors), walls=len(m.walls), sprites=len(m.sprites), enemies=dict(c),
                enemy_total=sum(c.values()), keys=dict(keys), items=dict(items), exits=exits, secrets=secret,
                other=dict(other))


if __name__ == '__main__':
    for p in sys.argv[1:]:
        m = Map(p); s = summary(m)
        print('%-14s v%d sec %4d wal %5d spr %4d | enemies %3d %s' % (os.path.basename(p), m.version, s['sectors'],
              s['walls'], s['sprites'], s['enemy_total'], s['enemies']))
        print('    keys %s exits %s secrets %d items %s' % (s['keys'], s['exits'], s['secrets'], s['items']))
        print('    other %s' % s['other'])
