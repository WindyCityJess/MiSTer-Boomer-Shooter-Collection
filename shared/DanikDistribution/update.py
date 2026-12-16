#!/usr/bin/env python3
"""Refresh ItsDanik's cores, menu entries and set folders from a fresh clone of dnk_Distribution_MiSTer.

    python shared/DanikDistribution/update.py [--ref <commit|branch>] [--dry-run]

Every run clones the distribution again (shallow) into a temporary folder and copies its files to their
places in this repository (manifest.txt records which file came from which place, and its hash):

  - a file that is new, or that still matches what the last update put there, is replaced by Danik's;
  - a file that was changed here since (a local rebuild, such as the ECWolf or The Force Engine program)
    is kept and reported;
  - a file Danik dropped is removed, unless it was changed here;
  - a file listed in replaced.txt (a local build took its place under another name, such as a core with a newer
    date) is never copied back; a newer Danik file for the same core is reported, so the local one can be checked.

Left out on purpose: ScummVM. The MIDI Player is refreshed locally (games/MIDIPlayer is git-ignored).
Afterwards review `git status` and commit; the commit message should name the new upstream commit.
"""
import argparse, hashlib, os, shutil, subprocess, sys, tempfile

URL = "https://github.com/ItsDanik/dnk_Distribution_MiSTer"
HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.abspath(os.path.join(HERE, "..", ".."))
MANIFEST = os.path.join(HERE, "manifest.txt")
REPLACED_FILE = os.path.join(HERE, "replaced.txt")   # Danik's files a local build replaced under another name
SKIP_ENGINES = {"ScummVM"}

# Danik's engine -> the game folder that holds its set (games/dnk/<Engine>) and core (_Other/dnk)
SETS = {"ChocolateQuake": "games/Quake", "CrispyDoom": "games/Doom", "DXXRebirth": "games/Descent",
        "Dethrace": "games/Carmageddon", "ECWolf": "games/Wolf3D", "EDuke32": "games/DukeNukem3D",
        "MIDIPlayer": "games/MIDIPlayer", "NBloodD": "games/Blood", "OpenMotoRacer": "games/MotoRacer",
        "OpenScreamer": "games/Screamer", "ReNFS": "games/NeedForSpeed", "TheForceEngine": "games/DarkForces",
        "Xash3D": "games/HalfLife", "YQuake2": "games/Quake2", "jfSW": "games/ShadowWarrior"}
CORES = dict(SETS, EDuke32="shared/EDuke32")
# a menu entry's name -> its game folder (first match wins)
MGL = [("Quake II", "games/Quake2"), ("Q2 ", "games/Quake2"), ("Quake", "games/Quake"),
       ("Doom", "games/Doom"), ("Heretic", "games/Doom"), ("Hexen", "games/Doom"), ("Strife", "games/Doom"),
       ("Descent", "games/Descent"), ("Carmageddon", "games/Carmageddon"), ("Wolfenstein", "games/Wolf3D"),
       ("SoD ", "games/Wolf3D"), ("Spear", "games/Wolf3D"), ("DN3D", "games/DukeNukem3D"),
       ("Duke Nukem", "games/DukeNukem3D"), ("MIDI", "games/MIDIPlayer"), ("Blood", "games/Blood"),
       ("Redneck", "games/RedneckRampage"), ("PowerSlave", "games/PowerSlave"), ("Moto", "games/MotoRacer"),
       ("Screamer", "games/Screamer"), ("Need for Speed", "games/NeedForSpeed"), ("Dark Forces", "games/DarkForces"),
       ("Half-Life", "games/HalfLife"), ("HL ", "games/HalfLife"), ("SW ", "games/ShadowWarrior"),
       ("Shadow Warrior", "games/ShadowWarrior"), ("ScummVM", None)]


def replaced():
    """Danik's path -> the local file that replaced it (replaced.txt)"""
    out = {}
    if os.path.exists(REPLACED_FILE):
        for line in open(REPLACED_FILE, encoding="utf-8"):
            if line.startswith("#") or not line.strip():
                continue
            parts = line.split()
            out[parts[0]] = parts[1]
    return out


def core_engine(rel):
    """the engine of a core path (.../dnk-<Engine>_<date>.rbf), else None"""
    f = rel.rsplit("/", 1)[-1]
    return f[4:].rsplit("_", 1)[0] if f.startswith("dnk-") and f.endswith(".rbf") else None


def sha1(path):
    h = hashlib.sha1()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def plan(clone):
    """(source in the clone, destination relative to the repository) for every file to mirror"""
    files = os.path.join(clone, "files")
    out = []
    for eng in sorted(os.listdir(os.path.join(files, "games", "dnk"))):
        base = os.path.join(files, "games", "dnk", eng)
        if not os.path.isdir(base) or eng in SKIP_ENGINES or eng == "SoundFonts":
            continue
        if eng not in SETS:
            print(f"NEW ENGINE {eng}: add it to SETS/CORES/MGL in update.py to mirror it", file=sys.stderr)
            continue
        for root, _, fs in os.walk(base):
            for f in fs:
                src = os.path.join(root, f)
                out.append((src, f"{SETS[eng]}/games/dnk/{eng}/" + os.path.relpath(src, base).replace(os.sep, "/")))
    for f in sorted(os.listdir(os.path.join(files, "_Other", "dnk"))):
        eng = f[4:].rsplit("_", 1)[0]          # dnk-<Engine>_<date>.rbf
        if eng in CORES and eng not in SKIP_ENGINES:
            out.append((os.path.join(files, "_Other", "dnk", f), f"{CORES[eng]}/_Other/dnk/{f}"))
    for f in sorted(os.listdir(os.path.join(files, "_Other"))):
        if not f.endswith(".mgl"):
            continue
        dest = next((d for k, d in MGL if k in f), "?")
        if dest == "?":
            print(f"NEW MENU ENTRY {f}: add it to MGL in update.py", file=sys.stderr)
        elif dest:
            out.append((os.path.join(files, "_Other", f), f"{dest}/_Other/{f}"))
    for root, _, fs in os.walk(os.path.join(files, "Scripts")):
        for f in fs:
            src = os.path.join(root, f)
            out.append((src, "shared/DanikDistribution/" + os.path.relpath(src, files).replace(os.sep, "/")))
    for rel in ("games/dnk/danik_hybrid_cores.sh",):
        if os.path.exists(os.path.join(files, rel)):
            out.append((os.path.join(files, rel), "shared/DanikDistribution/" + rel))
    sf = os.path.join(files, "games", "dnk", "SoundFonts")
    for f in sorted(os.listdir(sf)) if os.path.isdir(sf) else []:
        out.append((os.path.join(sf, f), "shared/DanikDistribution/games/dnk/SoundFonts/" + f))
    for f in ("ports.txt", "shared.txt"):
        if os.path.exists(os.path.join(clone, f)):
            out.append((os.path.join(clone, f), "shared/DanikDistribution/" + f))
    out.append((os.path.join(clone, "README.md"), "shared/DanikDistribution/README.upstream.md"))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--ref", help="a commit or branch of the distribution (default: its default branch)")
    ap.add_argument("--dry-run", action="store_true", help="report what would change, change nothing")
    a = ap.parse_args()

    old = {}
    if os.path.exists(MANIFEST):
        for line in open(MANIFEST, encoding="utf-8"):
            if line.startswith("#") or not line.strip():
                continue
            h, p = line.rstrip("\n").split("  ", 1)
            old[p] = h

    with tempfile.TemporaryDirectory() as tmp:
        clone = os.path.join(tmp, "dnk")
        cmd = ["git", "clone", "-q", "--depth", "1"] + (["--branch", a.ref] if a.ref and not all(c in "0123456789abcdef" for c in a.ref) else []) + [URL, clone]
        subprocess.run(cmd, check=True)
        if a.ref and all(c in "0123456789abcdef" for c in a.ref):
            subprocess.run(["git", "-C", clone, "fetch", "-q", "--depth", "1", "origin", a.ref], check=True)
            subprocess.run(["git", "-C", clone, "checkout", "-q", a.ref], check=True)
        commit = subprocess.run(["git", "-C", clone, "rev-parse", "HEAD"], capture_output=True, text=True, check=True).stdout.strip()

        new, kept, changed, added = {}, [], 0, 0
        repl = replaced()
        repl_engines = {core_engine(r): local for r, local in repl.items() if core_engine(r)}
        skipped, newer = [], []
        for src, rel in plan(clone):
            if rel in repl:
                skipped.append(rel)              # a local build took its place: never copied back
                continue
            eng = core_engine(rel)
            if eng in repl_engines and rel != repl_engines[eng] and not os.path.exists(os.path.join(REPO, rel)):
                newer.append((rel, repl_engines[eng]))
            h = sha1(src)
            new[rel] = h
            dst = os.path.join(REPO, rel)
            if os.path.exists(dst):
                cur = sha1(dst)
                if cur == h:
                    continue
                if rel in old and cur != old[rel]:
                    kept.append(rel)             # changed here since the last update: a local build
                    new[rel] = old[rel]
                    continue
                if rel not in old and rel not in kept:
                    kept.append(rel)             # was here before the mirror: not Danik's
                    new.pop(rel)
                    continue
                changed += 1
            else:
                added += 1
            if not a.dry_run:
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                shutil.copy2(src, dst)
        removed = []
        for rel, h in old.items():
            if rel in new:
                continue
            if rel in repl:                      # Danik's copy of a replaced file: gone, if unchanged
                dst = os.path.join(REPO, rel)
                if os.path.exists(dst) and sha1(dst) == h:
                    removed.append(rel)
                    if not a.dry_run:
                        os.remove(dst)
                continue
            dst = os.path.join(REPO, rel)
            if os.path.exists(dst) and sha1(dst) == h:
                removed.append(rel)
                if not a.dry_run:
                    os.remove(dst)

    print(f"upstream {commit}: {added} new, {changed} updated, {len(removed)} removed, {len(kept)} kept as they are here")
    for r in kept:
        print("  kept (changed here):", r)
    for r in removed:
        print("  removed (dropped upstream, or replaced here):", r)
    for r in skipped:
        print("  not copied (replaced here, replaced.txt):", r)
    for r, local in newer:
        print(f"  CHECK: Danik has a new core {r}; the local replacement is {local} (replaced.txt). "
              "Both are now in the folder: keep one")
    if not a.dry_run:
        with open(MANIFEST, "w", encoding="utf-8", newline="\n") as f:
            f.write(f"# ItsDanik's dnk_Distribution_MiSTer, mirrored by update.py\n# commit {commit}\n")
            for rel in sorted(new):
                f.write(f"{new[rel]}  {rel}\n")
        print("manifest written; review `git status` and commit")


if __name__ == "__main__":
    main()
