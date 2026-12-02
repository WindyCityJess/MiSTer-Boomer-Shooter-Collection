"""Fate on the MiSTer: the demo's actor table. board_actor_initialization.asm (Fate-RE) writes
the 500 actor slots of all boards with a long run of register moves and stores; this runs
those instructions in a small x86 register model and writes the resulting slots as a C table.
usage: factors.py <board_actor_initialization.asm> <out .c>   (WindyCityJess, written with AI assistance)"""
import re, sys

REGS32 = ['eax', 'ebx', 'ecx', 'edx', 'esi', 'edi', 'ebp']
SUB = {'ax': ('eax', 16, 0), 'bx': ('ebx', 16, 0), 'cx': ('ecx', 16, 0), 'dx': ('edx', 16, 0), 'si': ('esi', 16, 0), 'di': ('edi', 16, 0), 'bp': ('ebp', 16, 0),
       'al': ('eax', 8, 0), 'bl': ('ebx', 8, 0), 'cl': ('ecx', 8, 0), 'dl': ('edx', 8, 0),
       'ah': ('eax', 8, 8), 'bh': ('ebx', 8, 8), 'ch': ('ecx', 8, 8), 'dh': ('edx', 8, 8)}

class Cpu:
    def __init__(self, syms):
        self.r = {k: 0 for k in REGS32}
        self.syms = syms
        self.mem = {}

    def get(self, name):
        if name in self.r: return self.r[name] & 0xffffffff
        base, bits, shift = SUB[name]
        return (self.r[base] >> shift) & ((1 << bits) - 1)

    def set(self, name, v):
        if name in self.r: self.r[name] = v & 0xffffffff; return
        base, bits, shift = SUB[name]
        mask = ((1 << bits) - 1) << shift
        self.r[base] = (self.r[base] & ~mask) | ((v << shift) & mask)

    def width(self, name):
        return 32 if name in self.r else SUB[name][1]

    def value(self, t):
        t = t.strip()
        if t.startswith('strict dword '): t = t[13:]
        if t.startswith('byte '): t = t[5:]
        if t in self.r or t in SUB: return self.get(t)
        if t in self.syms: return self.syms[t]
        return int(t, 0) & 0xffffffff

    def addr(self, expr):
        # [sym + k*stride] / [0xaddr] / [reg + sym] / [nosplit reg*s + sym] / [reg + reg*s + sym]
        e = expr.strip()[1:-1].replace('nosplit ', '')
        total = 0
        for term in re.split(r'\s*\+\s*', e):
            m = re.match(r'^(\w+)\*(\d+)$', term)
            if m:
                total += self.value(m.group(1)) * int(m.group(2)); continue
            total += self.value(term)
        return total & 0xffffffff

    def store(self, expr, v, bits):
        a = self.addr(expr)
        for i in range(bits // 8):
            self.mem[a + i] = (v >> (8 * i)) & 0xff

    def run(self, line):
        s = line.strip()
        m = re.match(r'^(\w+)(?:\s+(.*))?$', s)
        op, rest = m.group(1), m.group(2) or ''
        args = [a.strip() for a in re.split(r',(?![^\[]*\])', rest)] if rest else []
        if op == 'mov':
            dst, src = args
            if dst.startswith('[') or dst.split()[0] in ('byte', 'word', 'dword'):
                bits = None
                if dst.startswith('byte'): bits, dst = 8, dst[4:].strip()
                elif dst.startswith('word'): bits, dst = 16, dst[4:].strip()
                elif dst.startswith('dword'): bits, dst = 32, dst[5:].strip()
                if bits is None: bits = self.width(src)
                self.store(dst, self.value(src), bits)
            else:
                self.set(dst, self.value(src))
        elif op in ('movsx', 'movzx'):
            dst, src = args
            v = self.value(src); w = self.width(src)
            if op == 'movsx' and v & (1 << (w - 1)): v -= 1 << w
            self.set(dst, v)
        elif op == 'xor':
            dst, src = args
            self.set(dst, self.get(dst) ^ self.value(src))
        elif op == 'add':
            dst, src = args
            self.set(dst, self.get(dst) + self.value(src))
        elif op == 'sub':
            dst, src = args
            self.set(dst, self.get(dst) - self.value(src))
        elif op == 'shl':
            dst, src = args
            self.set(dst, self.get(dst) << self.value(src))
        elif op == 'sar':
            dst, src = args
            v = self.get(dst); w = self.width(dst)
            if v & (1 << (w - 1)): v -= 1 << w
            self.set(dst, v >> self.value(src))
        elif op == 'inc':
            self.set(args[0], self.get(args[0]) + 1)
        elif op == 'dec':
            self.set(args[0], self.get(args[0]) - 1)
        elif op == 'lea':
            self.set(args[0], self.addr(args[1]))
        elif op in ('push', 'pop', 'ret', 'cmp', 'jmp', 'jng', 'jg', 'jl', 'jnl', 'je', 'jne', 'jz', 'jnz'):
            return op
        else:
            raise ValueError('unhandled: ' + line)
        return None

def main():
    text = open(sys.argv[1], encoding='utf-8', errors='replace').read().split('\n')
    syms = {}
    macros = {}
    body = []
    i = 0
    while i < len(text):
        line = text[i].split(';')[0].rstrip(); i += 1
        s = line.strip()
        if not s: continue
        m = re.match(r'^(\w+)\s+equ\s+(.*)$', s)
        if m: syms[m.group(1)] = int(m.group(2), 0); continue
        if s.startswith('%macro'):
            name = s.split()[1]; mb = []
            while not text[i].strip().startswith('%endmacro'): mb.append(text[i]); i += 1
            i += 1; macros[name] = mb; continue
        if s.startswith(('BITS', 'ORG')) or s.endswith(':'): continue
        m = re.match(r'^(\w+)\s+(.*)$', s)
        if m and m.group(1) in macros:
            params = [a.strip() for a in m.group(2).split(',')]
            for ml in macros[m.group(1)]:
                l = ml
                for k, p in enumerate(params, 1): l = l.replace('%%%d' % k, p)
                body.append(l)
            continue
        body.append(line)
    cpu = Cpu(syms)
    # the slot-disable loop (cl = 0xff into actor_enabled[0..500]) is a loop: run it by hand
    for k in range(501): cpu.mem[syms['actor_enabled'] + k] = 0xff
    started = False
    for line in body:
        s = line.strip()
        if not started:
            if s == 'mov ah, 0x5': started = True
            else: continue
        r = cpu.run(line)
        if r == 'ret': break
    def rd(addr, bits, signed=True):
        v = 0
        for k in range(bits // 8): v |= cpu.mem.get(addr + k, 0) << (8 * k)
        if signed and v & (1 << (bits - 1)): v -= 1 << bits
        return v
    S = syms
    rows = []
    for k in range(501):
        en = rd(S['actor_enabled'] + k, 8)
        if en == -1: continue
        tiles = [rd(S['actor_base_tile'] + 18 * k + 2 * j, 16) for j in range(9)]
        dest = [rd(S['actor_destination_x'] + 16 * k + 4 * j, 32) for j in range(4)]
        rows.append((k, en, rd(S['actor_board'] + k, 8), rd(S['actor_profile'] + k, 8), rd(S['actor_mode'] + k, 8),
                     rd(S['actor_projectile_type'] + k, 8), rd(S['actor_sequence_initial'] + k, 8),
                     rd(S['actor_health'] + 2 * k, 16), rd(S['saved_actor_lotag'] + 2 * k, 16),
                     tiles, rd(S['actor_first_waypoint'] + 4 * k, 16), rd(S['actor_z_offset'] + 4 * k, 32), dest,
                     rd(S['saved_actor_x'] + 12 * k, 32), rd(S['saved_actor_y'] + 12 * k, 32), rd(S['saved_actor_x'] + 12 * k + 8, 32)))
    out = ['// Fate on the MiSTer: the actor table of board_actor_initialization.asm (Fate-RE), run through',
           '// build-tools/factors.py. Generated; do not edit.', '#include "fate.h"', '',
           'const fateactordef_t gActorDefs[%d] = {' % len(rows),
           '\t// slot, kind, board, profile, mode, projectile, seqinit, health, lotag, tiles[9], firstwp, zoff, dest[4], x, y, z']
    for r in rows:
        out.append('\t{ %d, %d, %d, %d, %d, %d, %d, %d, %d, {%s}, %d, %d, {%s}, %d, %d, %d },' % (
            r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7], r[8], ','.join(map(str, r[9])), r[10], r[11], ','.join(map(str, r[12])), r[13], r[14], r[15]))
    out.append('};')
    out.append('const int gNumActorDefs = %d;' % len(rows))
    open(sys.argv[2], 'w', newline='\n').write('\n'.join(out) + '\n')
    print('actors:', len(rows), 'boards:', sorted(set(r[2] for r in rows)))

if __name__ == '__main__':
    main()
