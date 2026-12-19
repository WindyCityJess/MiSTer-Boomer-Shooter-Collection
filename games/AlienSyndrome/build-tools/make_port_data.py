#!/usr/bin/env python3
"""Makes every data file of the Pinedra port from the unpacked game data.

  make_port_data.py <unpacked folder> <AS.ELF> <out folder> [stage, default 0]

<unpacked folder> is the output of fbc_list.py -s -x (data/unpacked). The out folder is what goes next to the
program on the MiSTer: the stage (picture, collision, tables), both players, the weapons, doors, items, prisoners,
enemies and sounds. Runs the other tools of this folder.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def run(tool, *args):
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

    run("rw2bench.py", o("stage%02d.bin" % st), mapfile)
    run("rwcoll.py", o("coll%02d.bin" % st), os.path.join(M, "as_map%02dcoli.rp2" % st), os.path.join(M, "as_map%02dcoli2.rp2" % st))
    run("stagetab.py", elf, st, o("stage%02d.txt" % st), os.path.join(S, "Path.fbc"))
    for n in (1, 2):
        d = os.path.join(P, "p%d.fbc" % n)
        run("rwchar.py", "pack", o("p%d.bin" % n), os.path.join(d, "Model.fbc", "Player%02d.dff" % n),
            os.path.join(d, "Model.fbc", "p%d_tex.rp2" % n), os.path.join(d, "Anm.fbc"), os.path.join(d, "BlendAnm.fbc"))
    for n in range(7):
        w = os.path.join(P, "wepon%d.fbc" % n, "Model.fbc", "wep_%02d.rp2" % n)
        run("rwchar.py", "pack", o("wep%d.bin" % n), w, w, w)
    for n in (1, 2):                                                         # door type 0 and 1
        d = os.path.join(S, "Door.fbc", "as_map%02d_d%d.rp2" % (st, n))
        if os.path.exists(d):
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

    # the stage's regular enemies (stage 0: the slimes; docs/logic_enemies_stage0.md)
    if st == 0:
        z = os.path.join(U, "ZAKOST00.FBC")
        tex = os.path.join(z, "zako00Tex.rp2")
        for n, name in enumerate(("enm00A", "enm00B", "enm00C")):
            run("rwchar.py", "pack", o("enm%d.bin" % n), os.path.join(z, "zako00.fbc", "Model.fbc", name + ".dff"), tex,
                os.path.join(z, "zako00.fbc", "Anm.fbc"))
        run("rwchar.py", "pack", o("ball.bin"), os.path.join(z, "zako00tama.fbc", "Model.fbc", "enm00_tama.dff"), tex,
            os.path.join(z, "zako00tama.fbc", "Anm.fbc"))

    # sound effects: the game's sound id is the slot number in the stage bank SE_BANK2.FBC; music: BGM02.. are the
    # stages' tracks in the program's table (0x3A0820), JGL02 is taken for the stage clear jingle
    snd = os.path.join(os.path.dirname(os.path.abspath(elf)), "DATA", "AS", "SOUND")
    bank = os.path.join(snd, "SE_BANK2.FBC")
    if os.path.exists(bank):
        import array
        import shutil
        import wave
        sys.path.insert(0, HERE)
        import fbc_list
        import vag2wav
        n = 0
        for slot, name, blob in fbc_list.parse(open(bank, "rb").read()):
            if blob[:4] != b"VAGp":
                continue
            rate, _, pcm = vag2wav.decode(blob)
            if rate != 48000:                   # the port's mixer plays 48 kHz
                k = rate / 48000.0
                pcm = array.array("h", (pcm[min(len(pcm) - 1, int(i * k))] for i in range(int(len(pcm) / k))))
            with wave.open(o("se_%03d.wav" % slot), "wb") as w:
                w.setnchannels(1)
                w.setsampwidth(2)
                w.setframerate(48000)
                w.writeframes(pcm.tobytes())
            n += 1
        print("   %d sound effects (se_NNN.wav)" % n)
        for src, dst in (("BGM%02d.WAV" % (st + 2), "stage.wav"), ("JGL02.WAV", "clear.wav")):
            p = os.path.join(snd, "BGM", "ST", src)
            if os.path.exists(p):
                shutil.copyfile(p, o(dst))
                print("   %s -> %s" % (src, dst))
    else:
        print("!! no sound: %s not found" % bank)
    return 0


if __name__ == "__main__":
    sys.exit(main())
