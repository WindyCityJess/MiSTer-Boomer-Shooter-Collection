# trace each LIGHT_SPRITE path (spawner x,y; y -= 256 per tic, 200 tics) through scene.map's sectors
import struct, sys
d = open(sys.argv[1], 'rb').read(); pic = int(sys.argv[2])
ver, = struct.unpack_from('<i', d, 0); o = 4 + 4*3 + 2 + 2
ns, = struct.unpack_from('<H', d, o); o += 2
secs = [struct.unpack_from('<hh', d, o + 40*i) for i in range(ns)]; o += 40*ns
nw, = struct.unpack_from('<H', d, o); o += 2
walls = [struct.unpack_from('<iihhh', d, o + 32*i) for i in range(nw)]; o += 32*nw
nsp, = struct.unpack_from('<H', d, o); o += 2
spr = [struct.unpack_from('<iiihhbBBBBBbbhh', d, o + 44*i) for i in range(nsp)]
def inside(x, y, s):
    wp, wn = secs[s]; c = 0
    for w in range(wp, wp + wn):
        x1, y1, p2 = walls[w][0], walls[w][1], walls[w][2]
        x2, y2 = walls[p2][0], walls[p2][1]
        if (y1 > y) != (y2 > y):
            if x1 + (y - y1) * (x2 - x1) / (y2 - y1) > x: c ^= 1
    return c
def sect(x, y): 
    for s in range(ns):
        if inside(x, y, s): return s
    return -1
print('map v', ver, 'sectors', ns, 'walls', nw, 'sprites', nsp)
n = bad = 0
for i, s in enumerate(spr):
    x, y, z, cstat, picnum, shade, pal = s[0], s[1], s[2], s[3], s[4], s[5], s[6]
    if picnum != pic or pal != 5: continue
    n += 1; seq = []; out = False; reenter = None
    for t in range(1, 201):
        yy = y - 256*t; sc = sect(x, yy)
        if sc < 0: out = True
        elif out: reenter = t; break
        if out and t > 1 and sc < 0 and seq and seq[-1] >= 0: pass
        seq.append(sc)
    first_out = next((t+1 for t, v in enumerate(seq) if v < 0), None)
    if reenter: bad += 1
    print(f'spawner {i} at {x},{y}: leaves at tic {first_out}, re-enters {reenter}')
print('spawners', n, 're-entering', bad)
