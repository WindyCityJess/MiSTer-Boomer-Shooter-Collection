#!/usr/bin/env python3
"""make_padmap.py: an 8BitDo Pro 2 (D-input) map for a hybrid core's set, so A chooses in its menus (QOL.txt; the
SS1 tests of 2026-12-14). Main_MiSTer's own default for this pad on Danik's cores puts the J1 list's Menu OK on Y
or nowhere: A chose nothing in Half-Life, Quake II, Descent and the racers.

The map (Main_MiSTer's input map, v3): 32 little-endian u32, the d-pad right left down up (the hat), then the J1
slots in the core's order. The first eight J1 entries (each core's game actions, Menu last) go on A B X Y L R
Select Start, as the J1 list's order means them; the core's Menu OK goes on A too and Menu Back on B, so a menu
takes A / B as OK / Back while the game keeps its actions on them.

  make_padmap.py OUT.map --jn LIST [--actions N] [--ok-slot K] [--no-menu]
    LIST: the core's "jn" line from its .sv, e.g. "A,B,R,L,X,Y,Select,Start": the button each J1 action is on by
       default. REQUIRED: a fixed A,B,X,Y,... order scrambled the games' controls where the core's own order differs
       (2026-12-15: NFS SE's R became Handbrake and the car never moved; Descent, Carmageddon, Dark Forces too)
    N: the J1 entries before Menu OK (8 on Danik's cores: "...,Menu,Menu OK,Menu Back")
    K: the J1 index of Menu OK (default N), Menu Back is K + 1
Install as /media/fat/config/inputs/<set>_input_2dc8_6006_v3.map (the set name of the MGL, e.g. DXXRebirth_d1).
MiSTer_Tools, WindyCityJess 2026-12-14. Developed with the assistance of AI."""
import argparse, struct

A, B, X, Y, L, R, SELECT, START = 0x130, 0x131, 0x133, 0x134, 0x136, 0x137, 0x13A, 0x13B
HATX, HATY = 0x10, 0x11

def hat(axis, positive):
    return 0x300 + axis * 2 + (1 if positive else 0)

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('out')
    ap.add_argument('--jn', required=True, help="the core's jn list, e.g. A,B,R,L,X,Y,Select,Start")
    ap.add_argument('--actions', type=int, default=8)
    ap.add_argument('--ok-slot', type=int, default=None)
    ap.add_argument('--no-menu', action='store_true',
                    help="the core's J1 list has no Menu OK / Menu Back (OpenMotoRacer): only its actions are mapped")
    a = ap.parse_args()
    names = {'A': A, 'B': B, 'X': X, 'Y': Y, 'L': L, 'R': R, 'SELECT': SELECT, 'START': START}
    order = [names[n.strip().upper()] for n in a.jn.strip().strip(';').split(',') if n.strip() and n.strip() != 'jn']
    j1 = order[:a.actions] + [0] * max(0, a.actions - len(order))
    ok = a.actions if a.ok_slot is None else a.ok_slot
    if not a.no_menu:
        while len(j1) < ok + 2:
            j1.append(0)
        j1[ok], j1[ok + 1] = A, B
    slots = [hat(HATX, 1), hat(HATX, 0), hat(HATY, 1), hat(HATY, 0)] + j1
    slots += [0] * (32 - len(slots))
    open(a.out, 'wb').write(struct.pack('<32I', *slots[:32]))
    print('wrote', a.out, ' '.join('%x' % s for s in slots[:4 + len(j1)]))

if __name__ == '__main__':
    main()
