"""Fate on the MiSTer: the demo's data tables, from Fate-RE's NASM data files to C byte blobs
with the same layout (the port reads them through packed structs). Handles db/dw/dd lists,
`times`, `%rep`, `%macro` with parameters, labels (exported as offsets) and `equ` constants.
usage: fdata.py <out dir> <asm file>...   writes fdata_<name>.c and fdata.h
(WindyCityJess, written with AI assistance)"""
import os, re, struct, sys

class Asm:
    def __init__(self):
        self.macros = {}
        self.blob = bytearray()
        self.labels = {}
        self.consts = {}

    def value(self, text):
        t = text.strip()
        t = re.sub(r'\b0x([0-9a-fA-F]+)\b', lambda m: str(int(m.group(1), 16)), t)
        t = re.sub(r"'(.)'", lambda m: str(ord(m.group(1))), t)
        for name, v in self.consts.items():
            t = re.sub(r'\b%s\b' % re.escape(name), str(v), t)
        if not re.match(r'^[\d\s()+*/%-]+$', t):
            raise ValueError('cannot evaluate %r' % text)
        return int(eval(t))

    def split_args(self, text):
        out, depth, cur = [], 0, ''
        i = 0
        while i < len(text):
            c = text[i]
            if c == '"' or c == "'":
                j = text.index(c, i + 1)
                cur += text[i:j + 1]
                i = j + 1
                continue
            if c == ',' and depth == 0:
                out.append(cur); cur = ''
            else:
                if c == '(': depth += 1
                if c == ')': depth -= 1
                cur += c
            i += 1
        if cur.strip(): out.append(cur)
        return [a.strip() for a in out]

    def emit(self, width, items):
        fmt = {1: '<b', 2: '<h', 4: '<i'}[width]
        ufmt = {1: '<B', 2: '<H', 4: '<I'}[width]
        for it in items:
            if it.startswith('"') or it.startswith("'"):
                s = it[1:-1]
                for ch in s:
                    self.blob += struct.pack(ufmt, ord(ch))
                continue
            v = self.value(it)
            try:
                self.blob += struct.pack(fmt, v)
            except struct.error:
                self.blob += struct.pack(ufmt, v & ((1 << (8 * width)) - 1))

    def run_lines(self, lines, params=None):
        i = 0
        while i < len(lines):
            raw = lines[i]
            line = raw.split(';')[0].rstrip()
            if params:
                for k in range(len(params), 0, -1):   # the higher numbers first: %1 is part of %10
                    line = line.replace('%%%d' % k, params[k - 1])
            s = line.strip()
            i += 1
            if not s:
                continue
            if s.startswith('%macro'):
                name, n = s.split()[1], int(s.split()[2])
                body = []
                while not lines[i].strip().startswith('%endmacro'):
                    body.append(lines[i]); i += 1
                i += 1
                self.macros[name] = body
                continue
            if s.startswith('%rep'):
                count = self.value(s.split(None, 1)[1])
                body = []
                depth = 1
                while True:
                    t = lines[i].strip(); i += 1
                    if t.startswith('%rep'): depth += 1
                    if t.startswith('%endrep'):
                        depth -= 1
                        if depth == 0: break
                    body.append(lines[i - 1])
                for _ in range(count):
                    self.run_lines(body, params)
                continue
            if s.lower().startswith(('bits', 'org', 'section', 'global', 'extern', '%assign')):
                continue
            m = re.match(r'^align\s+(\d+)', s)
            if m:
                n = int(m.group(1))
                while len(self.blob) % n: self.blob.append(0)
                continue
            m = re.match(r'^([A-Za-z_.][\w.]*)\s+equ\s+(.*)$', s)
            if m:
                self.consts[m.group(1)] = self.value(m.group(2))
                continue
            m = re.match(r'^([A-Za-z_.][\w.]*):\s*(.*)$', s)
            if m:
                self.labels[m.group(1)] = len(self.blob)
                s = m.group(2).strip()
                if not s:
                    continue
            m = re.match(r'^times\s+(.+?)\s*-\s*\(\$\s*-\s*(\w+)\)\s+db\s+0$', s)
            if m:
                # pad to label + size
                end = self.labels[m.group(2)] + self.value(m.group(1))
                while len(self.blob) < end: self.blob.append(0)
                continue
            m = re.match(r'^times\s+(.+?)\s+(db|dw|dd)\s+(.*)$', s)
            if m:
                count = self.value(m.group(1))
                width = {'db': 1, 'dw': 2, 'dd': 4}[m.group(2)]
                items = self.split_args(m.group(3))
                for _ in range(count):
                    self.emit(width, items)
                continue
            m = re.match(r'^(db|dw|dd)\s+(.*)$', s)
            if m:
                width = {'db': 1, 'dw': 2, 'dd': 4}[m.group(1)]
                self.emit(width, self.split_args(m.group(2)))
                continue
            m = re.match(r'^([A-Za-z_]\w*)\s*(.*)$', s)
            if m and m.group(1) in self.macros:
                args = self.split_args(m.group(2)) if m.group(2) else []
                self.run_lines(self.macros[m.group(1)], args)
                continue
            raise ValueError('unhandled line: %r' % raw)

def main():
    out = sys.argv[1]
    header = ['// Fate on the MiSTer: the demo\'s data tables (fdata.py from Fate-RE). Generated; do not edit.',
              '#ifndef FDATA_H', '#define FDATA_H']
    for path in sys.argv[2:]:
        name = os.path.splitext(os.path.basename(path))[0]
        a = Asm()
        a.run_lines(open(path, encoding='utf-8', errors='replace').read().split('\n'))
        cname = 'fdata_' + name
        with open(os.path.join(out, cname + '.c'), 'w', newline='\n') as f:
            f.write('// Fate on the MiSTer: %s of Fate-RE as a byte blob (fdata.py). Generated; do not edit.\n' % os.path.basename(path))
            f.write('const unsigned char %s[%d] = {\n' % (cname, len(a.blob)))
            for i in range(0, len(a.blob), 24):
                f.write('\t' + ','.join('%d' % b for b in a.blob[i:i + 24]) + ',\n')
            f.write('};\n')
        header.append('extern const unsigned char %s[%d];' % (cname, len(a.blob)))
        header.append('#define %s_SIZE %d' % (cname.upper(), len(a.blob)))
        for label, off in a.labels.items():
            if label.startswith('.'):
                continue
            header.append('#define %s_%s %d' % (cname.upper(), label.upper(), off))
        print('%s: %d bytes, %d labels' % (cname, len(a.blob), len(a.labels)))
    header.append('#endif')
    open(os.path.join(out, 'fdata.h'), 'w', newline='\n').write('\n'.join(header) + '\n')

if __name__ == '__main__':
    main()
