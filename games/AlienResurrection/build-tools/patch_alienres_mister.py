#!/usr/bin/env python3
"""Patch an AlienReRecomp tree (DiegoDeDios/AlienReRecomp, MIT) for the MiSTer front end (mister/mister_main.c).

Idempotent: run it as often as you like.
  patch_alienres_mister.py <AlienReRecomp tree>

  - src/hw/sio.c: pad_get_motors(), the DualShock motor values the game set (rumble on the MiSTer pad)
  - src/hw/cdrom.c: every sector read goes past mister_cd_sector() of the front end (the logo films cut short)
  - src/runtime/memcard.c: no SDL3 (mkdir instead of SDL_CreateDirectory) when MISTER_HYBRID is defined
  - src/hw/mdec.c: the films' inverse DCT with NEON (build-tools/mdec_idct_neon.h), 2026-12-22
WindyCityJess, 2026-12-12, developed with the assistance of AI.
"""
import sys
from pathlib import Path


def patch(path, old, new, marker):
    text = path.read_text()
    if marker in text:
        print(f"{path.name}: already patched")
        return
    if old not in text:
        sys.exit(f"{path.name}: anchor not found, upstream changed")
    path.write_text(text.replace(old, new, 1))
    print(f"{path.name}: patched")


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    tree = Path(sys.argv[1])
    sio = tree / "src/hw/sio.c"
    patch(sio,
          "static void sio_ack_event(",
          "/* MiSTer port: the motors as the game set them (small: on/off, large: 0..255) */\n"
          "void pad_get_motors(int port, uint8_t *small, uint8_t *large) {\n"
          "    const Pad *p = &g_pad[port & 1];\n"
          "    *small = p->motor[0], *large = p->motor[1];\n"
          "}\n\n"
          "static void sio_ack_event(",
          "pad_get_motors")
    cd = tree / "src/hw/cdrom.c"
    patch(cd,
          "    disc_read_sector(cd.lba, raw);\n    cd.stat &= (uint8_t)~STAT_SEEK;",
          "    disc_read_sector(cd.lba, raw);\n"
          "#ifdef MISTER_HYBRID\n"
          "    { extern void mister_cd_sector(uint32_t lba, uint8_t *raw2352); mister_cd_sector(cd.lba, raw); }   /* the front end may edit a sector (logo films) */\n"
          "#endif\n"
          "    cd.stat &= (uint8_t)~STAT_SEEK;",
          "mister_cd_sector")
    mc = tree / "src/runtime/memcard.c"
    patch(mc,
          "#include <SDL3/SDL_filesystem.h>",
          "#ifdef MISTER_HYBRID\n#include <sys/stat.h>\n#define SDL_CreateDirectory(d) mkdir((d), 0755)\n"
          "#else\n#include <SDL3/SDL_filesystem.h>\n#endif",
          "MISTER_HYBRID")
    ss = tree / "src/runtime/savestate.c"
    patch(ss,
          '#include "../platform/launcher.h" /* PORT_VERSION */',
          '#ifdef MISTER_HYBRID\n#define PORT_VERSION "0.0.0-mister" /* quick saves belong to this build */\n'
          '#else\n#include "../platform/launcher.h" /* PORT_VERSION */\n#endif',
          "0.0.0-mister")
    # the reverb's ring address: a 64-bit modulo per access is a library call on the Cortex-A9 (no divider);
    # the offset is within a few ring sizes, so adding / subtracting gives the same address
    spu = tree / "src/hw/spu.c"
    patch(spu,
          "    int64_t a = (int64_t)S.rev_cur + off - base;\n    a %= size;\n    if (a < 0) a += size;",
          "    int32_t a = (int32_t)S.rev_cur + off - (int32_t)base; /* MiSTer port: no 64-bit modulo */\n"
          "    while (a < 0) a += (int32_t)size;\n    while (a >= (int32_t)size) a -= (int32_t)size;",
          "MiSTer port: no 64-bit modulo")
    # the films' inverse DCT with NEON (build-tools/mdec_idct_neon.h: the same numbers, test_idct.sh); the original
    # stays for every other build
    mdec = tree / "src/hw/mdec.c"
    patch(mdec,
          "static void idct(int16_t blk[64]) {\n    int32_t tmp[64];",
          "#if defined(MISTER_HYBRID) && defined(__ARM_NEON)\n"
          "#include \"mdec_idct_neon.h\" /* MiSTer port: NEON idct */\n"
          "static void idct(int16_t blk[64]) { mdec_idct_neon(blk, M.scale); }\n"
          "#else\n"
          "static void idct(int16_t blk[64]) {\n    int32_t tmp[64];",
          "MiSTer port: NEON idct")
    patch(mdec,
          "            blk[x + y * 8] = (int16_t)(v < -32768 ? -32768 : (v > 32767 ? 32767 : v));\n        }\n}\n",
          "            blk[x + y * 8] = (int16_t)(v < -32768 ? -32768 : (v > 32767 ? 32767 : v));\n        }\n}\n"
          "#endif /* MiSTer port: NEON idct end */\n",
          "MiSTer port: NEON idct end")


if __name__ == "__main__":
    main()
