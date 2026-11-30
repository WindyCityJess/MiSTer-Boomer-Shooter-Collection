# SS1 game recommendations

This repo compares the games loaded on the SS1 (Super Station One MiSTer) with published best-of lists for each system. It produces one spreadsheet of the recommended games that are missing.

**Output:** `SS1_Game_Recommendations.xlsx`

| Sheet | Contents |
|---|---|
| Summary | Per system: the number of titles on the SS1, the number of best-of titles checked, how many of those are already on the SS1, and coverage |
| Missing | The recommendations to get, ranked within each system, with the lists that recommend each one, notes and source links |
| All Checked | Every best-of title and its status: Have, Check (confirm by hand) or Missing, plus the SS1 file it matched |
| Sources | The best-of lists used |

## Pipeline

1. **Inventory:** `data/inventory.txt` is a file listing taken from the SS1 on 2026-11-25. It covers `/media/fat/games`, the `_Arcade` MRAs, and the `_Other` / `_DOS Games` / `_Games` launchers.
2. **Parse:** `python parse_inv.py` turns the inventory into title lists per system, written to `data/owned.json`.
3. **Best-of lists:** `lists/*.json` hold the lists. Each title came from a page that was actually read (Racketboy, Time Extension, Nintendo Life, KLOV, Amiga Power, Lemon64 and others), and the URLs are in each entry.
4. **Build:** `python build.py [out.xlsx]` matches each list against the SS1 titles. Matching ignores region tags, articles, punctuation and Roman numerals, and keeps sequels apart: "Mario Party 2" does not match "Mario Party". The hand-checked rulings are in `OVERRIDES` in `build.py`. The build writes the workbook and `data/matched.json`.

To refresh, re-dump the inventory from the SS1 into `data/inventory.txt`, then run steps 2 and 4.

## Caveats

- The lists come from different outlets, so their ranks aren't comparable across systems, and many lists are unranked.
- The Arcade count is the number of MRA files, which includes regional and revision variants.
- "Another platform's version is on the SS1" in the Note column means the same title exists for a different system. That isn't the same game.
