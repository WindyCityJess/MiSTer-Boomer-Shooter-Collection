"""qol_readme_counts.py: the Yes / Partial / No / NA counts of docs/QOL.md's checklist tables (moved out of README.md 2026-12-16), from tools/qol/QOL_Status.xlsx.

The tables list the items in QOL.txt's order; the spreadsheet numbers them C1.., S1.., with the two later additions
as C12 (rumble strength in the OSD) and C13 (stick sensitivity 25% to 300%); D9 (company logos skipped, Jess
2026-12-16) is the Display table's last row. Each table row's four counts are
rewritten in place; the item names and descriptions are left alone.
  qol_readme_counts.py [--check]   (--check: print the changes only)
MiSTer_Tools, WindyCityJess 2026-12-16. Developed with the assistance of AI."""
import collections, os, re, sys
import openpyxl

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
ORDER = (['C%d' % i for i in range(1, 9)] + ['C12', 'C13', 'C9', 'C10', 'C11'] + ['S%d' % i for i in range(1, 8)] +
         ['D%d' % i for i in range(1, 10)] + ['N%d' % i for i in range(1, 7)] + ['I1', 'I2'] +
         ['P%d' % i for i in range(1, 5)] + ['A1', 'U1', 'U2'])

def counts():
    wb = openpyxl.load_workbook(os.path.join(ROOT, 'tools', 'qol', 'QOL_Status.xlsx'), read_only=True)
    c = collections.defaultdict(collections.Counter)
    for r in wb['Details'].iter_rows(min_row=2, values_only=True):
        if r[0] and r[1]:
            c[str(r[1]).split()[0]][r[2]] += 1
    return c

def main():
    check = '--check' in sys.argv
    c = counts()
    p = os.path.join(ROOT, 'docs', 'QOL.md')
    s = open(p, encoding='utf-8', newline='').read()
    row = re.compile(r'^(\| [^|\n]+ \| [^|\n]+ )\| (\d+) \| (\d+) \| (\d+) \| (\d+) \|(\r?)$', re.M)
    found = list(row.finditer(s))
    assert len(found) == len(ORDER), (len(found), len(ORDER))
    out, last, changed = [], 0, 0
    for m, code in zip(found, ORDER):
        new = [c[code][k] for k in ('Yes', 'Partial', 'No', 'NA')]
        old = [int(m.group(i)) for i in range(2, 6)]
        if new != old:
            changed += 1
            print('%-4s %s: %s -> %s' % (code, m.group(1).split('|')[1].strip(), old, new))
        out.append(s[last:m.start()])
        out.append('%s| %d | %d | %d | %d |%s' % (m.group(1), new[0], new[1], new[2], new[3], m.group(6)))
        last = m.end()
    out.append(s[last:])
    if changed and not check:
        open(p, 'w', encoding='utf-8', newline='').write(''.join(out))
    print('%d rows changed%s' % (changed, ' (check only)' if check else ''))

if __name__ == '__main__':
    main()
