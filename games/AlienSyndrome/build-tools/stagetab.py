#!/usr/bin/env python3
"""Stage tables of Alien Syndrome (PS2) for the port: what the game program places in a stage.

  stagetab.py <AS.ELF> <stage 0-5> <out.txt> [Path.fbc folder]

Reads the program's per-stage tables (docs/logic_stage_player.md) and, with the unpacked Path.fbc folder of the
stage, the enemy path splines. Writes a text file for pinedra/as_view.c, one record per line:

  start x z                                   the players' start point (player 2 stands 135 to +x)
  bossstart x z                               the same for the boss room
  item type x y z rx ry rz sx sy sz           items (0-8), prisoners (9-14), map terminals (100)
  door type x y z rx ry rz                    0 = opens when a player is near, 1 = exit door
  trig id mode maxx maxy maxz minx miny minz e0 e1 e2 e3     1 = camera zone, 4 / 5 = exit for player 1 / 2
  enemy id x y z                              an enemy placement record (id 0xF = a nest of stage 1)
  path n x z x z ...                          a closed patrol path of n points
"""
import os
import struct
import sys

BASE = 0xFFF80
ITEMS, DOORS, TRIGS, ENEMIES = 0x2E4B00, 0x2E4B20, 0x2E4B40, 0x2D3E30
START = [(0, 225), (-600, 222), (-300, 427), (5, 2210), (10, 230), (-1990, 2730), (0, 800)]
BOSS = [(-150, 1000), (-150, 1000), (-150, 2100), (-150, 1000), (-150, 0), (-150, 1000), (-150, 600)]


def main():
    if len(sys.argv) < 4:
        print(__doc__)
        return 1
    d = open(sys.argv[1], "rb").read()
    stage = int(sys.argv[2])

    def table(addr):
        return struct.unpack_from("<I", d, addr - BASE + 4 * stage)[0] - BASE

    out = ["start %g %g" % START[stage], "bossstart %g %g" % BOSS[stage]]
    o = table(ITEMS)
    while struct.unpack_from("<i", d, o)[0] != -1:
        r = struct.unpack_from("<i9f", d, o)
        out.append("item %d " % r[0] + " ".join("%g" % v for v in r[1:]))
        o += 40
    o = table(DOORS)
    while struct.unpack_from("<i", d, o)[0] != -1:
        r = struct.unpack_from("<i6f", d, o)
        out.append("door %d " % r[0] + " ".join("%g" % v for v in r[1:]))
        o += 28
    o = table(TRIGS)
    while struct.unpack_from("<i", d, o)[0] != 0:
        r = struct.unpack_from("<2i10f", d, o)
        out.append("trig %d %d " % r[:2] + " ".join("%g" % v for v in r[2:]))
        o += 48
    o = table(ENEMIES)
    while struct.unpack_from("<i", d, o)[0] != 0x3C:
        r = struct.unpack_from("<2i3f", d, o)
        if r[0] not in (0x2B, 0x2C, 0x30, 0x34):        # those records only start a task; the places are in tables below
            out.append("enemy %d %g %g %g" % (r[0], r[2], r[3], r[4]))
        o += 60
    if stage == 4:              # stage 4 keeps two more position tables in the program: its 21 SpitBs and 13 spawn spots
        for addr, count, ident in ((0x2D5FE0, 21, 0x2B), (0x2D6090, 13, 0x2C)):
            for i in range(count):
                x, z = struct.unpack_from("<2f", d, addr - BASE + 8 * i)
                out.append("enemy %d %g 0 %g" % (ident, x, z))
    if stage == 5:              # stage 5: the 17 spots Twist Cs walk out of and the 32 home points of the Twist Bs
        for addr, count, ident in ((0x2D6E30, 17, 0x34), (0x2D6EC0, 32, 0x30)):
            for i in range(count):
                x, z = struct.unpack_from("<2f", d, addr - BASE + 8 * i)
                out.append("enemy %d %g 0 %g" % (ident, x, z))
    if len(sys.argv) > 4:
        for n in sorted(os.listdir(sys.argv[4])):
            if not n.lower().endswith(".spl"):
                continue
            s = open(os.path.join(sys.argv[4], n), "rb").read()
            cnt, typ = struct.unpack_from("<2I", s, 44)
            pts = struct.unpack_from("<%df" % (cnt * 3), s, 52)
            out.append("path %d " % cnt + " ".join("%g %g" % (pts[i * 3], pts[i * 3 + 2]) for i in range(cnt)))
    with open(sys.argv[3], "w", newline="\n") as f:
        f.write("\n".join(out) + "\n")
    kinds = {}
    for line in out:
        kinds[line.split()[0]] = kinds.get(line.split()[0], 0) + 1
    print("wrote %s: %s" % (sys.argv[3], ", ".join("%d %s" % (v, k) for k, v in kinds.items())))
    return 0


if __name__ == "__main__":
    sys.exit(main())
