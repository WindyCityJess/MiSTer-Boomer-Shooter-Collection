#!/usr/bin/env python3
"""qol_sheet.py: the QOL.txt status of every non-Pinedra game, as tools/qol/QOL_Status.xlsx.

The workbook is the record: sheet Details holds one row per game and item (status, evidence, effort), sheet Tests
the screenshot / gamepad checks on the SS1, sheet Matrix is drawn from Details (games down, items across, colored).

  qol_sheet.py build CSV...                          a new workbook from audit CSVs (game,item,status,evidence,effort)
  qol_sheet.py set GAME ITEM STATUS EVIDENCE [EFFORT]  change one cell (GAME: the name in column A, or its start)
  qol_sheet.py test GAME RESULT NOTE [SHOT]           add a test row (RESULT: Pass / Fail / Partial)
  qol_sheet.py matrix                                 redraw the Matrix sheet

Status: Yes, Partial, No, NA. Effort (for Partial and No): S (an hour), M (a day), L (more), NF (not feasible).
MiSTer_Tools, WindyCityJess 2026-12-14. Developed with the assistance of AI."""
import csv, datetime, os, sys
from openpyxl import Workbook, load_workbook
from openpyxl.styles import Alignment, Font, PatternFill
from openpyxl.utils import get_column_letter

HERE = os.path.dirname(os.path.abspath(__file__))
BOOK = os.path.join(HERE, 'QOL_Status.xlsx')

ITEMS = [  # QOL.txt, in its order (C12, C13 were added to it 2026-12-14)
    ('C1', 'Full button remapping (pad + keyboard)'), ('C2', 'Twin-stick layout'), ('C3', 'Dedicated strafing'),
    ('C4', 'View centering (R3)'), ('C5', 'Free look + auto-aim / aim assist'),
    ('C6', 'Inversion, per-axis sensitivity, deadzones'), ('C7', 'Toggle/hold, auto-run (L3)'),
    ('C8', 'Rumble for hits / recoil'), ('C12', 'Rumble strength in the OSD'),
    ('C9', 'Weapon wheel, next/prev, last weapon'), ('C10', 'Target lock-on'), ('C11', 'Input buffering / coyote time'),
    ('C13', 'L/R stick sensitivity 25-300% in the OSD'),
    ('S1', 'Quick save / load (L4 / R4)'), ('S2', 'Autosaves / checkpoints'), ('S3', 'Save slots with thumbnail + time'),
    ('S4', 'Save states & rewind'), ('S5', 'Instant restart'), ('S6', 'Level select'), ('S7', 'Point-of-no-return warnings'),
    ('D9', 'Auto-skip company logos (story intros kept)'),   # QOL.txt 2026-12-16, first in Display
    ('D1', 'Defaults: Full Screen + HQ2x'), ('D2', 'Launcher screenshot thumbnail'), ('D3', 'Full-color logo at start'),
    ('D4', 'Widescreen + FOV slider'), ('D5', 'Uncapped / interpolated frame rate'), ('D6', 'Custom HUD & crosshair'),
    ('D7', 'Motion comfort toggles'), ('D8', 'Brightness / gamma / retro filters'),
    ('N1', 'Automap with markers'), ('N2', 'Fast travel / loop-back'), ('N3', 'Objectives / mission log'),
    ('N4', 'Damage direction indicators'), ('N5', 'End-of-level stats'), ('N6', 'Subtitles & message history'),
    ('I1', 'Auto-open doors / auto-use keys'), ('I2', 'Auto-pickup / area loot'),
    ('P1', 'Skippable cutscenes & logos'), ('P2', 'Pause anywhere'), ('P3', 'Fast-forward / turbo'),
    ('P4', 'Mid-game difficulty switch'), ('A1', 'OSD cheat menu'), ('U1', 'Separate audio sliders'),
    ('U2', 'Persistent per-game settings')]
FILL = {'Yes': 'C6EFCE', 'Partial': 'FFEB9C', 'No': 'FFC7CE', 'NA': 'E7E6E6'}
DETAIL_HEAD = ['Game', 'Item', 'Status', 'Evidence', 'Effort', 'Updated']
TEST_HEAD = ['Date', 'Game', 'Result', 'Note', 'Screenshot']

def today():
    return datetime.date.today().isoformat()

def details(wb):
    ws = wb['Details']
    return ws, [list(r) for r in ws.iter_rows(min_row=2, values_only=True) if r[0]]

def build(paths):
    wb = Workbook(); wb.remove(wb.active)
    ws = wb.create_sheet('Matrix'); ws = wb.create_sheet('Details'); ws.append(DETAIL_HEAD)
    for path in paths:
        for r in csv.DictReader(open(path, encoding='utf-8', newline='')):
            ws.append([r['game'].strip(), r['item'].strip(), r['status'].strip(), r.get('evidence', '').strip(),
                       (r.get('effort') or '').strip(), today()])
    items = wb.create_sheet('Items'); items.append(['Item', 'QOL.txt'])
    for i in ITEMS:
        items.append(list(i))
    tests = wb.create_sheet('Tests'); tests.append(TEST_HEAD)
    style(wb); matrix(wb); wb.save(BOOK); print('wrote', BOOK)

def style(wb):
    for name, widths in (('Details', [34, 6, 9, 90, 7, 11]), ('Items', [6, 60]), ('Tests', [11, 34, 9, 90, 40])):
        ws = wb[name]
        for i, w in enumerate(widths, 1):
            ws.column_dimensions[get_column_letter(i)].width = w
        for c in ws[1]:
            c.font = Font(bold=True)
        ws.freeze_panes = 'A2'
    ws = wb['Details']
    for row in ws.iter_rows(min_row=2):
        if row[2].value in FILL:
            row[2].fill = PatternFill('solid', fgColor=FILL[row[2].value])

def matrix(wb):
    _, rows = details(wb)
    games = []
    for r in rows:
        if r[0] not in games:
            games.append(r[0])
    cell = {(r[0], r[1]): r for r in rows}
    if 'Matrix' in wb.sheetnames:
        del wb['Matrix']
    ws = wb.create_sheet('Matrix', 0)
    ws.append(['Game'] + [i for i, _ in ITEMS] + ['Yes', 'Partial', 'No', 'NA', 'Done %'])
    ws.append(['(see Items for the wording)'] + [t for _, t in ITEMS])
    for g in sorted(games, key=str.lower):
        line, counts = [g], {'Yes': 0, 'Partial': 0, 'No': 0, 'NA': 0}
        for i, _ in ITEMS:
            r = cell.get((g, i)); s = r[2] if r else ''
            line.append(s)
            if s in counts:
                counts[s] += 1
        applicable = counts['Yes'] + counts['Partial'] + counts['No']
        line += [counts['Yes'], counts['Partial'], counts['No'], counts['NA'],
                 round(100 * (counts['Yes'] + .5 * counts['Partial']) / applicable) if applicable else '']
        ws.append(line)
    for row in ws.iter_rows(min_row=3):
        for c in row[1:len(ITEMS) + 1]:
            if c.value in FILL:
                c.fill = PatternFill('solid', fgColor=FILL[c.value])
            c.alignment = Alignment(horizontal='center')
            r = cell.get((row[0].value, ws.cell(1, c.column).value))
            if r and r[3]:
                from openpyxl.comments import Comment
                c.comment = Comment((r[3] + ('  [effort ' + r[4] + ']' if r[4] else ''))[:500], 'qol_sheet')
    ws.column_dimensions['A'].width = 40
    for i in range(2, len(ITEMS) + 7):
        ws.column_dimensions[get_column_letter(i)].width = 8
    for c in ws[2]:
        c.alignment = Alignment(text_rotation=90, vertical='bottom'); c.font = Font(size=8)
    ws.row_dimensions[2].height = 170
    for c in ws[1]:
        c.font = Font(bold=True)
    ws.freeze_panes = 'B3'

def find_game(rows, name):
    names = sorted({r[0] for r in rows})
    exact = [n for n in names if n == name]
    hits = exact or [n for n in names if n.lower().startswith(name.lower())]
    if len(hits) != 1:
        sys.exit('qol_sheet: %r matches %s' % (name, hits or 'no game'))
    return hits[0]

def set_cell(game, item, status, evidence, effort=''):
    assert status in FILL, status
    wb = load_workbook(BOOK); ws, rows = details(wb); game = find_game(rows, game) if rows else game
    for row in ws.iter_rows(min_row=2):
        if row[0].value == game and row[1].value == item:
            row[2].value, row[3].value, row[4].value, row[5].value = status, evidence, effort, today()
            break
    else:
        ws.append([game, item, status, evidence, effort, today()])
    style(wb); matrix(wb); wb.save(BOOK); print(game, item, status)

def add_test(game, result, note, shot=''):
    wb = load_workbook(BOOK); _, rows = details(wb); game = find_game(rows, game)
    wb['Tests'].append([today(), game, result, note, shot]); style(wb); wb.save(BOOK); print('test', game, result)

if __name__ == '__main__':
    a = sys.argv[1:]
    if not a:
        sys.exit(__doc__)
    if a[0] == 'build':
        build(a[1:])
    elif a[0] == 'set':
        set_cell(*a[1:])
    elif a[0] == 'test':
        add_test(*a[1:])
    elif a[0] == 'matrix':
        wb = load_workbook(BOOK); matrix(wb); wb.save(BOOK)
    else:
        sys.exit(__doc__)
