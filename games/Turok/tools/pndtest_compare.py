"""Compares mister/pndtest.cpp's frames: the Pinedra backend (pnd_A.ppm, pnd_B.ppm, drawn by the PC's GL driver)
against the software rasterizer (soft_A.ppm, soft_B.ppm), cell by cell of the 6 x 4 grid. Writes diff_A.ppm /
diff_B.ppm (the difference times 4) next to them. Pinedra port, 2026-12-07.
usage: pndtest_compare.py <dir> [cell names file]"""
import os, sys

COLS, ROWS = 6, 4

def read_ppm(path):
    data = open(path, 'rb').read()
    parts, pos = [], 0
    while len(parts) < 4:
        while data[pos:pos + 1].isspace(): pos += 1
        if data[pos:pos + 1] == b'#':
            while data[pos:pos + 1] not in (b'\n', b''): pos += 1
            continue
        start = pos
        while not data[pos:pos + 1].isspace(): pos += 1
        parts.append(data[start:pos])
    assert parts[0] == b'P6', path
    w, h = int(parts[1]), int(parts[2])
    return w, h, data[pos + 1:pos + 1 + w * h * 3]

def main():
    d = sys.argv[1]
    names = {}
    if len(sys.argv) > 2 and os.path.exists(sys.argv[2]):
        for line in open(sys.argv[2], encoding='utf-8', errors='replace'):
            if line.startswith('cell '):
                k, _, v = line[5:].partition(':')
                names[int(k)] = v.strip()
    worst = 0.0
    for frame in 'AB':
        w, h, a = read_ppm(os.path.join(d, 'soft_%s.ppm' % frame))
        w2, h2, b = read_ppm(os.path.join(d, 'pnd_%s.ppm' % frame))
        assert (w, h) == (w2, h2), 'sizes differ'
        diff = bytearray(len(a))
        for i in range(len(a)):
            diff[i] = min(255, abs(a[i] - b[i]) * 4)
        with open(os.path.join(d, 'diff_%s.ppm' % frame), 'wb') as f:
            f.write(b'P6\n%d %d\n255\n' % (w, h)); f.write(bytes(diff))
        print('frame %s (%s): mean / 95th percentile / max absolute difference per cell, 0..255' %
              (frame, 'inputs 2, 3 constant' if frame == 'A' else 'all inputs vary per vertex'))
        cw, ch = w // COLS, h // ROWS
        for c in range(COLS * ROWS):
            cx, cy = c % COLS, c // COLS
            vals = []
            # the cell's inside, two pixels in from the quad's edges (edge pixels differ by rasterization rules)
            for y in range(cy * ch + int(ch * 0.08) + 2, (cy + 1) * ch - int(ch * 0.08) - 2):
                row = y * w * 3
                for x in range(cx * cw + int(cw * 0.08) + 2, (cx + 1) * cw - int(cw * 0.08) - 2):
                    o = row + x * 3
                    vals.append(max(abs(a[o] - b[o]), abs(a[o + 1] - b[o + 1]), abs(a[o + 2] - b[o + 2])))
            vals.sort()
            mean = sum(vals) / len(vals)
            p95 = vals[int(len(vals) * 0.95)]
            worst = max(worst, mean)
            flag = '' if mean < 4 and p95 < 16 else ('  <- differs' if mean < 12 else '  <- DIFFERS')
            print('  cell %2d: %5.1f %4d %4d  %s%s' % (c, mean, p95, vals[-1], names.get(c, ''), flag))
    print('worst cell mean: %.1f' % worst)

main()
