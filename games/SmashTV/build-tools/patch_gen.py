#!/usr/bin/env python3
"""patch_gen.py <generated> <copy>: the translated program (prepare.py's output) as the MiSTer build compiles it.

1. The translated program marks every instruction it runs in a coverage table (l8_cov, for smashport's own tools;
   nothing in the game reads it): a store per instruction. The copy has none of those lines.
2. Unlimited Ammo (the MiSTer menu's Cheats page): the six places where SHOTS.ASM counts a special weapon's shots
   down (DEC A0 between the read and the write of the torso's SHOTCNT) do it only while bit 0 of
   stv_mister_cheats is clear. They are the six instructions MAME's cheat file for smashtv rev 8.00 turns into
   NOPs ("Infinite Ammo"); the flags the next instruction tests are then the read's, as with the NOP.

Fails when a place does not look as expected (another ROM revision or kit version).
WindyCityJess 2026-12-18. Developed with the assistance of AI.
"""
import re
import shutil
import sys
from pathlib import Path

AMMO_SITES = (0xffe339e0, 0xffe33c60, 0xffe33f50, 0xffe341c0, 0xffe34350, 0xffe344a0)
DEC_BODY = "  { u32 a=c.a[0], b=1u, r=a-b; clr(c,ST_N|ST_C|ST_Z|ST_V); set_nzcv_sub(c,a,b,r); c.a[0]=r; }"
COVERAGE = re.compile(r"^\s*l8_cov\[[0-9]+\] = 1;\s*$")


def main():
    source, out = Path(sys.argv[1]), Path(sys.argv[2])
    stamp = out / ".done"
    if stamp.exists() and stamp.stat().st_mtime >= Path(__file__).stat().st_mtime:
        return
    if out.exists():
        shutil.rmtree(out)
    shutil.copytree(source, out)
    found = set()
    for path in sorted((out / "l8").glob("l8_chunk_*.cpp")):
        lines = [line for line in path.read_text(encoding="utf-8").split("\n") if not COVERAGE.match(line)]
        for site in AMMO_SITES:
            label = f"L_{site:08x}: // DEC A0"
            for i, line in enumerate(lines):
                if line.startswith(label):
                    if lines[i + 1] != DEC_BODY:
                        sys.exit(f"patch_gen: {path.name}: unexpected code after {label}:\n{lines[i + 1]}")
                    lines[i + 1] = "  if (!(stv_mister_cheats & 1u))" + DEC_BODY[1:]
                    found.add(site)
        path.write_text("\n".join(lines), encoding="utf-8", newline="\n")
    missing = [f"{s:08x}" for s in AMMO_SITES if s not in found]
    if missing:
        sys.exit("patch_gen: ammo sites not found: " + ", ".join(missing))
    stamp.write_text("done\n")
    print(f"translated program for the MiSTer build in {out}")


main()
