"""Match best-of lists (lists/*.json) against the SS1 inventory (owned.json) and write the workbook."""
import difflib, glob, json, os, re, sys, unicodedata
from openpyxl import Workbook
from openpyxl.styles import Alignment, Font, PatternFill
from openpyxl.utils import get_column_letter
from openpyxl.worksheet.table import Table, TableStyleInfo

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "SS1_Game_Recommendations.xlsx")
owned_raw = json.load(open(os.path.join(HERE, "data", "owned.json"), encoding="utf-8"))

# list key -> (display system, SS1 folder, owned keys to compare against)
SYSTEMS = [
    ("NES", "NES", "games/NES", ["NES"]),
    ("SNES", "Super Nintendo", "games/SNES", ["SNES"]),
    ("GAMEBOY", "Game Boy / Color", "games/GAMEBOY", ["GAMEBOY"]),
    ("GBA", "Game Boy Advance", "games/GBA", ["GBA"]),
    ("N64", "Nintendo 64", "games/N64", ["N64"]),
    ("SMS", "Master System", "games/SMS", ["SMS"]),
    ("MegaDrive", "Genesis / Mega Drive", "games/MegaDrive", ["MegaDrive"]),
    ("MegaCD", "Sega CD", "games/MegaCD", ["MegaCD"]),
    ("S32X", "32X", "games/S32X", ["S32X"]),
    ("Saturn", "Saturn", "games/Saturn", ["Saturn"]),
    ("Dreamcast", "Dreamcast", "games/Dreamcast", ["Dreamcast"]),
    ("PSX", "PlayStation", "games/PSX", ["PSX"]),
    ("TGFX16", "TurboGrafx-16", "games/TGFX16", ["TGFX16"]),
    ("TGFX16-CD", "TurboGrafx-CD", "games/TGFX16-CD", ["TGFX16-CD"]),
    ("NEOGEO", "Neo Geo MVS/AES", "games/NEOGEO", ["NEOGEO titles", "NEOGEO", "Arcade"]),
    ("NeoGeo-CD", "Neo Geo CD", "games/NeoGeo-CD", ["NeoGeo-CD"]),
    ("Jaguar", "Atari Jaguar", "games/Jaguar", ["Jaguar"]),
    ("VECTREX", "Vectrex", "games/VECTREX", ["VECTREX"]),
    ("Arcade", "Arcade", "_Arcade (games/mame)", ["Arcade", "NEOGEO titles"]),
    ("C64", "Commodore 64", "games/C64", ["C64"]),
    ("Amiga", "Amiga", "games/Amiga", ["Amiga"]),
    ("AO486", "DOS (ao486)", "games/AO486", ["AO486", "PC ports (dnk)"]),
    ("PC ports (dnk)", "PC ports (dnk)", "games/dnk + ports", ["PC ports (dnk)"]),
]
# single-game port folders also count for the PC list
EXTRA_PC = ["Quake", "Duke Nukem 3D", "Blood", "Diablo", "Street Fighter III 3rd Strike", "Sonic Mania"]

ROMAN = {"ii": "2", "iii": "3", "iv": "4", "v": "5", "vi": "6", "vii": "7", "viii": "8", "ix": "9", "x": "10"}
STOP = {"the", "a", "an", "of", "and", "edition", "version", "game", "disc", "usa", "europe", "japan", "world", "en"}


def clean_owned(system, name):
    s = name
    if system == "C64":
        s = re.sub(r"_(s\d+|boot)(_[a-z0-9]+)?(?=\[|\(|$)", "", s)
        s = re.sub(r"\[.*?\]|\(.*?\)", " ", s).replace("_", " ")
    elif system == "Amiga":
        s = re.sub(r"_v\d.*$|_AGA.*$|_CD32.*$|_\d+Disk.*$", "", s)
        s = re.sub(r"(?<=[a-z])(?=[A-Z0-9])|(?<=[0-9])(?=[A-Z])", " ", s).replace("_", " ")
    s = re.sub(r"^\d+\.\s+", "", s)                 # "01. Title"
    s = re.sub(r"\s\+\s\d+\.\s", " + ", s)          # "+ 77. Duck Hunt"
    return s


def norm(s):
    s = unicodedata.normalize("NFKD", s).encode("ascii", "ignore").decode()
    s = s.lower()
    s = re.sub(r"\(.*?\)|\[.*?\]", " ", s)
    s = re.sub(r"^(.*), the\b", r"the \1", s)
    s = s.replace("&", " and ").replace("'", "")
    s = re.sub(r"[^a-z0-9]+", " ", s)
    words = [ROMAN.get(w, w) for w in s.split() if w not in ("aga", "cd32", "ecs")]
    n = " ".join(words).strip()
    n = re.sub(r"^(the|sid meiers|tom clancys) ", "", n)
    return n


def keyset(s):
    return {w for w in norm(s).split() if w not in STOP}


def variants(title):
    """the full title plus its main part / subtitle split on ':' ' - ' '~'"""
    out = {title}
    for sep in [":", " - ", "~", "/", "  ", " + "]:
        for part in title.split(sep):
            if len(part.strip()) > 3:
                out.add(part.strip())
    return out


owned_idx = {}
for _, _, _, keys in SYSTEMS:
    for k in keys:
        if k in owned_idx:
            continue
        entries = []
        for raw in owned_raw.get(k, []):
            c = clean_owned(k, raw)
            entries.append((raw, norm(c), keyset(c), {norm(v) for v in variants(c)}))
        owned_idx[k] = entries
owned_idx["PC ports (dnk)"] += [(t, norm(t), keyset(t), {norm(t)}) for t in EXTRA_PC]


def digits(n):
    return set(re.findall(r"\d+", n))


def parts(title):
    for sep in [":", " - ", "~", "  "]:
        if sep in title:
            a, b = title.split(sep, 1)
            return norm(a), norm(b)
    return None, None


def match(system_keys, title):
    tn = norm(title)
    tc = tn.replace(" ", "")
    tks = keyset(title)
    td = digits(tn)
    first, last = parts(title)
    check = None
    best = (0.0, None)
    cands = [c for k in system_keys for c in owned_idx.get(k, [])]
    for raw, on, oks, ovars in cands:  # pass 1: exact title or spacing-only difference
        if tn == on or tc == on.replace(" ", ""):
            return "Have", raw
    for raw, on, oks, ovars in cands:  # pass 2: list title = SS1 main title or subtitle part
        if tn in ovars:
            return "Have", raw
    for raw, on, oks, ovars in cands:
        od = digits(on)
        same_num = od == td
        if same_num and ((tks and tks == oks) or (last and on == last and len(last) > 4)):
            return "Have", raw
        if first and on == first and digits(first) == od and not check:
            check = raw  # SS1 has the main title, list names a subtitled entry (could be a sequel)
        if same_num or not od or not td:
            r = difflib.SequenceMatcher(None, tn, on).ratio()
            if r > best[0]:
                best = (r, raw)
    if check:
        return "Check", check
    if best[0] >= 0.86:
        return "Check", best[1]
    return "Missing", best[1] if best[0] >= 0.6 else ""


OVERRIDES = {  # (list key, title) -> (status, note[, SS1 title])  -- checked by hand 2026-11-25
    ("NES", "Dragon Warrior IV"): ("Missing", "SS1 has Dragon Warrior (I) only"),
    ("NES", "DuckTales 2"): ("Missing", "SS1 has DuckTales (1) only"),
    ("NES", "Gargoyle's Quest II: The Demon Darkness"): ("Have", ""),
    ("NES", "Adventure Island II"): ("Missing", "SS1 has Adventure Island (1) only"),
    ("NES", "Punch-Out!! Featuring Mr. Dream"): ("Have", "SS1 has the Mike Tyson version of the same game", "07. Mike Tyson's Punch-Out!! (Japan, USA)"),
    ("NES", "Tecmo Bowl"): ("Missing", "SS1 has Tecmo Super Bowl (the sequel)"),
    ("GBA", "Dragon Ball Z: The Legacy of Goku II"): ("Have", "in the Legacy of Goku I & II cartridge"),
    ("GBA", "Pokémon FireRed and LeafGreen"): ("Have", "SS1 has FireRed", "06. Pokemon - FireRed Version (USA)"),
    ("GBA", "Pokémon Ruby and Sapphire"): ("Have", "SS1 has Sapphire", "03. Pokemon - Sapphire Version (USA)"),
    ("MegaDrive", "Sonic the Hedgehog 2"): ("Missing", "SS1 has Sonic 1, Sonic 3 and Sonic & Knuckles, not Sonic 2"),
    ("MegaDrive", "Landstalker: The Treasures of King Nole"): ("Have", ""),
    ("MegaDrive", "Mortal Kombat"): ("Missing", "SS1 has Mortal Kombat 3 / Ultimate MK3 only"),
    ("MegaDrive", "Thunder Force IV (Lightening Force)"): ("Have", "US title Lightening Force", "Lightening Force - Quest for the Darkstar (USA) (Sega Ages)"),
    ("MegaDrive", "Battletoads"): ("Missing", "SS1 has Battletoads & Double Dragon only"),
    ("Dreamcast", "Marvel vs. Capcom 2: New Age of Heroes"): ("Have", ""),
    ("Dreamcast", "Capcom vs. SNK 2"): ("Missing", "SS1 has Capcom vs. SNK (1) only"),
    ("Dreamcast", "Crazy Taxi"): ("Have", ""),
    ("Dreamcast", "Garou: Mark of the Wolves"): ("Have", "", "Fatal Fury Mark Of The Wolves"),
    ("PSX", "Crash Bandicoot: Warped"): ("Missing", "SS1 has Crash Bandicoot 1 and 2, not Warped (3)"),
    ("PSX", "Suikoden II"): ("Missing", "SS1 has Suikoden (1) only"),
    ("PSX", "Syphon Filter"): ("Missing", "SS1 has Syphon Filter 2 only"),
    ("PSX", "Einhander"): ("Have", ""),
    ("C64", "Turrican II: The Final Fight"): ("Have", ""),
    ("C64", "Last Ninja 2: Back with a Vengeance"): ("Have", ""),
    ("C64", "Archon: The Light and the Dark"): ("Have", ""),
    ("C64", "Ultima III: Exodus"): ("Have", ""),
    ("C64", "Zak McKracken and the Alien Mindbenders"): ("Have", "", "zak_mckracken_s1[activision_1988](manual)(!)"),
    ("C64", "Wizard of Wor"): ("Missing", "", ""),
    ("Amiga", "Sensible World of Soccer"): ("Have", "SS1 has the 96/97 edition"),
    ("Amiga", "Monkey Island 2: LeChuck's Revenge"): ("Have", ""),
    ("Amiga", "Speedball 2: Brutal Deluxe"): ("Have", ""),
    ("Amiga", "Frontier: Elite II"): ("Have", ""),
    ("Amiga", "Turrican II: The Final Fight"): ("Have", ""),
    ("Amiga", "Xtreme Racing"): ("Have", "SS1 has the later Ultimate Xtreme Racing", "UltimateXTremeRacing_v1.1_AGA_CD"),
    ("Amiga", "Super Tennis Champs"): ("Check", "SS1 has Tennis Champs (the shareware predecessor)", "TennisChamps_v1.0"),
    ("Amiga", "Gravity Power AGA"): ("Missing", "SS1 has Gravity Force, a different game"),
    ("NeoGeo-CD", "Samurai Shodown RPG (Shinsetsu Samurai Spirits: Bushido Retsuden)"): ("Have", "", "Shinsetsu Samurai Spirits - Bushidou Retsuden (Japan)"),
    ("GBA", "Golden Sun"): ("Missing", "SS1 has the sequel, Golden Sun: The Lost Age, only"),
    ("NeoGeo-CD", "Art of Fighting"): ("Missing", "SS1 Neo Geo CD folder has Art of Fighting 3 only"),
    ("PC ports (dnk)", "Half-Life 2"): ("Missing", "SS1 has Half-Life (1) only"),
    ("PC ports (dnk)", "Star Wars: Dark Forces"): ("Have", "", "Dark Forces"),
}


def elsewhere(okeys, title):
    tn = norm(title)
    tc = tn.replace(" ", "")
    for k, entries in owned_idx.items():
        if k in okeys or k == "NEOGEO":
            continue
        for raw, on, oks, ovars in entries:
            if tn == on or tc == on.replace(" ", ""):
                return f"{k}: {raw}"
    return ""


lists = {}
for f in sorted(glob.glob(os.path.join(HERE, "lists", "*.json"))):
    for k, v in json.load(open(f, encoding="utf-8")).items():
        lists.setdefault(k, []).extend(v)

rows = []
for key, disp, folder, okeys in SYSTEMS:
    seen = set()
    for e in lists.get(key, []):
        t = e["title"].strip()
        if norm(t) in seen:
            continue
        seen.add(norm(t))
        status, near = match(okeys, t)
        note = ""
        ov = OVERRIDES.get((key, t))
        if ov:
            status, note = ov[0], ov[1]
            if len(ov) > 2:
                near = ov[2]
        if status == "Missing":
            other = elsewhere(okeys, t)
            if other:
                note = (note + "; " if note else "") + "Another platform's version is on the SS1 - " + other
        if status == "Missing" and key == "Arcade" and (e.get("year") or 0) >= 1994:
            note = note or "No MRA on the SS1; most mid-90s 3D arcade boards have no MiSTer core"
        if status == "Missing" and key == "PC ports (dnk)":
            note = note or "No MiSTer port of this game on the SS1"
        rows.append({
            "system": disp, "folder": folder, "rank": e.get("rank"), "title": t, "year": e.get("year"),
            "region": e.get("region_note", "") or "", "port": e.get("open_source_port", "") or "",
            "sources": ", ".join(e.get("sources", [])), "nsrc": len(e.get("sources", [])),
            "url": (e.get("source_urls") or [""])[0], "status": status, "near": near or "", "note": note,
        })

json.dump(rows, open(os.path.join(HERE, "data", "matched.json"), "w", encoding="utf-8"), indent=1, ensure_ascii=False)

# ---------------- workbook ----------------
FONT = "Arial"
hdr_font = Font(name=FONT, bold=True, color="FFFFFF")
hdr_fill = PatternFill("solid", fgColor="1F3864")
body = Font(name=FONT, size=10)
link = Font(name=FONT, size=10, color="0563C1", underline="single")
fills = {"Have": PatternFill("solid", fgColor="E2EFDA"), "Check": PatternFill("solid", fgColor="FFF2CC"),
         "Missing": PatternFill("solid", fgColor="FCE4D6")}

wb = Workbook()


def table_sheet(ws, headers, data, widths, name):
    ws.append(headers)
    for c in ws[1]:
        c.font, c.fill = hdr_font, hdr_fill
        c.alignment = Alignment(vertical="center", wrap_text=True)
    for r in data:
        ws.append(r)
    for row in ws.iter_rows(min_row=2):
        for c in row:
            c.font = body
            c.alignment = Alignment(vertical="top", wrap_text=False)
    for i, w in enumerate(widths, 1):
        ws.column_dimensions[get_column_letter(i)].width = w
    ws.freeze_panes = "A2"
    if data:
        ref = f"A1:{get_column_letter(len(headers))}{len(data) + 1}"
        t = Table(displayName=name, ref=ref)
        t.tableStyleInfo = TableStyleInfo(name="TableStyleLight9", showRowStripes=True)
        ws.add_table(t)


def rank_key(r):
    return (r["rank"] is None, r["rank"] or 0, -r["nsrc"])


# Missing (the deliverable)
ws = wb.active
ws.title = "Missing"
miss = [r for r in rows if r["status"] in ("Missing", "Check")]
order = {d: i for i, (_, d, _, _) in enumerate(SYSTEMS)}
miss.sort(key=lambda r: (order[r["system"]], r["status"] == "Check", rank_key(r)))
hdr = ["System", "SS1 folder", "List rank", "Game", "Year", "Region note", "Open-source port", "Recommended by",
       "# lists", "Status", "Closest title on SS1", "Note", "Source link"]
data = [[r["system"], r["folder"], r["rank"], r["title"], r["year"], r["region"], r["port"], r["sources"],
         r["nsrc"], "Missing" if r["status"] == "Missing" else "Check (maybe have)", r["near"], r["note"], r["url"]] for r in miss]
table_sheet(ws, hdr, data, [20, 20, 9, 42, 7, 30, 20, 34, 8, 18, 44, 50, 40], "MissingGames")
for i, r in enumerate(miss, start=2):
    ws.cell(i, 10).fill = fills[r["status"]]
    u = ws.cell(i, 13)
    if r["url"]:
        u.hyperlink, u.font = r["url"], link

# All list games
ws2 = wb.create_sheet("All Checked")
allr = sorted(rows, key=lambda r: (order[r["system"]], rank_key(r)))
data2 = [[r["system"], r["rank"], r["title"], r["year"], r["sources"], r["status"], r["near"], r["note"]] for r in allr]
table_sheet(ws2, ["System", "List rank", "Game", "Year", "Recommended by", "Status", "Matched / closest SS1 title", "Note"],
            data2, [20, 9, 42, 7, 34, 10, 60, 50], "AllChecked")
for i, r in enumerate(allr, start=2):
    ws2.cell(i, 6).fill = fills[r["status"]]

# Summary with formulas over All Checked
ws0 = wb.create_sheet("Summary", 0)
ws0["A1"] = "SS1 game recommendations: best-of lists vs. games loaded on the SS1"
ws0["A1"].font = Font(name=FONT, bold=True, size=14)
ws0["A2"] = ("Inventory read from /media/fat/games (plus _Arcade MRAs, _DOS Games, dnk launchers) on 2026-11-25. "
             "Status: Have = matched a title on the SS1; Check = close title found, confirm by hand; Missing = not found.")
ws0["A2"].font = Font(name=FONT, size=10, italic=True)
ws0.append([])
heads = ["System", "SS1 folder", "Titles on SS1", "Best-of titles checked", "Have", "Check", "Missing", "Coverage"]
ws0.append(heads)
for c in ws0[4]:
    c.font, c.fill = hdr_font, hdr_fill
for key, disp, folder, okeys in SYSTEMS:
    n_owned = len(owned_raw.get(okeys[0], [])) if key != "PC ports (dnk)" else len(owned_idx[key])
    r = ws0.max_row + 1
    ws0.append([disp, folder, n_owned,
                f"=COUNTIFS('All Checked'!$A:$A,$A{r})",
                f"=COUNTIFS('All Checked'!$A:$A,$A{r},'All Checked'!$F:$F,\"Have\")",
                f"=COUNTIFS('All Checked'!$A:$A,$A{r},'All Checked'!$F:$F,\"Check\")",
                f"=COUNTIFS('All Checked'!$A:$A,$A{r},'All Checked'!$F:$F,\"Missing\")",
                f"=IF(D{r}=0,\"\",E{r}/D{r})"])
last = ws0.max_row
ws0.append(["Total", "", f"=SUM(C5:C{last})", f"=SUM(D5:D{last})", f"=SUM(E5:E{last})", f"=SUM(F5:F{last})",
            f"=SUM(G5:G{last})", f"=IF(D{last+1}=0,\"\",E{last+1}/D{last+1})"])
for row in ws0.iter_rows(min_row=5, max_row=last + 1):
    for c in row:
        c.font = body
    row[7].number_format = "0%"
for c in ws0[last + 1]:
    c.font = Font(name=FONT, size=10, bold=True)
for col, w in zip("ABCDEFGH", [22, 22, 13, 13, 8, 8, 9, 10]):
    ws0.column_dimensions[col].width = w
ws0.freeze_panes = "A5"

# Sources
ws3 = wb.create_sheet("Sources")
src = {}
for key, disp, _, _ in SYSTEMS:
    for e in lists.get(key, []):
        for n, u in zip(e.get("sources", []), e.get("source_urls", [])):
            src.setdefault((disp, n), u)
table_sheet(ws3, ["System", "List", "URL"], [[d, n, u] for (d, n), u in src.items()], [22, 40, 80], "Sources")
for i in range(2, ws3.max_row + 1):
    c = ws3.cell(i, 3)
    if c.value:
        c.hyperlink, c.font = c.value, link

wb.save(OUT)
from collections import Counter
print(OUT)
for key, disp, _, _ in SYSTEMS:
    c = Counter(r["status"] for r in rows if r["system"] == disp)
    print(f"{disp:22} have={c['Have']:3} check={c['Check']:3} missing={c['Missing']:3}")
