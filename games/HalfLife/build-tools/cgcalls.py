#!/usr/bin/env python3
# calls of a function in callgrind dumps (name compression aware). usage: cgcalls.py <function> <files...>
import re, sys
name = sys.argv[1]
total = 0
for f in sys.argv[2:]:
    ids = set(); want = False
    for line in open(f, errors='replace'):
        m = re.match(r'c?fn=\((\d+)\)(?: (.*))?', line)
        if m:
            if m.group(2) is not None and (m.group(2) == name or m.group(2).startswith(name + '(')):
                ids.add(m.group(1))
            want = line.startswith('cfn=') and m.group(1) in ids
            continue
        if want and line.startswith('calls='):
            total += int(line[6:].split()[0]); want = False
print(name, total)
