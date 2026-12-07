# mappings: the cheats and gamepad maps of the hybrid ports

Two generators that run on the PC and write a spreadsheet next to themselves. They hold their data in
tables inside the script; nothing is installed on the MiSTer (no `files.txt`, so the Downloader database
leaves this folder alone).

| Script | Output | What it holds |
|---|---|---|
| `Cheats_Mapping.py` | `Cheats_Mapping.xlsx` | Every hybrid core's OSD Cheats page (from the cores' CONF_STR), what each entry does in each game, the games' own cheat codes, and the decisions taken. |
| `Gamepad_Mapping.py` | `Gamepad_Mapping.xlsx` | The button map of every hybrid game, the OSD "Define Buttons" order of each core, and the proposed consistent layout across games. |

Run with `py -3.14 <script> <output.xlsx>` (openpyxl). Moved here from the root of the
[MiSTer Boomer Shooter Collection](../../../../README.md) on 2026-11-30.

This project was developed with the assistance of AI.
