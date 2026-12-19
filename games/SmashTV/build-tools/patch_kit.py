#!/usr/bin/env python3
"""patch_kit.py <kit> <patched kit>: a copy of smashport's Linux kit with the changes the MiSTer build needs.

The kit (meathax/smashport v1.0.31, the folder `kit` of SmashTV-1.0.31-Linux-x64.tar.gz) is copied and edited; the
original stays as it is. Each edit replaces one exact piece of text and fails loudly when the text is not there
(another kit version). Nothing changes what the game does: the edits are about speed on a 32-bit ARM without a
divide instruction.

1. 64-bit divisions by constants (time conversions: picoseconds, attoseconds, CPU cycles; about 11,000 a frame,
   each a library call on the ARM) are worked out with the FPU and corrected exactly: include/stv/fastdiv64.hpp.
2. The mixer's sample index of a time (three divisions) takes a double estimate when it is not near a whole
   number, where the exact integer path decides as before.

WindyCityJess 2026-12-18. Developed with the assistance of AI.
"""
import shutil
import sys
from pathlib import Path

FASTDIV = r'''// Added by the MiSTer build (patch_kit.py): n / D and n % D for a constant D, exact.
// A 32-bit ARM without a divide instruction calls a library routine for every 64-bit division, also by a
// constant. Here the quotient is estimated with the FPU and corrected with integer arithmetic. Other machines
// keep the plain division.
#pragma once
#include <cstdint>

namespace stv {
template <std::uint64_t D> inline std::uint64_t fast_divmod(std::uint64_t n, std::uint64_t& rem) {
#if defined(__arm__)
    if (n < (std::uint64_t(1) << 62) && D >= 100000) {     // the estimate is then less than one off
        const double x = (double(std::uint32_t(n >> 32)) * 4294967296.0 + double(std::uint32_t(n))) * (1.0 / double(D));
        std::uint32_t hi = std::uint32_t(x * (1.0 / 4294967296.0));
        double rest = x - double(hi) * 4294967296.0;
        if (rest < 0) { --hi; rest += 4294967296.0; }
        else if (rest >= 4294967296.0) { ++hi; rest -= 4294967296.0; }
        std::uint64_t q = (std::uint64_t(hi) << 32) | std::uint32_t(rest);
        std::int64_t r = std::int64_t(n - q * D);
        while (r < 0) { --q; r += std::int64_t(D); }
        while (r >= std::int64_t(D)) { ++q; r -= std::int64_t(D); }
        rem = std::uint64_t(r);
        return q;
    }
#endif
    rem = n % D;
    return n / D;
}
template <std::uint64_t D> inline std::uint64_t fast_div(std::uint64_t n) {
    std::uint64_t rem;
    return fast_divmod<D>(n, rem);
}
}  // namespace stv
'''

EDITS = [
    # ---- sound CPU cycle <-> time
    ("include/stv/snd/ops.hpp",
     "#include <cstdint>\n#include <functional>",
     "#include \"stv/fastdiv64.hpp\"\n\n#include <cstdint>\n#include <functional>"),
    ("include/stv/snd/ops.hpp",
     "    return Atto{int64_t(cyc / 2000000), int64_t(cyc % 2000000) * kCpuAs};",
     "    uint64_t rem; const uint64_t sec = fast_divmod<2000000>(cyc, rem);\n"
     "    return Atto{int64_t(sec), int64_t(rem) * kCpuAs};"),
    ("include/stv/snd/ops.hpp",
     "inline uint64_t cyc_floor(const Atto& t) { return uint64_t(t.sec) * 2000000 + uint64_t(t.as / kCpuAs); }",
     "inline uint64_t cyc_floor(const Atto& t) { return uint64_t(t.sec) * 2000000 + fast_div<500000000000ull>(uint64_t(t.as)); }"),
    ("include/stv/snd/ops.hpp",
     "inline uint64_t cyc_ceil(const Atto& t) { return cyc_floor(t) + (t.as % kCpuAs ? 1 : 0); }",
     "inline uint64_t cyc_ceil(const Atto& t) {\n"
     "    uint64_t rem; const uint64_t cyc = fast_divmod<500000000000ull>(uint64_t(t.as), rem);\n"
     "    return uint64_t(t.sec) * 2000000 + cyc + (rem ? 1 : 0);\n"
     "}"),
    # ---- scheduler
    ("include/stv/game/cosched.hpp",
     "    static Atto from_ps(u64 ps) { return Atto{int64_t(ps / 1000000000000ull), int64_t(ps % 1000000000000ull) * 1000000}; }",
     "    static Atto from_ps(u64 ps) {\n"
     "        std::uint64_t rem; const std::uint64_t sec = fast_divmod<1000000000000ull>(ps, rem);\n"
     "        return Atto{int64_t(sec), int64_t(rem) * 1000000};\n"
     "    }"),
    ("src/game/cosched.cpp",
     "u64 main_cycles_floor(const Atto& t) { return u64(t.sec) * 5000000ull + u64(t.as / 200000000000LL); }",
     "u64 main_cycles_floor(const Atto& t) { return u64(t.sec) * 5000000ull + fast_div<200000000000ull>(u64(t.as)); }"),
    ("src/game/cosched.cpp",
     "    base_ps_ = u64(base_.sec) * 1000000000000ull + u64(base_.as / 1000000);",
     "    base_ps_ = u64(base_.sec) * 1000000000000ull + fast_div<1000000>(u64(base_.as));"),
    ("src/game/cosched.cpp",
     "        next_stream_ps_ = u64(next_stream_.sec) * 1000000000000ull + u64(next_stream_.as / 1000000);",
     "        next_stream_ps_ = u64(next_stream_.sec) * 1000000000000ull + fast_div<1000000>(u64(next_stream_.as));"),
    # ---- mixer: sample index of a time
    ("src/snd/audio.cpp",
     "    const uint64_t as = uint64_t(t.as);\n    const uint64_t hi = as / 1000000000ull, lo = as % 1000000000ull;",
     "    const uint64_t as = uint64_t(t.as);\n"
     "#if defined(__arm__)\n"
     "    {   // MiSTer build: as * rate / 1e18 is below 2^32 and the double is within 1e-9 of it, so away from a\n"
     "        // whole number its floor is exact; next to one the integer path below decides\n"
     "        const double x = (double(uint32_t(as >> 32)) * 4294967296.0 + double(uint32_t(as))) * double(rate) * 1e-18;\n"
     "        const uint32_t whole = uint32_t(x);\n"
     "        const double frac = x - double(whole);\n"
     "        if (frac > 1e-6 && frac < 1.0 - 1e-6) return uint64_t(t.sec) * rate + whole;\n"
     "    }\n"
     "#endif\n"
     "    const uint64_t hi = as / 1000000000ull, lo = as % 1000000000ull;"),
    # ---- YM2151 worker thread: hand its work over in smaller batches, so little is left to wait for at the end
    # of a frame (a quarter of a frame's synthesis was)
    ("src/snd/board.cpp",
     "    if (ya_->staged_samples >= 256 || ya_->staged.size() >= 512) ya_->flush();",
     "    if (ya_->staged_samples >= STV_YM_BATCH || ya_->staged.size() >= 512) ya_->flush();"),
    ("src/snd/board.cpp",
     "#include \"ymfm_opm.h\"\n#include \"ym_chip.hpp\"",
     "#include \"ymfm_opm.h\"\n#include \"ym_chip.hpp\"\n\n#ifndef STV_YM_BATCH\n#define STV_YM_BATCH 256\n#endif"),
    # ---- widescreen scan-out (STV_LEAN_SCANOUT): the picture (frame), the coverage inks and the depths, which the
    # turrets and companions draw against, are written as before. The three extra copies of every line that only
    # the Windows host's effects read (the picture without blobs, the motion tags, the floor behind sprites) are
    # not: on the MiSTer they cost a third of the game's time. The motion bookkeeping reads the tags from the
    # video memory instead, with the same result.
    ("src/gsp/machine.cpp",
     "        zero_u16(clean, usize(first)); zero_u16(clean + last, tail);\n"
     "        zero_u16(tagged, usize(first)); zero_u16(tagged + last, tail);\n"
     "        zero_u16(behind, usize(first)); zero_u16(behind + last, tail);\n",
     "#if !STV_LEAN_SCANOUT\n"
     "        zero_u16(clean, usize(first)); zero_u16(clean + last, tail);\n"
     "        zero_u16(tagged, usize(first)); zero_u16(tagged + last, tail);\n"
     "        zero_u16(behind, usize(first)); zero_u16(behind + last, tail);\n"
     "#endif\n"),
    ("src/gsp/machine.cpp",
     "            for(;i<n;++i){\n"
     "                const u16 pen=display_pen(in[i]);\n"
     "                out[i]=pen;\n"
     "                const u16 sh=u16(pen | (u16(cov[i])<<12));\n"
     "                show[i]=sh;\n",
     "#if STV_LEAN_SCANOUT\n"
     "            for(;i<n;++i){\n"
     "                const u16 pen=display_pen(in[i]);\n"
     "                out[i]=pen;\n"
     "                show[i]=u16(pen | (u16(cov[i])<<12));\n"
     "                any=u16(any|tag_in[i]);\n"
     "            }\n"
     "#else\n"
     "            for(;i<n;++i){\n"
     "                const u16 pen=display_pen(in[i]);\n"
     "                out[i]=pen;\n"
     "                const u16 sh=u16(pen | (u16(cov[i])<<12));\n"
     "                show[i]=sh;\n"),
    ("src/gsp/machine.cpp",
     "                bh[i]=tag ? display_pen(back_in[i]) : sh;\n            }\n",
     "                bh[i]=tag ? display_pen(back_in[i]) : sh;\n            }\n#endif\n"),
    ("src/gsp/machine.cpp",
     "            if(any) note_tags(tg, n, 0);\n",
     "#if STV_LEAN_SCANOUT\n"
     "            if(any){   // as note_tags(tg, n, 0): tg is the tag without the blast bit, 0 for a hidden blast\n"
     "                u16 last_tag=0;\n"
     "                for(usize j=0;j<n;++j){\n"
     "                    const u16 raw=tag_in[j];\n"
     "                    if(!raw || (hide_blasts && (raw & blast_tag_bit))) continue;\n"
     "                    const u16 tag=u16(raw & ~blast_tag_bit);\n"
     "                    if(tag && tag!=last_tag){ last_tag=tag; scanned[tag-1]=history[tag-1][0].frame; }\n"
     "                }\n"
     "            }\n"
     "#else\n"
     "            if(any) note_tags(tg, n, 0);\n"
     "#endif\n"),
    # ---- cheats (the MiSTer menu's Cheats page): a word the translated program can test. Bit 0: Unlimited Ammo,
    # for which build_stv.sh makes the six shot-counter decrements of SHOTS.ASM conditional (MAME's cheat file
    # replaces those instructions with NOPs).
    ("include/stv/gsp/ops.hpp",
     "extern u8 l8_cov[];",
     "extern u8 l8_cov[];\nextern unsigned stv_mister_cheats;   // MiSTer build: bit 0 = unlimited ammo"),
    ("src/gsp/machine.cpp",
     "void Machine::render_line(int scanline) {",
     "#ifndef STV_LEAN_SCANOUT\n#define STV_LEAN_SCANOUT 0\n#endif\nvoid Machine::render_line(int scanline) {"),
]


def main():
    kit, out = Path(sys.argv[1]), Path(sys.argv[2])
    if not out.exists():
        shutil.copytree(kit, out)       # with the files' times, so only edited files are compiled again
    patched = {"include/stv/fastdiv64.hpp": FASTDIV}
    for name, old, new in EDITS:
        text = patched.get(name)
        if text is None:
            text = (kit / name).read_text(encoding="utf-8")
        if text.count(old) != 1:
            sys.exit(f"patch_kit: {name}: expected the text once, found it {text.count(old)} times:\n{old}")
        patched[name] = text.replace(old, new)
    changed = []
    for name, text in patched.items():
        path = out / name
        if not path.exists() or path.read_text(encoding="utf-8") != text:
            path.write_text(text, encoding="utf-8", newline="\n")
            changed.append(name)
    if changed:
        print(f"patched kit in {out}: wrote {', '.join(changed)}")


main()
