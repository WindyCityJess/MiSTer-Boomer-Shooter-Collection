"""Parse the SS1 inventory dump into per-system game title lists (owned.json)."""
import json, os, re, sys
from collections import defaultdict

HERE = os.path.dirname(os.path.abspath(__file__))
lines = open(os.path.join(HERE, "data", "inventory.txt"), encoding="utf-8", errors="replace").read().splitlines()

GAME_EXT = {
    "NES": {".nes", ".zip", ".fds", ".7z"},
    "SNES": {".sfc", ".smc", ".zip", ".7z"},
    "MegaDrive": {".md", ".gen", ".bin", ".zip", ".7z", ".smd"},
    "SMS": {".sms", ".gg", ".zip"},
    "GAMEBOY": {".gb", ".gbc", ".zip"},
    "SGB": {".gb", ".gbc"},
    "GBA": {".gba", ".zip"},
    "N64": {".z64", ".n64", ".v64", ".zip"},
    "PSX": {".chd", ".cue", ".m3u", ".pbp"},
    "Saturn": {".chd", ".cue", ".m3u"},
    "Dreamcast": {".gdi", ".chd", ".cdi", ".cue"},
    "MegaCD": {".chd", ".cue"},
    "S32X": {".32x", ".zip"},
    "TGFX16": {".pce", ".sgx", ".zip"},
    "TGFX16-CD": {".chd", ".cue", ".zip"},
    "NEOGEO": {".zip", ".neo"},
    "NeoGeo-CD": {".chd", ".cue"},
    "Jaguar": {".j64", ".rom", ".jag", ".cof", ".abs", ".zip", ".cue", ".cdi"},
    "VECTREX": {".vec", ".bin", ".zip"},
    "C64": {".zip", ".d64", ".t64", ".crt", ".prg", ".tap", ".g64"},
    "Amiga": {".lha", ".adf", ".hdf", ".zip"},
    "AO486": {".vhd", ".chd", ".img"},
}
SKIP_DIRS = {"media", "borders", "palettes", "bios", "cheats", "saves", "savestates", "drv", "boot"}

owned = defaultdict(set)
section = "files"
for ln in lines:
    if ln.startswith("##"):
        section = ln[2:].strip().lower()
        continue
    if section == "files":
        if not ln.startswith("./"):
            continue
        parts = ln[2:].split("/")
        system = parts[0]
        if system not in GAME_EXT or len(parts) < 2:
            continue
        if any(p.lower() in SKIP_DIRS for p in parts[1:-1]):
            continue
        name, ext = os.path.splitext(parts[-1])
        if ext.lower() not in GAME_EXT[system]:
            continue
        if name.startswith("._") or name.lower().startswith("mister-boot") or "240ptest" in name.lower():
            continue
        # disc games stored in a folder per game: use the folder name
        if system in {"Dreamcast", "Jaguar", "AO486"} and len(parts) >= 3:
            name = parts[1] if system != "AO486" else parts[-2]
        owned[system].add(name)
    elif section == "dnk":
        owned["PC ports (dnk)"].add(ln.strip())
    elif section == "arcade":
        owned["Arcade"].add(ln.strip()[:-4])
    elif section == "other":
        path = ln.strip()
        base = os.path.splitext(os.path.basename(path))[0]
        if path.startswith("_Other/dnk-"):
            owned["PC ports (dnk)"].add(base[4:])
        elif path.startswith("_DOS Games/") or path.startswith("_Win 3.1 Games/"):
            owned["AO486"].add(base)
        elif path.startswith("_Games/_Neo Geo MVS"):
            owned["NEOGEO titles"].add(base)

out = {k: sorted(v) for k, v in sorted(owned.items())}
json.dump(out, open(os.path.join(HERE, "data", "owned.json"), "w", encoding="utf-8"), indent=1, ensure_ascii=False)
for k, v in out.items():
    print(f"{k:18} {len(v):6}  e.g. {v[:3]}")
