"""Half-Life (Xash3D core) on the MiSTer: the 8BitDo Pro 2's map for the core (Main_MiSTer's input map format,
v3), so the pad's buttons land on the core's J1 list in Danik's intended order (WindyCityJess, written with AI
assistance, 2026-12-14). Main_MiSTer's own default for this pad on the hybrid cores is scrambled: on the SS1, A
did nothing in Half-Life's menu (the game's A is J1 slot 1, Jump, which the menu takes as Enter).
J1 of core/Xash3D.sv: Jump, Duck, Use, Reload, Alt Fire, Fire, Next Weapon, Menu, Menu OK, Menu Back.
The file: 32 little-endian u32, the d-pad right left down up, then the J1 slots; a hat direction is KEY_EMU 0x300 +
axis*2 + (0 negative, 1 positive). Menu OK / Back stay empty (A and B do it outside the game, patch_xash_qol.py).
usage: make_xash_padmap.py <out .map>   (install as /media/fat/config/inputs/Xash3D_input_2dc8_6006_v3.map)"""
import struct, sys
HATX, HATY = 0x10, 0x11
def hat(axis, pos): return 0x300 + axis * 2 + (1 if pos else 0)
slots = [hat(HATX, 1), hat(HATX, 0), hat(HATY, 1), hat(HATY, 0),       # right left down up
         0x130,   # A (east): Jump
         0x131,   # B (south): Duck
         0x133,   # X (north): Use
         0x134,   # Y (west): Reload
         0x136,   # L: Alt Fire
         0x137,   # R: Fire
         0x13a,   # Select: Next Weapon
         0x13b]   # Start: Menu
slots += [0] * (32 - len(slots))
open(sys.argv[1], 'wb').write(struct.pack('<32I', *slots)); print('wrote', sys.argv[1])
