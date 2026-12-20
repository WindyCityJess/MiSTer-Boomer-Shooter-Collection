#!/usr/bin/env python3
"""ppc2c.py <image.bin> <out folder> [--files N]

A static translator of an unpacked Xbox 360 program (xex_unpack.py's image.bin) to C, written for this port: one C
function per PowerPC function, the guest's registers in a struct, its memory one arena. No other tool is used.
The output (game-derived code) is the player's own and is not for the repository.

What it does
  * finds the functions: the function table (.pdata), every call target, the import thunks, branch targets outside
    their function (tail calls), and pointers into the code found in the data sections;
  * translates each instruction to a C statement or two (64-bit registers and carry, as the Xbox 360 runs its
    32-bit-pointer code in 64-bit mode); branches inside a function are gotos, calls are C calls, a branch to the
    count register is a switch over the function's own blocks (a jump table) or else an indirect call;
  * an instruction it does not know becomes UNIMPL() (the program stops there with its address) and is counted in
    the summary, which says what to write next.

Files written: ppc_gen.h (prototypes), ppc_NN.c (the functions), ppc_table.c (address -> function, for indirect
calls), ppc_imports.c (one stub call per import thunk), summary.txt.

MiSTer_Tools, WindyCityJess 2026-12-19. Developed with the assistance of AI.
"""
import re, struct, sys
from bisect import bisect_right
from collections import Counter
from pathlib import Path

BASE = 0x82000000
sys.path.insert(0, str(Path(__file__).parent))
from natives import NATIVES     # hand-written C for the program's hottest loops


def sx(v, bits):
    return v - (1 << bits) if v & (1 << (bits - 1)) else v


class Image:
    def __init__(self, path):
        self.d = Path(path).read_bytes()
        pe = struct.unpack("<I", self.d[0x3C:0x40])[0]
        count = struct.unpack("<H", self.d[pe + 6:pe + 8])[0]
        table = pe + 24 + struct.unpack("<H", self.d[pe + 20:pe + 22])[0]
        self.sections = {}
        for i in range(count):
            s = self.d[table + i * 40:table + i * 40 + 40]
            name = s[:8].rstrip(b"\0").decode("latin1")
            vsize, vaddr = struct.unpack("<II", s[8:16])
            self.sections[name] = (BASE + vaddr, vsize)
        self.text_start, size = self.sections[".text"]
        self.text_end = self.text_start + size

    def word(self, address):
        return struct.unpack(">I", self.d[address - BASE:address - BASE + 4])[0]

    def in_text(self, a):
        return self.text_start <= a < self.text_end and a % 4 == 0


def find_functions(im):
    start, size = im.sections[".pdata"]
    pdata = {}
    for at in range(start - BASE, start - BASE + size - 7, 8):
        address, info = struct.unpack(">II", im.d[at:at + 8])
        if address:
            pdata[address] = ((info >> 8) & 0x3FFFFF) * 4
    pd_starts = sorted(pdata)

    def inside_pdata(a):        # strictly inside a table function (not its first instruction)
        i = bisect_right(pd_starts, a) - 1
        return i >= 0 and pd_starts[i] < a < pd_starts[i] + pdata[pd_starts[i]]

    # import thunks: 0x0100LLOO, 0x0000LLOO, mtctr, bctr (as on disk, before the loader patches them)
    thunks = {}
    for a in range(im.text_start, im.text_end - 12, 4):
        w0 = im.word(a)
        if (w0 >> 24) == 0x01 and im.word(a + 8) == 0x7D6903A6 and im.word(a + 12) == 0x4E800420:
            thunks[a] = ((w0 >> 16) & 0xFF, w0 & 0xFFFF)
    starts = set(pd_starts) | set(thunks)
    # pointers into the code from the data sections, where no table function covers them (leaf callbacks)
    for name in (".rdata", ".data"):
        s, n = im.sections[name]
        for a in range(s, s + n - 3, 4):
            v = im.word(a)
            if im.in_text(v) and not inside_pdata(v) and im.word(v) != 0:
                starts.add(v)

    # addresses of code built in registers (lis + addi / ori within a few instructions): callbacks handed to the
    # system, entries of tables filled at run time
    high = {}
    for pc in range(im.text_start, im.text_end, 4):
        w = im.word(pc)
        op = w >> 26
        if op == 15 and ((w >> 16) & 31) == 0:
            high[(w >> 21) & 31] = (pc, sx(w & 0xFFFF, 16) << 16)
        elif op in (14, 24):
            src = (w >> 16) & 31 if op == 14 else (w >> 21) & 31
            if src in high and pc - high[src][0] <= 32:
                v = (high[src][1] + (sx(w & 0xFFFF, 16) if op == 14 else (w & 0xFFFF))) & 0xFFFFFFFF
                if im.in_text(v) and not inside_pdata(v) and im.word(v) != 0:
                    starts.add(v)
    # code outside the function table (small functions without a stack frame, among them the "add to this,
    # return" adjusters that only tables built at run time point at): there, what follows a return is a function
    covered_until = 0
    for pc in range(im.text_start + 4, im.text_end, 4):
        if pc in pdata:
            covered_until = pc + pdata[pc]
        before = im.word(pc - 4)
        ends = before in (0, 0x4E800020) or ((before >> 26) == 18 and not (before & 1))   # padding, a return, a jump away
        if pc >= covered_until and ends and im.word(pc) != 0 and pc not in thunks:
            starts.add(pc)
    extra = Path(__file__).with_name("extra_functions.txt")
    if extra.exists():
        for line in extra.read_text().split():
            starts.add(int(line, 16))

    def extent(order, i):
        a = order[i]
        end = order[i + 1] if i + 1 < len(order) else im.text_end
        if a in pdata:
            end = min(end, a + pdata[a])
        elif a in thunks:
            end = a + 16
        else:                   # no table entry: to the first zero word (padding) or the next function
            b = a
            while b < end and im.word(b) != 0:
                b += 4
            end = b
        return end

    while True:
        order = sorted(starts)
        new = set()
        for i, a in enumerate(order):
            if a in thunks:
                continue
            end = extent(order, i)
            for pc in range(a, end, 4):
                w = im.word(pc)
                op = w >> 26
                if op == 18:
                    t = (sx(w & 0x03FFFFFC, 26) + (0 if w & 2 else pc)) & 0xFFFFFFFF
                    if (w & 1) or not (a <= t < end):
                        if im.in_text(t) and t not in starts:
                            new.add(t)
                elif op == 16:
                    t = (sx(w & 0xFFFC, 16) + (0 if w & 2 else pc)) & 0xFFFFFFFF
                    if not (a <= t < end) and im.in_text(t) and t not in starts:
                        new.add(t)
        if not new:
            break
        starts |= new
    order = sorted(starts)
    return [(a, extent(order, i)) for i, a in enumerate(order)], thunks, pdata


class Translator:
    def __init__(self, im, functions, thunks):
        self.im, self.thunks = im, thunks
        self.starts = {a for a, _ in functions}
        self.unknown = Counter()
        self.vx_used = set()
        # The program's jump tables, when a list of them is given (--tables <file>: the TOML that the XenonRecomp
        # project's XenonAnalyse writes for the player's executable): the address of each table's jump -> its
        # targets. Without the list every instruction of a function with such a jump is a possible target, which
        # keeps the compiler from optimizing across them.
        # the compiler's register save and restore helpers (std r14,-0x98(r1) ... / ld r14,-0x98(r1) ...): one entry
        # an instruction for r14..r31
        self.save_base = self.restore_base = 0
        self.cur_narrow = False
        for a in range(im.text_start, im.text_end - 80, 4):
            w = im.word(a)
            if w == 0xF9C1FF68 and im.word(a + 68) == 0xFBE1FFF0 and im.word(a + 72) == 0x9181FFF8 and im.word(a + 76) == 0x4E800020:
                self.save_base = a
            if w == 0xE9C1FF68 and im.word(a + 68) == 0xEBE1FFF0 and im.word(a + 72) == 0x8181FFF8 and im.word(a + 76) == 0x7D8803A6:
                self.restore_base = a
        self.narrow, self.narrow_done = set(), {}
        listed = Path(__file__).with_name("narrow_functions.txt")
        if listed.exists() and "--no-narrow" not in sys.argv:
            self.narrow = {int(line.split()[0], 16) for line in listed.read_text().splitlines() if line.strip() and not line.startswith("#")}
        if "--narrow-skip" in sys.argv:         # (to find a function that does not take the 32-bit locals)
            self.narrow -= {int(v, 16) for v in sys.argv[sys.argv.index("--narrow-skip") + 1].split(",")}
        self.trace_values = []
        if "--trace-args" in sys.argv:
            self.trace_values = [int(v, 16) for v in sys.argv[sys.argv.index("--trace-args") + 1].split(",")]
        self.tables = None
        if "--tables" in sys.argv:
            self.tables = {}
            text = Path(sys.argv[sys.argv.index("--tables") + 1]).read_text()
            for block in text.split("[[switch]]")[1:]:
                base = int(re.search(r"base = (0x[0-9A-Fa-f]+)", block).group(1), 16)
                labels = [int(x, 16) for x in re.findall(r"^\s+(0x[0-9A-Fa-f]+),", block, re.M)]
                default = re.search(r"default = (0x[0-9A-Fa-f]+)", block)
                if default:
                    labels.append(int(default.group(1), 16))
                for k in range(16):         # "base" is where the table's code begins; the jump follows within a few instructions
                    if im.word(base + k * 4) == 0x4E800420:
                        self.tables[base + k * 4] = labels
                        break
        spin = Path(__file__).with_name("spin_functions.txt")
        self.spin = set()
        if spin.exists():
            self.spin = {int(w, 16) for w in spin.read_text().splitlines() if w.strip() and not w.startswith("#")}
        self.cur = (0, 0)

    # ---- small helpers for the C text
    @staticmethod
    def r(n):
        return "s->r[%d]" % n

    def ea_d(self, w, ds=False):
        ra = (w >> 16) & 31
        d = sx(w & 0xFFFF, 16)
        if ds:
            d &= ~3
        return ("(uint32_t)(%s + %d)" % (self.r(ra), d)) if ra else "(uint32_t)%d" % (d & 0xFFFFFFFF)

    def ea_x(self, w):
        ra, rb = (w >> 16) & 31, (w >> 11) & 31
        return ("(uint32_t)(%s + %s)" % (self.r(ra), self.r(rb))) if ra else "(uint32_t)%s" % self.r(rb)

    def unimpl(self, pc, w, what):
        self.unknown[what] += 1
        return ["UNIMPL(s, 0x%08x, 0x%08x, \"%s\");" % (pc, w, what)]

    def branch_to(self, pc, target):
        a, end = self.cur
        if a <= target < end:
            # a branch backwards is where a loop comes round: there the thread lets the others run when asked
            if target <= pc:
                if a in self.spin:
                    return "{ ppc_spin(); goto L_%08x; }" % target
                # The check is for loops that wait for another thread (they only read and compare). A loop that
                # stores to memory on its way round is doing work and ends on its own: no check there.
                if self.loop_stores(target, pc):
                    return "goto L_%08x;" % target
                return "{ PREEMPT(); goto L_%08x; }" % target
            return "goto L_%08x;" % target
        if self.restore_base and self.restore_base <= target <= self.restore_base + 68:
            # the helper that restores r(n)..r31 and returns to the address it loads: in line
            first = 14 + (target - self.restore_base) // 4
            loads = " ".join(self.ld64(n, "(uint32_t)(s->r[1] + %d)" % (-0x10 - 8 * (31 - n))) for n in range(first, 32))
            return "{ %s s->r[12] = M32((uint32_t)(s->r[1] + -8)); s->lr = s->r[12]; FA return; }" % loads
        if target in self.starts:
            return "{ FA f_%08x(s); return; }" % target
        return "{ ppc_bad_target(s, 0x%08x, 0x%08x); return; }" % (pc, target)

    @staticmethod
    def wide(w):
        """whether the instruction reads or makes the upper half of a 64-bit register, or uses the carry of an
        earlier one (what keeps a function from 32-bit locals)"""
        op = w >> 26
        if op in (58, 62) and (w & 3) == 0 and ((w >> 16) & 31) == 1 and ((w >> 21) & 31) >= 14:
            return False                                # ld / std of r14..r31 on the stack: a save or a restore (ld64, st64)
        if op in (2, 30, 58, 62):                       # tdi, the rld family, ld/ldu/lwa, std/stdu
            return True
        if op in (10, 11) and w & 0x00200000:           # a 64-bit compare with a number
            return True
        if op == 31:
            xo = (w >> 1) & 0x3FF
            if xo in (0, 32) and w & 0x00200000:        # a 64-bit compare
                return True
            if xo in (9, 73, 233, 457, 489, 27, 539, 794, 826, 827, 58, 986, 21, 53, 149, 181, 84, 214, 341, 373, 68,
                      9 + 512, 73 + 512, 233 + 512, 457 + 512, 489 + 512,          # (the same with overflow)
                      136, 138, 200, 202, 232, 234, 136 + 512, 138 + 512, 200 + 512, 202 + 512, 232 + 512, 234 + 512,
                      ):                                # the carry's users
                return True
            if xo == 339 and (((w >> 16) & 31) | ((w >> 11) & 31) << 5) == 1:      # mfxer: the carry can be read through it
                return True                             # (mflr and mfctr are fine: addresses and counts)
        return False

    # A 64-bit load or store of a register. In a function with 32-bit locals the registers r14..r31 (the ones a
    # function must hand back unchanged, saved and restored on the stack with exactly these instructions) keep their
    # upper half in a local of its own (upN): the save writes it, the restore reads it back, so the caller gets
    # all 64 bits back.
    def ld64(self, n, ea):
        if self.cur_narrow and n >= 14:
            return "{ uint64_t t_ = M64(%s); s->r[%d] = (uint32_t)t_; up%d = (uint32_t)(t_ >> 32); }" % (ea, n, n)
        return "s->r[%d] = M64(%s);" % (n, ea)

    def st64(self, n, ea):
        if self.cur_narrow and n >= 14:
            return "W64(%s, ((uint64_t)up%d << 32) | s->r[%d]);" % (ea, n, n)
        return "W64(%s, s->r[%d]);" % (ea, n)

    def loop_stores(self, first, last):
        """whether the instructions first..last are a loop that walks through memory storing: no call in it, and a
        store (not to the stack) through a register that the loop itself moves on"""
        moved, stores = set(), []
        for pc in range(first, last + 4, 4):
            w = self.im.word(pc)
            op, d, a, b = w >> 26, (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31
            xo = (w >> 1) & 0x3FF
            if (op == 18 and w & 1) or (op == 16 and w & 1) or (op == 19 and w & 1):
                return False                            # a call: what it does is not known here
            if op in (14, 15) and a:                    # addi, addis
                moved.add(d)
            elif op == 31 and xo in (266, 40):          # add, subf
                moved.add(d)
            elif op in (33, 35, 41, 43, 49, 51, 37, 39, 45, 53, 55):       # loads and stores with update
                moved.add(a)
            if op in (36, 37, 38, 39, 44, 45, 52, 53, 54, 55):
                stores.append((a,))
            elif op == 31 and xo in (151, 215, 407, 663, 727, 662, 918):
                stores.append((a, b))
        return any(r != 1 and r in moved for regs in stores for r in regs)

    @staticmethod
    def cond(w):
        """C expression of a conditional branch's condition (with the count register's side effect), or None for always"""
        bo, bi = (w >> 21) & 31, (w >> 16) & 31
        parts = []
        if not bo & 4:
            parts.append("(--s->ctr %s 0)" % ("==" if bo & 2 else "!="))
        if not bo & 16:
            bit = "(s->cr[%d] & %d)" % (bi >> 2, 8 >> (bi & 3))
            parts.append(bit if bo & 8 else "!" + bit)
        return " && ".join(parts) if parts else None

    # ---- one instruction
    def one(self, pc, w, leaders):
        r = self.r
        op = w >> 26
        d, a, b = (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31
        simm, uimm = sx(w & 0xFFFF, 16), w & 0xFFFF
        rc = w & 1
        cr0 = lambda reg: " s->cr[0] = CMP(%s%s, 0);" % ("(int32_t)" if self.cur_narrow else "(int64_t)", r(reg))
        if op == 14:
            return ["%s = %s;" % (r(d), ("%s + (int64_t)%d" % (r(a), simm)) if a else "(uint64_t)(int64_t)%d" % simm)]
        if op == 15:
            v = simm << 16
            return ["%s = %s;" % (r(d), ("%s + (int64_t)%d" % (r(a), v)) if a else "(uint64_t)(int64_t)%d" % v)]
        if op in (32, 33, 34, 35, 40, 41, 42, 43):
            load = {32: "M32", 33: "M32", 34: "M8", 35: "M8", 40: "M16", 41: "M16", 42: "(int64_t)(int16_t)M16", 43: "(int64_t)(int16_t)M16"}[op]
            if op in (33, 35, 41, 43):
                return ["{ uint32_t ea = %s; %s = %s(ea); %s = ea; }" % (self.ea_d(w), r(d), load, r(a))]
            return ["%s = %s(%s);" % (r(d), load, self.ea_d(w))]
        if op in (36, 37, 38, 39, 44, 45):
            store = {36: "W32", 37: "W32", 38: "W8", 39: "W8", 44: "W16", 45: "W16"}[op]
            if op in (37, 39, 45):
                return ["{ uint32_t ea = %s; %s(ea, %s); %s = ea; }" % (self.ea_d(w), store, r(d), r(a))]
            return ["%s(%s, %s);" % (store, self.ea_d(w), r(d))]
        if op == 58:
            kind = w & 3
            if kind == 0:
                return [self.ld64(d, self.ea_d(w, True))]
            if kind == 1:
                return ["{ uint32_t ea = %s; %s = M64(ea); %s = ea; }" % (self.ea_d(w, True), r(d), r(a))]
            if kind == 2:
                return ["%s = (int64_t)(int32_t)M32(%s);" % (r(d), self.ea_d(w, True))]
        if op == 62:
            kind = w & 3
            if kind == 0:
                return [self.st64(d, self.ea_d(w, True))]
            if kind == 1:
                return ["{ uint32_t ea = %s; W64(ea, %s); %s = ea; }" % (self.ea_d(w, True), r(d), r(a))]
        if op in (48, 49, 50, 51):
            load = "LOADF" if op < 50 else "LOADD"
            if op in (49, 51):
                return ["{ uint32_t ea = %s; s->f[%d].d = %s(ea); %s = ea; }" % (self.ea_d(w), d, load, r(a))]
            return ["s->f[%d].d = %s(%s);" % (d, load, self.ea_d(w))]
        if op in (52, 53, 54, 55):
            store = "STOREF" if op < 54 else "STORED"
            if op in (53, 55):
                return ["{ uint32_t ea = %s; %s(ea, s->f[%d].d); %s = ea; }" % (self.ea_d(w), store, d, r(a))]
            return ["%s(%s, s->f[%d].d);" % (store, self.ea_d(w), d)]
        if op == 24:
            return ["%s = %s | 0x%xull;" % (r(a), r(d), uimm)] if (d or a or uimm) else ["/* nop */;"]
        if op == 25:
            return ["%s = %s | 0x%xull;" % (r(a), r(d), uimm << 16)]
        if op == 26:
            return ["%s = %s ^ 0x%xull;" % (r(a), r(d), uimm)]
        if op == 27:
            return ["%s = %s ^ 0x%xull;" % (r(a), r(d), uimm << 16)]
        if op == 28:
            return ["%s = %s & 0x%xull;%s" % (r(a), r(d), uimm, cr0(a))]
        if op == 29:
            return ["%s = %s & 0x%xull;%s" % (r(a), r(d), uimm << 16, cr0(a))]
        if op == 7:
            return ["%s = (uint64_t)((int64_t)%s * (int64_t)%d);" % (r(d), r(a), simm)]
        if op == 8:
            return ["{ uint64_t x = %s; %s = (uint64_t)(int64_t)%d - x; s->ca = x <= (uint64_t)(int64_t)%d; }" % (r(a), r(d), simm, simm)]
        if op in (12, 13):
            return ["{ uint64_t x = %s; %s = x + (uint64_t)(int64_t)%d; s->ca = %s < x; }%s" % (r(a), r(d), simm, r(d), cr0(d) if op == 13 else "")]
        if op in (10, 11):
            bf, wide = (w >> 23) & 7, (w >> 21) & 1
            if op == 11:
                x = "(int64_t)%s" % r(a) if wide else "(int32_t)%s" % r(a)
                return ["s->cr[%d] = CMP(%s, %d);" % (bf, x, simm)]
            x = r(a) if wide else "(uint32_t)%s" % r(a)
            return ["s->cr[%d] = CMP(%s, %du);" % (bf, x, uimm)]
        if op in (20, 21, 23):
            sh = "(%s & 31)" % r(b) if op == 23 else str(b)
            mb, me = (w >> 6) & 31, (w >> 1) & 31
            mask = mask64(mb + 32, me + 32)
            rot = "ROTL32W(%s, %s)" % (r(d), sh)
            if op == 20:
                return ["%s = (%s & 0x%016xull) | (%s & 0x%016xull);%s" % (r(a), rot, mask, r(a), ~mask & (2**64 - 1), cr0(a) if rc else "")]
            return ["%s = %s & 0x%016xull;%s" % (r(a), rot, mask, cr0(a) if rc else "")]
        if op == 30:
            sh = b | (((w >> 1) & 1) << 5)
            raw = (w >> 5) & 0x3F
            m = ((raw >> 1) & 31) | ((raw & 1) << 5)
            kind = (w >> 2) & 7
            rot = "ROTL64(%s, %d)" % (r(d), sh)
            tail = cr0(a) if rc else ""
            if kind == 0:
                return ["%s = %s & 0x%016xull;%s" % (r(a), rot, mask64(m, 63), tail)]
            if kind == 1:
                return ["%s = %s & 0x%016xull;%s" % (r(a), rot, mask64(0, m), tail)]
            if kind == 2:
                return ["%s = %s & 0x%016xull;%s" % (r(a), rot, mask64(m, 63 - sh), tail)]
            if kind == 3:
                mask = mask64(m, 63 - sh)
                return ["%s = (%s & 0x%016xull) | (%s & 0x%016xull);%s" % (r(a), rot, mask, r(a), ~mask & (2**64 - 1), tail)]
            return self.unimpl(pc, w, "op30 kind %d" % ((w >> 1) & 15))
        if op == 18:
            target = (sx(w & 0x03FFFFFC, 26) + (0 if w & 2 else pc)) & 0xFFFFFFFF
            if w & 1:
                if self.save_base and self.save_base <= target <= self.save_base + 68:
                    # the compiler's helper that saves r(n)..r31 and the return address (in r12) below the stack
                    # pointer: the stores here, in line, in place of a call with everything written back and reloaded
                    first = 14 + (target - self.save_base) // 4
                    return [self.st64(n, "(uint32_t)(s->r[1] + %d)" % (-0x10 - 8 * (31 - n))) for n in range(first, 32)] \
                        + ["W32((uint32_t)(s->r[1] + -8), s->r[12]);"]
                if target in self.starts:
                    return ["FA s->lr = 0x%08x; f_%08x(s); RV" % (pc + 4, target)]
                return ["s->lr = 0x%08x; ppc_bad_target(s, 0x%08x, 0x%08x);" % (pc + 4, pc, target)]
            return [self.branch_to(pc, target)]
        if op == 16:
            target = (sx(w & 0xFFFC, 16) + (0 if w & 2 else pc)) & 0xFFFFFFFF
            c = self.cond(w)
            if w & 1:
                go = "{ s->lr = 0x%08x; %s }" % (pc + 4, self.branch_to(pc, target))
            else:
                go = self.branch_to(pc, target)
            return ["if (%s) %s" % (c, go)] if c else [go]
        if op == 19:
            xo = (w >> 1) & 0x3FF
            c = self.cond(w)
            if xo == 16:
                if w & 1:
                    go = "{ uint32_t t = (uint32_t)s->lr; s->lr = 0x%08x; FA PPC_CALLI(s, t); RV }" % (pc + 4)
                else:
                    go = "{ FA return; }"
                return ["if (%s) %s" % (c, go)] if c else [go]
            if xo == 528:
                if w & 1:
                    go = "{ s->lr = 0x%08x; FA PPC_CALLI(s, (uint32_t)s->ctr); RV }" % (pc + 4)
                else:
                    if self.tables is None:
                        targets = leaders                   # no list of jump tables: any block of the function
                    else:
                        # with the list (XenonAnalyse's): this jump's own table, or none: then it is a call
                        # through a pointer that does not come back (a tail call)
                        a, end = self.cur
                        targets = [x for x in self.tables.get(pc, []) if a <= x < end]
                    cases = "".join(" case 0x%08x: goto L_%08x;" % (x, x) for x in sorted(set(targets)))
                    go = "{ switch ((uint32_t)s->ctr) {%s default: FA PPC_CALLI(s, (uint32_t)s->ctr); return; } }" % cases
                return ["if (%s) %s" % (c, go)] if c else [go]
            return self.unimpl(pc, w, "op19 xo %d" % xo)
        if op == 31:
            return self.op31(pc, w)
        if op in (59, 63):
            return self.fpu(pc, w)
        if op == 3:
            to = d
            if to == 31:
                return ["ppc_trap(s, 0x%08x);" % pc]
            return ["/* twi %d: a checked trap */;" % to]
        if op == 2:
            return ["/* tdi: a checked trap */;"]
        if op in (4, 5, 6):
            return self.vmx(pc, w)
        return self.unimpl(pc, w, "op%d" % op)

    def op31(self, pc, w):
        r = self.r
        d, a, b = (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31
        xo, rc = (w >> 1) & 0x3FF, w & 1
        cr0 = lambda reg: (" s->cr[0] = CMP(%s%s, 0);" % ("(int32_t)" if self.cur_narrow else "(int64_t)", r(reg))) if rc else ""
        logic = {444: "%s | %s", 28: "%s & %s", 316: "%s ^ %s", 476: "~(%s & %s)", 124: "~(%s | %s)", 60: "%s & ~%s", 412: "%s | ~%s", 284: "~(%s ^ %s)"}
        if xo in logic:
            return ["%s = %s;%s" % (r(a), logic[xo] % (r(d), r(b)), cr0(a))]
        if xo in (0, 32):
            bf, wide = (w >> 23) & 7, (w >> 21) & 1
            cast = ("(int64_t)" if wide else "(int32_t)") if xo == 0 else ("" if wide else "(uint32_t)")
            return ["s->cr[%d] = CMP(%s%s, %s%s);" % (bf, cast, r(a), cast, r(b))]
        arith = {266: "%s = a + b;", 40: "%s = b - a;", 104: "%s = 0 - a;",
                 10: "%s = a + b; s->ca = %s < a;", 8: "%s = b - a; s->ca = a <= b;",
                 138: "{ uint64_t t = a + b; uint64_t c1 = t < a; %s = t + s->ca; s->ca = c1 | (%s < t); }",
                 136: "{ uint64_t t = ~a + b; uint64_t c1 = t < b; %s = t + s->ca; s->ca = c1 | (%s < t); }",
                 202: "%s = a + s->ca; s->ca = %s < a;",
                 200: "{ uint64_t t = ~a; %s = t + s->ca; s->ca = %s < t; }",
                 234: "{ uint64_t t = a + ~0ull; uint64_t c1 = a != 0; %s = t + s->ca; s->ca = c1 | (%s < t); }",
                 232: "{ uint64_t t = ~a + ~0ull; uint64_t c1 = ~a != 0; %s = t + s->ca; s->ca = c1 | (%s < t); }",
                 235: "%s = (uint64_t)((int64_t)(int32_t)a * (int64_t)(int32_t)b);",
                 233: "%s = a * b;",
                 75: "%s = (uint64_t)(int64_t)(int32_t)(((int64_t)(int32_t)a * (int64_t)(int32_t)b) >> 32);",
                 11: "%s = (uint64_t)(uint32_t)(((uint64_t)(uint32_t)a * (uint64_t)(uint32_t)b) >> 32);",
                 73: "%s = MULHD(a, b);",
                 9: "%s = MULHDU(a, b);",
                 491: "%s = DIVW(a, b);", 459: "%s = DIVWU(a, b);", 489: "%s = DIVD(a, b);", 457: "%s = DIVDU(a, b);"}
        if xo in arith:
            body = arith[xo]
            body = body % ((r(d),) * body.count("%s"))
            return ["{ uint64_t a = %s, b = %s; (void)a; (void)b; %s }%s" % (r(a), r(b), body, cr0(d))]
        shifts = {24: "SLW(%s, %s)", 536: "SRW(%s, %s)", 27: "SLD(%s, %s)", 539: "SRD(%s, %s)"}
        if xo in shifts:
            return ["%s = %s;%s" % (r(a), shifts[xo] % (r(d), r(b)), cr0(a))]
        if xo == 792:
            return ["%s = SRAW(s, %s, %s);%s" % (r(a), r(d), r(b), cr0(a))]
        if xo == 794:
            return ["%s = SRAD(s, %s, %s);%s" % (r(a), r(d), r(b), cr0(a))]
        if xo == 824:
            return ["%s = SRAW(s, %s, %d);%s" % (r(a), r(d), b, cr0(a))]
        if xo in (826, 827):
            return ["%s = SRAD(s, %s, %d);%s" % (r(a), r(d), b | ((xo & 1) << 5), cr0(a))]
        unary = {26: "CLZ32(%s)", 58: "CLZ64(%s)", 954: "(uint64_t)(int64_t)(int8_t)%s", 922: "(uint64_t)(int64_t)(int16_t)%s", 986: "(uint64_t)(int64_t)(int32_t)%s"}
        if xo in unary:
            return ["%s = %s;%s" % (r(a), unary[xo] % r(d), cr0(a))]
        loads = {23: "M32", 87: "M8", 279: "M16", 343: "(int64_t)(int16_t)M16", 341: "(int64_t)(int32_t)M32", 21: "M64", 534: "M32R", 790: "M16R",
                 20: "M32", 84: "M64"}
        if xo in loads:
            return ["%s = %s(%s);" % (r(d), loads[xo], self.ea_x(w))]
        loads_u = {55: "M32", 119: "M8", 311: "M16", 375: "(int64_t)(int16_t)M16", 53: "M64"}
        if xo in loads_u:
            return ["{ uint32_t ea = %s; %s = %s(ea); %s = ea; }" % (self.ea_x(w), r(d), loads_u[xo], r(a))]
        stores = {151: "W32", 215: "W8", 407: "W16", 149: "W64", 662: "W32R", 918: "W16R"}
        if xo in stores:
            return ["%s(%s, %s);" % (stores[xo], self.ea_x(w), r(d))]
        stores_u = {183: "W32", 247: "W8", 439: "W16", 181: "W64"}
        if xo in stores_u:
            return ["{ uint32_t ea = %s; %s(ea, %s); %s = ea; }" % (self.ea_x(w), stores_u[xo], r(d), r(a))]
        if xo == 150:
            return ["W32(%s, %s); s->cr[0] = 2;" % (self.ea_x(w), r(d))]
        if xo == 214:
            return ["W64(%s, %s); s->cr[0] = 2;" % (self.ea_x(w), r(d))]
        fl = {535: "s->f[%d].d = LOADF(%s);", 599: "s->f[%d].d = LOADD(%s);", 663: "STOREF(%s, s->f[%d].d);", 727: "STORED(%s, s->f[%d].d);",
              983: "W32(%s, (uint32_t)s->f[%d].u);"}
        if xo in fl:
            return [fl[xo] % ((d, self.ea_x(w)) if xo in (535, 599) else (self.ea_x(w), d))]
        flu = {567: "s->f[%d].d = LOADF(ea);", 631: "s->f[%d].d = LOADD(ea);", 695: "STOREF(ea, s->f[%d].d);", 759: "STORED(ea, s->f[%d].d);"}
        if xo in flu:
            return ["{ uint32_t ea = %s; %s %s = ea; }" % (self.ea_x(w), flu[xo] % d, r(a))]
        if xo in (339, 467, 371):
            spr = ((w >> 16) & 31) | (((w >> 11) & 31) << 5)
            name = {1: "XER", 8: "s->lr", 9: "s->ctr"}.get(spr)
            if xo == 339:
                if name == "XER":
                    return ["%s = (uint64_t)s->ca << 29;" % r(d)]
                if name:
                    return ["%s = %s;" % (r(d), name)]
                return ["%s = ppc_mfspr(s, %d);" % (r(d), spr)]
            if xo == 371:
                return ["%s = ppc_mfspr(s, %d);" % (r(d), spr)]
            if name == "XER":
                return ["s->ca = (%s >> 29) & 1;" % r(d)]
            if name:
                return ["%s = %s;" % (name, r(d))]
            return ["/* mtspr %d */;" % spr]
        if xo == 19:
            return ["%s = MFCR(s);" % r(d)]
        if xo == 144:
            return ["MTCRF(s, 0x%02x, %s);" % ((w >> 12) & 0xFF, r(d))]
        if xo == 83:
            return ["%s = 0x8000;" % r(d)]
        if xo in (146, 178):
            return ["/* mtmsr */;"]
        if xo in (278, 246, 54, 86, 598, 854, 982):
            return ["/* cache or sync */;"]
        if xo == 1014:
            return ["ppc_dcbz(%s, %d);" % (self.ea_x(w), 128 if (w >> 21) & 1 else 32)]
        if xo in (4, 68):
            if d == 31:
                return ["ppc_trap(s, 0x%08x);" % pc]
            return ["/* tw %d: a checked trap */;" % d]
        vector = self.vmx31(pc, w, xo)
        if vector:
            return vector
        return self.unimpl(pc, w, "op31 xo %d" % xo)

    def fpu(self, pc, w):
        op = w >> 26
        d, a, b, c = (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31, (w >> 6) & 31
        single = op == 59
        f = lambda n: "s->f[%d].d" % n
        wrap = (lambda e: "(double)(float)(%s)" % e) if single else (lambda e: e)
        rc = w & 1
        tail = " CR1(s);" if rc else ""
        if (w >> 1) & 0x10:
            xo = (w >> 1) & 0x1F
            forms = {18: "%s / %s" % (f(a), f(b)), 20: "%s - %s" % (f(a), f(b)), 21: "%s + %s" % (f(a), f(b)), 22: "sqrt(%s)" % f(b),
                     24: "1.0 / %s" % f(b), 25: "%s * %s" % (f(a), f(c)), 26: "1.0 / sqrt(%s)" % f(b),
                     28: "%s * %s - %s" % (f(a), f(c), f(b)), 29: "%s * %s + %s" % (f(a), f(c), f(b)),
                     30: "-(%s * %s - %s)" % (f(a), f(c), f(b)), 31: "-(%s * %s + %s)" % (f(a), f(c), f(b)),
                     23: "%s >= 0.0 ? %s : %s" % (f(a), f(c), f(b))}
            if xo in forms:
                return ["%s = %s;%s" % (f(d), wrap(forms[xo]), tail)]
            return self.unimpl(pc, w, "op%d xo5 %d" % (op, xo))
        xo = (w >> 1) & 0x3FF
        if xo in (0, 32):
            return ["s->cr[%d] = FCMP(%s, %s);" % ((w >> 23) & 7, f(a), f(b))]
        simple = {72: f(b), 40: "-%s" % f(b), 264: "fabs(%s)" % f(b), 136: "-fabs(%s)" % f(b), 12: "(double)(float)%s" % f(b)}
        if xo in simple:
            return ["%s = %s;%s" % (f(d), simple[xo], tail)]
        ints = {14: "s->f[%d].u = (uint64_t)(uint32_t)FCTIW(%s);", 15: "s->f[%d].u = (uint64_t)(uint32_t)FCTIWZ(%s);",
                814: "s->f[%d].u = (uint64_t)FCTID(%s);", 815: "s->f[%d].u = (uint64_t)FCTIDZ(%s);"}
        if xo in ints:
            return [ints[xo] % (d, f(b)) + tail]
        if xo == 846:
            return ["%s = (double)(int64_t)s->f[%d].u;%s" % (f(d), b, tail)]
        if xo == 583:
            return ["s->f[%d].u = s->fpscr;" % d]
        if xo == 711:
            return ["s->fpscr = (uint32_t)s->f[%d].u;" % b]
        if xo in (70, 38, 134, 64):
            return ["/* FPSCR bit */;"]
        return self.unimpl(pc, w, "op%d xo %d" % (op, xo))

    # ---- the vector instructions: calls of rt/ppc_vmx.c
    def vx(self, name, *args):
        # a register is passed as a pointer to it; what is not a register: the address of a load or store, and the
        # trailing immediates (shift counts, element numbers, splat values, the compares' record flag)
        self.vx_used.add((name, len(args)))
        if name in ("lvx", "stvx", "lvlx", "lvrx", "stvlx", "stvrx", "stvewx", "stvehx", "stvebx", "lvsl", "lvsr"):
            plain = 1
        elif name == "rlimi":
            plain = 2
        elif name in ("sldoi", "cfsx", "cfux", "ctsxs", "ctuxs", "spltw", "splth", "spltb", "spltisw", "spltish", "spltisb") or name.startswith("cmp"):
            plain = 1
        else:
            plain = 0
        text = [("&s->v[%d]" % a) if i < len(args) - plain else str(a) for i, a in enumerate(args)]
        return ["vx_%s(s, %s);" % (name, ", ".join(text))]

    def soft(self, pc, w, what):
        self.unknown["(soft) " + what] += 1
        return ["vx_soft(s, 0x%08x, 0x%08x, \"%s\");" % (pc, w, what)]

    def vmx31(self, pc, w, xo):
        d = (w >> 21) & 31
        names = {103: "lvx", 359: "lvx", 7: "lvx", 39: "lvx", 71: "lvx", 231: "stvx", 487: "stvx", 519: "lvlx", 1031: "lvlx",
                 551: "lvrx", 1063: "lvrx", 647: "stvlx", 1159: "stvlx", 679: "stvrx", 1191: "stvrx", 6: "lvsl", 38: "lvsr",
                 135: "stvebx", 167: "stvehx", 199: "stvewx"}
        if xo in names:
            return self.vx(names[xo], d, self.ea_x(w))
        return None

    def vmx(self, pc, w):
        op = w >> 26
        d, a, b, c = (w >> 21) & 31, (w >> 16) & 31, (w >> 11) & 31, (w >> 6) & 31
        d128 = d | (((w >> 2) & 3) << 5)
        # the Xbox 360's 128 registers: the high bits of a register number sit elsewhere in the word (as in the
        # Xenia project's decoder: VA128 = bits 16-20, then bit 5, then bit 10). An earlier version of this line
        # took bits 10 and 6 and so read the wrong source register in 36 instructions of the sound mixer.
        a128 = a | (((w >> 5) & 1) << 5) | (((w >> 10) & 1) << 6)
        b128 = b | ((w & 3) << 5)
        simm5 = a - 32 if a & 16 else a
        if op == 4:
            low6 = w & 0x3F
            if 32 <= low6 < 48:
                if low6 == 42:
                    return self.vx("sel", d, a, b, c)
                if low6 == 43:
                    return self.vx("perm", d, a, b, c)
                if low6 == 44:
                    return self.vx("sldoi", d, a, b, (w >> 6) & 15)
                if low6 == 46:
                    return self.vx("maddfp", d, a, c, b)
                if low6 == 47:
                    return self.vx("nmsubfp", d, a, c, b)
                return self.soft(pc, w, "VMX op4 six-bit %d" % low6)
            if (w & 3) == 3 and not (w & 0x10):     # bits 2 and 3 are the register number's high bits (v32..v127)
                names = {0x003: "lvsl", 0x043: "lvsr", 0x083: "lvx", 0x0C3: "lvx", 0x2C3: "lvx", 0x183: "stvewx", 0x1C3: "stvx",
                         0x3C3: "stvx", 0x403: "lvlx", 0x603: "lvlx", 0x443: "lvrx", 0x643: "lvrx", 0x503: "stvlx", 0x703: "stvlx",
                         0x543: "stvrx", 0x743: "stvrx"}
                key = w & 0x7F3
                if key in names:
                    return self.vx(names[key], d128, self.ea_x(w))
                return self.unimpl(pc, w, "VMX128 load or store %03x" % key)
            if w & 0x10:
                return self.vx("sldoi", d128, a128, b128, (w >> 6) & 15)
            xo = w & 0x7FF
            two = {0x000: "addubm", 0x040: "adduhm", 0x080: "adduwm", 0x400: "sububm", 0x440: "subuhm", 0x480: "subuwm",
                   0x200: "addubs", 0x600: "sububs", 0x340: "addshs", 0x380: "addsws", 0x740: "subshs",
                   0x00A: "addfp", 0x04A: "subfp", 0x40A: "maxfp", 0x44A: "minfp",
                   0x404: "and", 0x444: "andc", 0x484: "or", 0x4C4: "xor", 0x504: "nor",
                   0x104: "slb", 0x144: "slh", 0x184: "slw", 0x204: "srb", 0x244: "srh", 0x284: "srw", 0x304: "srab", 0x344: "srah",
                   0x384: "sraw", 0x084: "rlw", 0x1C4: "sl", 0x2C4: "sr", 0x40C: "slo", 0x44C: "sro",
                   0x00C: "mrghb", 0x04C: "mrghh", 0x08C: "mrghw", 0x10C: "mrglb", 0x14C: "mrglh", 0x18C: "mrglw",
                   0x00E: "pkuhum", 0x04E: "pkuwum", 0x10E: "pkshus", 0x18E: "pkshss", 0x1CE: "pkswss",
                   0x002: "maxub", 0x202: "minub", 0x082: "maxuw", 0x282: "minuw", 0x182: "maxsw", 0x382: "minsw", 0x402: "avgub"}
            if xo in two:
                return self.vx(two[xo], d, a, b)
            one = {0x10A: "refp", 0x14A: "rsqrtefp", 0x20A: "rfin", 0x24A: "rfiz", 0x28A: "rfip", 0x2CA: "rfim",
                   0x20E: "upkhsb", 0x24E: "upkhsh", 0x28E: "upklsb", 0x2CE: "upklsh"}
            if xo in one:
                return self.vx(one[xo], d, b)
            imm = {0x30A: "cfux", 0x34A: "cfsx", 0x38A: "ctuxs", 0x3CA: "ctsxs", 0x20C: "spltb", 0x24C: "splth", 0x28C: "spltw"}
            if xo in imm:
                return self.vx(imm[xo], d, b, a)
            splat = {0x30C: "spltisb", 0x34C: "spltish", 0x38C: "spltisw"}
            if xo in splat:
                return self.vx(splat[xo], d, simm5)
            cmp = {0x006: "cmpequb", 0x046: "cmpequh", 0x086: "cmpequw", 0x0C6: "cmpeqfp", 0x1C6: "cmpgefp", 0x206: "cmpgtub",
                   0x286: "cmpgtuw", 0x2C6: "cmpgtfp", 0x386: "cmpgtsw"}
            if (xo & 0x3FF) in cmp:
                return self.vx(cmp[xo & 0x3FF], d, a, b, 1 if xo & 0x400 else 0)
            if xo in (0x604, 0x644):
                return ["/* the vector status register */;"]
            return self.soft(pc, w, "VMX op4 xo 0x%03x" % xo)
        if op == 5:
            if (w & 0x210) == 0:
                return self.vx("perm", d128, a128, b128, (w >> 6) & 7)
            key = w & 0x3D0
            two = {0x010: "addfp", 0x050: "subfp", 0x090: "mulfp", 0x190: "msum3fp", 0x1D0: "msum4fp", 0x210: "and", 0x250: "andc",
                   0x290: "nor", 0x2D0: "or", 0x310: "xor", 0x390: "slo", 0x3D0: "sro", 0x200: "pkshss", 0x240: "pkshus",
                   0x280: "pkswss", 0x300: "pkuhum", 0x380: "pkuwum"}
            if key in two:
                return self.vx(two[key], d128, a128, b128)
            if key == 0x0D0:
                return self.vx("maddfp", d128, a128, b128, d128)        # a * b + d
            if key == 0x110:
                return self.vx("maddfp", d128, a128, d128, b128)        # a * d + b
            if key == 0x350:
                return self.vx("sel", d128, a128, b128, d128)
            return self.soft(pc, w, "VMX128 op5 key 0x%03x" % key)
        # op 6
        imm = (w >> 16) & 31
        key = w & 0x7F0
        one = {0x330: "rfim", 0x370: "rfin", 0x3B0: "rfip", 0x3F0: "rfiz", 0x630: "refp", 0x670: "rsqrtefp"}
        if key in one:
            return self.vx(one[key], d128, b128)
        withimm = {0x230: "ctsxs", 0x270: "ctuxs", 0x2B0: "cfsx", 0x2F0: "cfux", 0x730: "spltw"}
        if key in withimm:
            return self.vx(withimm[key], d128, b128, imm)
        if key == 0x770:
            return self.vx("spltisw", d128, imm - 32 if imm & 16 else imm)
        if (w & 0x730) == 0x710:
            return self.vx("rlimi", d128, b128, imm, (w >> 6) & 3)
        if (w & 0x730) == 0x610:
            return self.soft(pc, w, "vpkd3d128")
        if key == 0x7F0:
            return self.soft(pc, w, "vupkd3d128")
        if (w & 0x630) == 0x210:
            return self.soft(pc, w, "vpermwi128")
        key = w & 0x3D0
        two = {0x050: "rlw", 0x0D0: "slw", 0x150: "sraw", 0x1D0: "srw", 0x280: "maxfp", 0x2C0: "minfp", 0x300: "mrghw", 0x340: "mrglw"}
        if key in two:
            return self.vx(two[key], d128, a128, b128)
        if key == 0x380:
            return self.vx("upkhsb", d128, b128)
        if key == 0x3C0:
            return self.vx("upklsb", d128, b128)
        cmp = {0x000: "cmpeqfp", 0x080: "cmpgefp", 0x100: "cmpgtfp", 0x200: "cmpequw"}
        if (w & 0x390) in cmp:
            return self.vx(cmp[w & 0x390], d128, a128, b128, (w >> 6) & 1)
        return self.soft(pc, w, "VMX128 op6 0x%03x" % (w & 0x7F0))

    # ---- a function
    def function(self, start, end):
        im = self.im
        self.cur = (start, end)
        self.cur_narrow = start in self.narrow and not any(self.wide(self.im.word(pc)) for pc in range(start, end, 4))
        if start in self.thunks:
            lib, ordinal = self.thunks[start]
            return "void f_%08x(PPC* s) { ppc_import(s, %d, %d, 0x%08x); }\n" % (start, lib, ordinal, start)
        leaders = {start}
        for pc in range(start, end, 4):
            w = im.word(pc)
            op = w >> 26
            if op == 18 and not (w & 1):
                t = (sx(w & 0x03FFFFFC, 26) + (0 if w & 2 else pc)) & 0xFFFFFFFF
                if start <= t < end:
                    leaders.add(t)
                if pc + 4 < end:
                    leaders.add(pc + 4)
            elif op == 16:
                t = (sx(w & 0xFFFC, 16) + (0 if w & 2 else pc)) & 0xFFFFFFFF
                if start <= t < end:
                    leaders.add(t)
            elif op == 19 and pc + 4 < end:
                leaders.add(pc + 4)
        # a jump through the count register inside the function is a jump table, whose targets no branch names:
        # there every instruction of the function is a possible target
        jumps = [pc for pc in range(start, end, 4) if im.word(pc) & 0xFC0007FF == 0x4C000420]
        if jumps and self.tables is None:
            leaders = set(range(start, end, 4))
        for pc in jumps:
            if self.tables is not None:
                leaders |= {x for x in self.tables.get(pc, []) if start <= x < end}
        ordered = sorted(leaders)
        out = ["void f_%08x(PPC* s) {" % start]
        if self.trace_values:
            # --trace-args v1,v2: a study build: every function reports when one of its first three arguments is
            # one of these values (to find the function that gets, say, a certain address of the emulated machine)
            test = " || ".join("(uint32_t)s->r[%d] == 0x%08xu" % (n, v) for v in self.trace_values for n in (3, 4, 5))
            out.append("    if (%s) ppc_trace(0x%08x, (uint32_t)s->r[3], (uint32_t)s->r[4], (uint32_t)s->r[5], (uint32_t)s->r[6]);" % (test, start))
        pc = start
        while pc < end:
            if pc in leaders:
                out.append("L_%08x:;" % pc)
            if pc in NATIVES and NATIVES[pc][0] == pc:
                # (a stretch of no instructions: C put in front of the instruction at pc, which then follows)
                out.extend("    " + line for line in NATIVES[pc][1].strip().split("\n"))
            elif pc in NATIVES:
                # a stretch of the program written by hand (natives.py): its C in place of the instructions up to
                # the stretch's end (the end of the function when none is given)
                until, code = NATIVES[pc]
                out.append("    /* native code for %08x..%08x (natives.py) */" % (pc, until or end))
                out.extend("    " + line for line in code.strip().split("\n"))
                pc = until or end
                continue
            for line in self.one(pc, im.word(pc), ordered):
                out.append("    " + line)
            pc += 4
        # running off the end: into the next function (the register save and restore helpers are entered at each
        # instruction and run to their end)
        last = im.word(end - 4) if end > start else 0
        falls = not ((last >> 26) == 18 and not (last & 1)) and last not in (0x4E800020, 0x4E800420)
        if falls:
            if end in self.starts:
                out.append("    FA f_%08x(s);" % end)
            else:
                out.append("    ppc_bad_target(s, 0x%08x, 0x%08x);" % (end - 4, end))
        out.append("}\n")
        # The registers and the condition fields the function uses become locals. FA writes all of them back (before
        # a call and at every exit), RV reloads after a call what a callee may change: r0..r13 and the condition
        # fields. The few things that work on the condition register in the state itself (mfcr, mtcrf, the vector
        # compares' record form) get the fields written back before (FC) and reloaded after (RC).
        lines = []
        for line in out[1:]:
            if "MFCR(s)" in line or "MTCRF(s" in line or "vx_cmp" in line:
                line = "    FC " + line.strip() + " RC"
            lines.append(line)
        text = "\n".join(lines)
        used = sorted({int(n) for n in re.findall(r"s->r\[(\d+)\]", text)})
        fields = sorted({int(n) for n in re.findall(r"s->cr\[(\d+)\]", text)})
        text = re.sub(r"s->r\[(\d+)\]", r"r\1", text)
        text = re.sub(r"s->cr\[(\d+)\]", r"cr\1", text)
        # the vector registers likewise (all the function uses are written back at calls and exits and reloaded
        # after calls: few functions with vector code call anything inside their loops)
        vectors = sorted({int(n) for n in re.findall(r"&s->v\[(\d+)\]", text)})
        text = re.sub(r"&s->v\[(\d+)\]", r"&v\1", text)
        head = [out[0]]
        # A function on the list narrow_functions.txt (the profile's hottest) that has no instruction that reads or
        # makes the upper half of a register keeps its registers in 32-bit locals: half the work on the MiSTer's
        # 32-bit processor. Only the registers it writes go back to the state, with the upper half 0.
        narrow = start in self.narrow and not any(self.wide(im.word(pc)) for pc in range(start, end, 4))             and not re.search(r"&r\d", text)
        if start in self.narrow:
            self.narrow_done[start] = narrow
        written = set(used)
        if narrow:
            written = {int(n) for n in re.findall(r"(?<![\w\]>.])r(\d+)\s*(?:[-+|&^]|<<|>>)?=(?!=)", text)}
        ups = sorted({int(n) for n in re.findall(r"\bup(\d+)\b", text)}) if narrow else []
        if used and narrow:
            head.append("    uint32_t " + ", ".join("r%d = (uint32_t)s->r[%d]" % (n, n) for n in used) + ";")
            if ups:
                head.append("    uint32_t " + ", ".join("up%d = (uint32_t)(s->r[%d] >> 32)" % (n, n) for n in ups) + ";")
        elif used:
            head.append("    uint64_t " + ", ".join("r%d = s->r[%d]" % (n, n) for n in used) + ";")
        if vectors:
            head.append("    PPCVector " + ", ".join("v%d = s->v[%d]" % (n, n) for n in vectors) + ";")
        if fields:
            head.append("    uint8_t " + ", ".join("cr%d = s->cr[%d]" % (n, n) for n in fields) + ";")
        flush_cr = " ".join("s->cr[%d] = cr%d;" % (n, n) for n in fields)
        reload_cr = " ".join("cr%d = s->cr[%d];" % (n, n) for n in fields)
        head.append("#define FC " + flush_cr)
        head.append("#define RC " + reload_cr)
        flush_v = " ".join("s->v[%d] = v%d;" % (n, n) for n in vectors)
        reload_v = " ".join("v%d = s->v[%d];" % (n, n) for n in vectors)
        head.append("#define FA " + " ".join(("s->r[%d] = ((uint64_t)up%d << 32) | r%d;" % (n, n, n)) if n in ups else ("s->r[%d] = r%d;" % (n, n))
                                             for n in used if n in written) + " " + flush_cr + " " + flush_v)
        head.append("#define RV " + " ".join("r%d = s->r[%d];" % (n, n) for n in used if n <= 13) + " " + reload_cr + " " + reload_v)
        return "\n".join(head) + "\n" + text + "#undef FA\n#undef RV\n#undef FC\n#undef RC\n"


def mask64(mb, me):
    """PowerPC mask of bits mb..me (bit 0 the most significant of 64), wrapping when mb > me"""
    if mb <= me:
        return ((2**64 - 1) >> mb) & (((2**64 - 1) << (63 - me)) & (2**64 - 1))
    return (2**64 - 1) & ~mask64(me + 1, mb - 1)


def main():
    im = Image(sys.argv[1])
    out = Path(sys.argv[2])
    out.mkdir(parents=True, exist_ok=True)
    files = int(sys.argv[sys.argv.index("--files") + 1]) if "--files" in sys.argv else 48
    functions, thunks, pdata = find_functions(im)
    tr = Translator(im, functions, thunks)
    bodies = [(a, tr.function(a, e)) for a, e in functions]
    total = sum(len(b) for _, b in bodies)
    per = total // files + 1
    for old in out.glob("ppc_*.c"):
        old.unlink()
    index, size, chunk = 0, 0, []

    def flush():
        nonlocal index, size, chunk
        if chunk:
            (out / ("ppc_%02d.c" % index)).write_text('#include "ppc.h"\n#include "ppc_gen.h"\n\n' + "\n".join(chunk))
            index += 1
            size, chunk = 0, []

    for a, body in bodies:
        chunk.append(body)
        size += len(body)
        if size >= per:
            flush()
    flush()
    # the vector helpers are inline functions in a header made from rt/ppc_vmx.c (make_vmx_inline.py)
    (out / "ppc_gen.h").write_text('#include "ppc_vmx_inline.h"\n'
                                   'void ppc_trace(uint32_t function, uint32_t r3, uint32_t r4, uint32_t r5, uint32_t r6);\n'
                                   'extern uint32_t rt_d3d_device;\n'
                                   'void rt_rec_port(uint32_t value);\nint rt_skip_screen(void);\n'
                                   'void rt_conv_table(uint32_t n, uint32_t source, uint32_t table, uint32_t palette);\n'
                                   'void rt_conv_row(uint32_t source, uint32_t dst, uint32_t n, uint32_t mask, uint32_t table);\n'
                                   'void rt_conv_bank(uint32_t count, uint32_t list, uint32_t source, uint32_t table, uint32_t palette);'
                                   'void rt_blit(uint32_t w, uint32_t h, uint32_t source, uint32_t dst, uint32_t palette, uint32_t pitch, int mirrored);'
                                   'void rt_conv_invalidate(void);\nvoid rt_conv_row_written(uint32_t dst, uint32_t source);\n'
                                   '#define PPC_TEXT_START 0x%08xu\n' % im.text_start +
                                   '// an indirect call: the function from the table of all code addresses, read in line\n'
                                   '#define PPC_CALLI(s, a) do { uint32_t a_ = (a), n_ = (a_ - PPC_TEXT_START) >> 2; '
                                   'PPCFunction f_ = n_ < ppc_direct_count ? ppc_direct[n_] : 0; '
                                   'if (__builtin_expect(f_ != 0, 1)) f_(s); else ppc_call(s, a_); } while (0)\n'
                                   + "".join("void f_%08x(PPC* s);\n" % a for a, _ in functions))
    table = ['#include "ppc.h"\n#include "ppc_gen.h"\n', "const PPCEntry ppc_functions[] = {"]
    table += ["    {0x%08x, f_%08x}," % (a, a) for a, _ in functions]
    table += ["};", "const unsigned ppc_function_count = %d;" % len(functions), "const uint32_t ppc_text_start = 0x%08x, ppc_text_end = 0x%08x;\n" % (im.text_start, im.text_end)]
    (out / "ppc_table.c").write_text("\n".join(table))
    instructions = sum((e - a) // 4 for a, e in functions if a not in thunks)
    lines = ["%d functions (%d from the function table, %d import thunks, %d found otherwise), %d instructions, %d C files"
             % (len(functions), sum(1 for a, _ in functions if a in pdata), len(thunks),
                sum(1 for a, _ in functions if a not in pdata and a not in thunks), instructions, index),
             "not translated yet: %d instructions of %d kinds" % (sum(tr.unknown.values()), len(tr.unknown))]
    lines += ["  %6d  %s" % (n, what) for what, n in tr.unknown.most_common()]
    if tr.narrow:
        no = sorted(a for a, ok in tr.narrow_done.items() if not ok)
        lines.append("32-bit registers: %d of the %d listed functions%s" % (sum(tr.narrow_done.values()), len(tr.narrow),
                     "; not (64-bit or carry instructions): " + " ".join("%08x" % a for a in no) if no else ""))
    (out / "summary.txt").write_text("\n".join(lines) + "\n")
    print("\n".join(lines[:40]))


if __name__ == "__main__":
    main()
