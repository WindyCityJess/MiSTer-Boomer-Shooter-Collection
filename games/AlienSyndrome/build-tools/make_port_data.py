#!/usr/bin/env python3
"""Makes every data file of the Pinedra port from the unpacked game data.

  make_port_data.py <unpacked folder> <AS.ELF> <out folder> [stage, default 0]

<unpacked folder> is the output of fbc_list.py -s -x (data/unpacked). The out folder is what goes next to the
program on the MiSTer: the stage (picture, collision, tables), both players, the weapons, doors, items, prisoners,
enemies and sounds. Runs the other tools of this folder.

With AS_ONLY_MODELS=1 in the environment only the model files (rwchar.py pack) are made again; each is written
under another name and renamed, so this can run while the game reads the folder.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ONLY_MODELS = bool(os.environ.get("AS_ONLY_MODELS"))     # only the model files (rwchar.py pack) are made again


def run(tool, *args):
    if ONLY_MODELS and tool != "rwchar.py":
        return True
    r = subprocess.run([sys.executable, os.path.join(HERE, tool)] + [str(a) for a in args], capture_output=True, text=True)
    last = (r.stdout.strip().splitlines() or [""])[-1]
    print(("   " if r.returncode == 0 else "!! ") + last + ("" if r.returncode == 0 else "\n" + r.stdout + r.stderr))
    return r.returncode == 0


def main():
    if len(sys.argv) < 4:
        print(__doc__)
        return 1
    U, elf, out = sys.argv[1], sys.argv[2], sys.argv[3]
    st = int(sys.argv[4]) if len(sys.argv) > 4 else 0
    os.makedirs(out, exist_ok=True)
    S = os.path.join(U, "STAGE%02d.FBC" % st)
    M = os.path.join(S, "MapModel.fbc")
    P = os.path.join(U, "PLAYERS.FBC")
    o = lambda n: os.path.join(out, n)                                       # noqa: E731
    mapfile = os.path.join(M, "as_map%02d.rp2" % st)

    if os.path.isdir(S):
        run("rw2bench.py", o("stage%02d.bin" % st), mapfile)
        run("rwcoll.py", o("coll%02d.bin" % st), os.path.join(M, "as_map%02dcoli.rp2" % st), os.path.join(M, "as_map%02dcoli2.rp2" % st))
        paths = os.path.join(S, "Path.fbc")           # not every stage has patrol paths
        run("stagetab.py", elf, st, o("stage%02d.txt" % st), *([paths] if os.path.isdir(paths) else []))
    else:
        # the last stage is only its boss room: no map of its own; the shared items and prisoners come from stage 0
        if not ONLY_MODELS:
            with open(o("stage%02d.txt" % st), "w", newline="\n") as f:
                f.write("start 0 800\nbossstart -150 600\n")
        S = os.path.join(U, "STAGE00.FBC")
        mapfile = os.path.join(S, "MapModel.fbc", "as_map00.rp2")
    B = os.path.join(U, "BSTAGE%02d.FBC" % st, "MapModel.fbc")        # the boss room
    if os.path.isdir(B):                        # the names' case and extensions differ between stages
        names = {os.path.splitext(n)[0].lower(): os.path.join(B, n) for n in os.listdir(B)}
        base = "as_map%02db" % st
        run("rw2bench.py", o("bstage%02d.bin" % st), names[base])
        run("rwcoll.py", o("bcoll%02d.bin" % st), names[base + "coli"], names[base + "coli2"])
    for n in (1, 2):
        d = os.path.join(P, "p%d.fbc" % n)
        run("rwchar.py", "pack", o("p%d.bin" % n), os.path.join(d, "Model.fbc", "Player%02d.dff" % n),
            os.path.join(d, "Model.fbc", "p%d_tex.rp2" % n), os.path.join(d, "Anm.fbc"), os.path.join(d, "BlendAnm.fbc"))
    for n in range(7):
        w = os.path.join(P, "wepon%d.fbc" % n, "Model.fbc", "wep_%02d.rp2" % n)
        run("rwchar.py", "pack", o("wep%d.bin" % n), w, w, w)
    for n in (1, 2):                                                         # door type 0 and 1
        d = os.path.join(S, "Door.fbc", "as_map%02d_d%d.rp2" % (st, n))
        if os.path.exists(d) and "STAGE%02d" % st in S:
            run("rwchar.py", "pack", o("door%02d_%d.bin" % (st, n - 1)), d, mapfile, d)
    it = os.path.join(S, "Item.fbc")
    for n in list(range(8)) + [50]:
        run("rwchar.py", "pack", o("item%02d.bin" % n), os.path.join(it, "item_%02d.dff" % n), os.path.join(it, "item_tex.rp2"),
            os.path.join(it, "item_%02d.anm" % n))
    pr = os.path.join(S, "Prisoner.fbc")
    for n in range(6):
        p = os.path.join(pr, "pris_%02d.rp2" % n)
        run("rwchar.py", "pack", o("pris%d.bin" % n), p, p, p, os.path.join(pr, "pris_%02dT.anm" % n))
    t = os.path.join(pr, "pris_trap.rp2")
    run("rwchar.py", "pack", o("trap.bin"), t, t, t)

    # the stage's regular enemies (docs/logic_enemies_stage0.md, logic_enemies_stage1.md): enm<stage>_<n>.bin in the
    # order of the game's model pools; the boss room's models the same way as boss<stage>_<n>.bin
    z = os.path.join(U, "ZAKOST%02d.FBC" % st)
    tex = os.path.join(z, "zako%02dTex.rp2" % st)
    zako = {0: [("zako00.fbc", "enm00A"), ("zako00.fbc", "enm00B"), ("zako00.fbc", "enm00C"), ("zako00tama.fbc", "enm00_tama")],
            1: [("zako01.fbc", "enm01A"), ("zako01.fbc", "enm01B"), ("zako01.fbc", "enm01C"), ("zako01gen.fbc", "enm01Gen")],
            2: [("zako02.fbc", "enm02"), ("zako02.fbc", "enm02.slot001"), ("zako02.fbc", "enm02.slot002"), ("zako02eye.fbc", "enm02_eye")],
            3: [("zako03.fbc", "enm03"), ("zako03gen.fbc", "enm03Gen")],
            4: [("zako04A.fbc", "enm04AA"), ("zako04A.fbc", "enm04AB"), ("zako04B.fbc", "enm04B")],
            5: [("zako05A.fbc", "enm05A"), ("zako05A.fbc", "enm05A.slot001"), ("zako05A.fbc", "enm05B"), ("zako05C.fbc", "enm05C"),
                ("zako05D.fbc", "enm05D")]}
    for n, (cont, name) in enumerate(zako.get(st, [])):
        run("rwchar.py", "pack", o("enm%d_%d.bin" % (st, n)), os.path.join(z, cont, "Model.fbc", name + ".dff"), tex,
            os.path.join(z, cont, "Anm.fbc"))
    bz = os.path.join(U, "BOSSST%02d.FBC" % st)
    boss = {0: [("boss00", "boss00"), ("Aslime", "Aslime"), ("Bslime", "Bslime"), ("Gslime", "Gslime"), ("Tslime", "Tslime")],
            1: [("boss01Aa", "boss01Aa"), ("boss01Ab", "boss01Ab"), ("boss01Ac", "boss01Ac"), ("boss01Ad", "boss01Ad"),
                ("boss01Ae", "boss01Ae"), ("boss01Af", "boss01Af"), ("boss01A_tama", "boss01A_tama"), ("boss01Ba", "boss01B")],
            2: [("boss02" + c, "boss02" + c) for c in "ABCDEFGHI"],
            3: [("boss03A", "boss03A"), ("boss03B", "boss03B")],
            4: [("boss04A", "boss04A"), ("boss04B", "boss04B")],
            5: [("boss05A", "boss05A"), ("boss05B", "boss05B"), ("boss05C", "boss05C")],
            6: [("boss06A", "boss06A"), ("boss06C", "boss06C"), ("boss06B", "boss06B"), ("boss06D", "boss06D")]}
    for n, (cont, name) in enumerate(boss.get(st, [])):
        run("rwchar.py", "pack", o("boss%d_%d.bin" % (st, n)), os.path.join(bz, cont + ".fbc", "Model.fbc", name + ".dff"),
            os.path.join(bz, "boss%02dTex.rp2" % st), os.path.join(bz, cont + ".fbc", "Anm.fbc"))
    # the demos (docs/logic_demos.md): the stage start's cameras, the boss scenes' cameras and their two models
    rd = os.path.join(U, "RDEMO%02d.FBC" % st, "DCam.fbc")
    if os.path.isdir(rd):
        run("demopack.py", "cams", o("rdemo%d.bin" % st), rd)
    bd = os.path.join(U, "BRDEMO%02d.FBC" % st)
    if os.path.isdir(bd):
        run("demopack.py", "cams", o("bdemo%d.bin" % st), os.path.join(bd, "DCam.fbc"))
        for k in (0, 1):
            dm = os.path.join(bd, "DEnm.fbc", "B%02dDEnm%02d.rp2" % (st, k))
            run("rwchar.py", "pack", o("bdemo%d_%d.bin" % (st, k)), dm, os.path.join(bz, "boss%02dTex.rp2" % st), dm)
    # the scenes between the stages: the approach (INST) and the escape (OUTST) in space, each with its cameras, the
    # player's ship and the stage's ship; the approach also has two text pictures
    import struct

    def picture(src, tname, dst):
        if ONLY_MODELS:
            return True
        for t in rwps2.textures(open(src, "rb").read()):
            if t.name.lower() == tname.lower():
                rwps2.decode_texture(t)
                with open(o(dst), "wb") as f:
                    f.write(b"ASI1" + struct.pack("<2I", t.w, t.h) + bytes(t.rgba))
                print("   %s -> %s (%dx%d)" % (tname, dst, t.w, t.h))
                return True
        print("!! no picture %s in %s" % (tname, src))
        return False

    sys.path.insert(0, HERE)
    import rwps2
    for kind, ship in (("INST", "demoOP"), ("OUTST", "demoEND")):
        c = os.path.join(U, "%s%02d.FBC" % (kind, st))
        if not os.path.isdir(c):
            continue
        pre = kind.lower() + str(st)
        run("demopack.py", "cams", o(pre + ".bin"), os.path.join(c, "DCam.fbc"))
        if not os.path.exists(o("space.bin")):
            run("rw2bench.py", o("space.bin"), os.path.join(c, "DMdl.fbc", "space.rp2"))
        for k, name in enumerate((ship, "%02d_%s" % (st, ship))):
            m = os.path.join(c, "DMdl.fbc", name + ".rp2")
            if os.path.exists(m):
                run("rwchar.py", "pack", o("%s_%d.bin" % (pre, k)), m, m, m)
        txd = os.path.join(c, "terop.txd")
        if os.path.exists(txd):
            picture(txd, "evtit_%02d" % (st + 1), pre + "_t0.bin")
            picture(txd, "evtxt_%02d" % (st + 1), pre + "_t1.bin")
    # the opening scene behind the title: its camera, space and the ship
    opm = os.path.join(U, "OP.FBC", "Model.fbc")
    if os.path.isdir(opm) and (ONLY_MODELS or not os.path.exists(o("op_0.bin"))):
        run("demopack.py", "cams", o("op.bin"), opm)
        run("rw2bench.py", o("op_w.bin"), os.path.join(opm, "op_space.rp2"))
        run("rwchar.py", "pack", o("op_0.bin"), os.path.join(opm, "ship01.rp2"), os.path.join(opm, "ship01.rp2"), os.path.join(opm, "ship01.rp2"))
    # PLAYER SELECT: the title's own two player models with their two animations (standing, raising the gun)
    tm = os.path.join(U, "TITLEDAT.FBC", "Model.fbc")
    if os.path.isdir(tm) and (ONLY_MODELS or not os.path.exists(o("psel1.bin"))):
        for n in (1, 2):
            run("rwchar.py", "pack", o("psel%d.bin" % n), os.path.join(tm, "Player%02d.dff" % n), os.path.join(tm, "p%d_tex.rp2" % n),
                os.path.join(tm, "P%d_select.anm" % n), os.path.join(tm, "P%d_pose.anm" % n))
    # the ending (with the last stage): two scenes, then the staff roll's pictures and lines
    e1, e2 = os.path.join(U, "EDEMOS1.FBC"), os.path.join(U, "EDEMOS2.FBC")
    if st == 6 and os.path.isdir(e1) and os.path.isdir(e2):
        for n, e in ((1, e1), (2, e2)):
            run("demopack.py", "cams", o("end%d.bin" % n), os.path.join(e, "DCam.fbc"))
            run("rw2bench.py", o("end%d_w.bin" % n), os.path.join(e, "DMdl.fbc", "scene%02dmap.rp2" % n))
            k = 0
            if n == 1:
                for name in ["scene01_pris%02d" % i for i in range(7)] + ["scene01map_d"]:
                    m = os.path.join(e, "DMdl.fbc", name + ".rp2")
                    tex = m if name != "scene01map_d" else m + "," + os.path.join(e, "DMdl.fbc", "scene01map.rp2")
                    run("rwchar.py", "pack", o("end1_%d.bin" % k), m, tex, m)
                    k += 1
            for p in (1, 2):
                d2 = os.path.join(e, "DMdl2.fbc")
                run("rwchar.py", "pack", o("end%d_%d.bin" % (n, k)), os.path.join(d2, "scene%02d_P%d.dff" % (n, p)),
                    os.path.join(d2, "p%d_tex.rp2" % p), os.path.join(d2, "scene%02d_P%d.anm" % (n, p)))
                k += 1
        sr = os.path.join(os.path.dirname(elf), "DATA", "AS", "STFROLL", "STFROLL.TXD")
        if os.path.exists(sr):
            picture(sr, "ending_bg_01", "staff_bg1.bin")
            picture(sr, "ending_bg_02", "staff_bg2.bin")
        with open(elf, "rb") as f:
            ed = f.read()
        lines = []
        for a in range(0x39C6E0, 0x39C8FC, 4):
            (p,) = struct.unpack_from("<I", ed, a - 0xFFF80)
            s = b""
            if p:
                q = p - 0xFFF80
                s = ed[q:ed.index(b"\0", q)]
            lines.append(s.decode("latin-1"))
        if not ONLY_MODELS:
            with open(o("staff.txt"), "w", newline="\n") as f:
                f.write("\n".join(lines) + "\n")
            print("   staff roll: %d lines" % len(lines))
    op = os.path.join(P, "option0.fbc", "Model.fbc", "opt_00.rp2")
    run("rwchar.py", "pack", o("option.bin"), op, op, op)
    if ONLY_MODELS:
        return 0

    # pictures: the game's font and its title logo ("ASI1", width, height, RGBA)
    sys.path.insert(0, HERE)
    import struct
    import rwps2
    disc = os.path.join(os.path.dirname(os.path.abspath(elf)), "DATA", "AS")
    for src, tname, dst in ((os.path.join(disc, "FONT", "FONT.TXD"), "font_01", "font.bin"),
                            (os.path.join(U, "TITLEDAT.FBC", "Title.txd"), "title_logo_01", "logo.bin"),
                            (os.path.join(disc, "UI", "UI.TXD"), "UI_001A", "ui.bin"),
                            (os.path.join(disc, "UI", "UI.TXD"), "UI_001B", "ui_b.bin"),
                            (os.path.join(disc, "UI", "UI.TXD"), "UI_002", "ui_c.bin"),
                            (os.path.join(U, "TITLEDAT.FBC", "Title.txd"), "title_patternBG_1", "title_bg.bin"),
                            (os.path.join(U, "TITLEDAT.FBC", "Title.txd"), "title_patternBG_2", "title_bg2.bin"),
                            (os.path.join(U, "TITLEDAT.FBC", "Title.txd"), "title_logo_02", "title_ages.bin"),
                            # the opening's story, three text pictures
                            (os.path.join(U, "OP.FBC", "Title.txd"), "op_txt_01", "op_txt1.bin"),
                            (os.path.join(U, "OP.FBC", "Title.txd"), "op_txt_02", "op_txt2.bin"),
                            (os.path.join(U, "OP.FBC", "Title.txd"), "op_txt_03", "op_txt3.bin"),
                            # the logo's build-up after the opening: letter pieces, bevel, red pattern, stencil
                            (os.path.join(U, "OP.FBC", "Title.txd"), "title_animation_1", "logo_a1.bin"),
                            (os.path.join(U, "OP.FBC", "Title.txd"), "title_animation_2", "logo_a2.bin"),
                            (os.path.join(U, "OP.FBC", "Title.txd"), "title_animation_3", "logo_a3.bin"),
                            (os.path.join(U, "OP.FBC", "Title.txd"), "title_animation_4", "logo_a4.bin"),
                            # the save screens' messages (as_save.h): format?, now saving, now formatting, now
                            # creating, now loading, format cancelled
                            (os.path.join(disc, "UI", "UI.TXD"), "system_message_02", "sysmsg02.bin"),
                            (os.path.join(disc, "UI", "UI.TXD"), "system_message_06", "sysmsg06.bin"),
                            (os.path.join(disc, "UI", "UI.TXD"), "system_message_11", "sysmsg11.bin"),
                            (os.path.join(disc, "UI", "UI.TXD"), "system_message_12", "sysmsg12.bin"),
                            (os.path.join(disc, "UI", "UI.TXD"), "system_message_13", "sysmsg13.bin"),
                            (os.path.join(disc, "UI", "UI.TXD"), "system_message_14", "sysmsg14.bin"),
                            (os.path.join(disc, "UI", "UI.TXD"), "map_%02d" % (st + 1), "map%d.bin" % st))[:22 if st < 6 else 21]:
        if os.path.exists(src):
            for t in rwps2.textures(open(src, "rb").read()):
                if t.name == tname:
                    rwps2.decode_texture(t)
                    with open(o(dst), "wb") as f:
                        f.write(b"ASI1" + struct.pack("<2I", t.w, t.h) + bytes(t.rgba))
                    print("   %s -> %s (%dx%d)" % (tname, dst, t.w, t.h))

    # the effect pictures of TEXALL.FBC in one sheet, fx.bin (512 x 256): the 16 explosion frames in two rows, then the
    # soft glow, the ball, the smoke and the shot
    texall = os.path.join(U, "TEXALL.FBC")
    if os.path.isdir(texall):
        pics = {}
        for fn in ("Tex.txd", "TexAnm.txd"):
            for t in rwps2.textures(open(os.path.join(texall, fn), "rb").read()):
                rwps2.decode_texture(t)
                pics[t.name] = t
        sheet = bytearray(512 * 256 * 4)

        def paste(name, x0, y0):
            t = pics.get(name)
            if not t:
                return
            for y in range(t.h):
                sheet[((y0 + y) * 512 + x0) * 4:((y0 + y) * 512 + x0 + t.w) * 4] = t.rgba[y * t.w * 4:(y + 1) * t.w * 4]
        for i in range(16):
            paste("exp0_%02d" % i, (i % 8) * 64, (i // 8) * 64)
        for i, name in enumerate(("sphere00", "sphere01", "smoke00", "shot00")):
            paste(name, i * 64, 128)
        # blood splats, flesh chunks, the muzzle flash, the shock wave, the flame and lightning strips
        for name, x0, y0 in (("blood00", 256, 128), ("blood01", 320, 128), ("mince00", 384, 128), ("mince01", 416, 128),
                             ("muzzle00", 448, 128), ("wave00", 0, 192), ("flame00", 128, 192), ("thunder00", 128, 208)):
            paste(name, x0, y0)
        if "sphere00" in pics:                     # the game's soft glow: the texture of every light the port draws
            t = pics["sphere00"]
            with open(o("glow.bin"), "wb") as f:
                f.write(b"ASI1" + struct.pack("<2I", t.w, t.h) + bytes(t.rgba))
        with open(o("fx.bin"), "wb") as f:
            f.write(b"ASI1" + struct.pack("<2I", 512, 256) + bytes(sheet))
        print("   effect pictures -> fx.bin")
        if "nowroading" in pics:                   # the NOW LOADING strip (512 x 64) of the black screens between scenes
            t = pics["nowroading"]
            with open(o("loading.bin"), "wb") as f:
                f.write(b"ASI1" + struct.pack("<2I", t.w, t.h) + bytes(t.rgba))
            print("   nowroading -> loading.bin (%dx%d)" % (t.w, t.h))

    # sound effects: the game's sound id is the slot number in the loaded bank: SE_BANK2.FBC in the stages (se_NNN.wav),
    # SE_BANK3.FBC in the boss rooms (sb_NNN.wav, only where it differs). Music: the program's track table (0x3A0820):
    # BGM02.. for the stages, 09 / 08 / 10 for the boss rooms, JGL03 once a boss is beaten
    snd = os.path.join(os.path.dirname(os.path.abspath(elf)), "DATA", "AS", "SOUND")
    if os.path.exists(os.path.join(snd, "SE_BANK2.FBC")):
        import array
        import shutil
        import wave
        sys.path.insert(0, HERE)
        import fbc_list
        import vag2wav
        seen = {}
        loops = []
        # SE_BANK1 is the menus' bank: only what the stages' bank does not have (slot 79, the start jingle JGL01)
        for bank, prefix in (("SE_BANK2.FBC", "se"), ("SE_BANK3.FBC", "sb"), ("SE_BANK1.FBC", "se")):
            n = 0
            for slot, name, blob in fbc_list.parse(open(os.path.join(snd, bank), "rb").read()):
                if blob[:4] != b"VAGp" or seen.get(slot) == blob:
                    continue
                if bank == "SE_BANK1.FBC" and slot in seen:
                    continue
                if prefix == "se":
                    seen[slot] = blob
                # a looping sample (block flag 6 marks the loop's first block, 3 its last): the program lets it go
                # round when the game keeps its handle (se_loops.txt: prefix, slot, first sample of the loop)
                size = struct.unpack_from(">I", blob, 12)[0]
                flags = [blob[q + 1] for q in range(48, min(len(blob), 48 + size) - 15, 16)]
                if 3 in flags and 6 in flags:
                    loops.append("%s %d %d" % (prefix, slot, flags.index(6) * 28))
                rate, _, pcm = vag2wav.decode(blob)
                if slot == 0x2F:
                    # Sound 0x2F (a Purple's bite, a launched Zako, the stage 6 boss's vomit) is not its file in the
                    # running game: the sound chip's area for it holds the file's first 0x400 bytes fifteen times
                    # over, without an end mark, so a voice runs on through the next sound, 0x30 (read in the
                    # chip's memory out of an emulator save state, and heard in a recording of the emulator's
                    # output: 0.56 s of a 37 ms piece repeated, then the 0.67 s of sound 0x30). The port plays
                    # what the game's output is, so the file is made that way.
                    nxt = [b for s2, n2, b in fbc_list.parse(open(os.path.join(snd, bank), "rb").read()) if s2 == 0x30]
                    if nxt:
                        body = blob[48:48 + 0x400] * 15 + nxt[0][48:]
                        rate, _, pcm = vag2wav.decode(blob[:12] + struct.pack(">I", len(body)) + blob[16:48] + body)
                if rate != 48000:               # the port's mixer plays 48 kHz
                    k = rate / 48000.0
                    pcm = array.array("h", (pcm[min(len(pcm) - 1, int(i * k))] for i in range(int(len(pcm) / k))))
                with wave.open(o("%s_%03d.wav" % (prefix, slot)), "wb") as w:
                    w.setnchannels(1)
                    w.setsampwidth(2)
                    w.setframerate(48000)
                    w.writeframes(pcm.tobytes())
                n += 1
            print("   %d sound effects of %s (%s_NNN.wav)" % (n, bank, prefix))
        with open(o("se_loops.txt"), "w", newline="\n") as f:
            f.write("\n".join(loops) + "\n")
        print("   %d looping samples -> se_loops.txt" % len(loops))
        boss_track = (9, 8, 9, 8, 9, 8, 10)[st]
        # BGM14 is the title's music (the program's track table index 0x11, played when the title comes)
        for src, dst in (("BGM%02d.WAV" % (st + 2), "bgm%02d.wav" % (st + 2)), ("BGM%02d.WAV" % boss_track, "bgm%02d.wav" % boss_track),
                         ("JGL03.WAV", "jgl03.wav"), ("JGL02.WAV", "jgl02.wav"), ("JGL07.WAV", "jgl07.wav"),
                         ("BGM11.WAV", "bgm11.wav"), ("BGM14.WAV", "bgm14.wav"), ("BGM01.WAV", "bgm01.wav")) + ((("BGM12.WAV", "bgm12.wav"), ("BGM13.WAV", "bgm13.wav"), ("BGM15.WAV", "bgm15.wav")) if st == 6 else ()):
            p = os.path.join(snd, "BGM", "ST", src)
            if os.path.exists(p) and not os.path.exists(o(dst)):
                shutil.copyfile(p, o(dst))
                print("   %s -> %s" % (src, dst))
        for old in ("stage.wav", "boss.wav", "clear.wav"):
            if os.path.exists(o(old)):
                os.remove(o(old))
    else:
        print("!! no sound: SE_BANK2.FBC not found in " + snd)
    return 0


if __name__ == "__main__":
    sys.exit(main())
