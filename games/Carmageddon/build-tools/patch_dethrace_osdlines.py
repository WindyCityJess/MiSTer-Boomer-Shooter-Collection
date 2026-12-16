"""Carmageddon (Dethrace) on the MiSTer: the OSD lines of the collection's standard (WindyCityJess, 2026-12-14).
  Rumble 100/125/150/200%, Off, 25/50/75% at status bits 109:107 (was On / Off at bit 30): the impact rumble is
  scaled by the percentage (Danik's library in this tree cannot: MH_OSDStatusHigh() >> 43).
  L. Stick Sensitivity 100/125/150/200/300/25/50/75% at bits 33:31: the steering from the left stick scaled by it.
  A racer has no right-stick control, so it gets no R. Stick line.
The core's lines: dethrace_core_lines.patch. Idempotent. usage: patch_dethrace_osdlines.py <Dethrace_MiSTer tree>"""
import os, sys
p = os.path.join(sys.argv[1], 'dethrace', 'src', 'harness', 'platforms', 'mister.c')
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
pairs = [
    ('        v = v > 65535 ? 65535 : v;\n        gAnalog_steering = x < 0 ? -v : v;\n',
     '        {   // the OSD\'s L. Stick Sensitivity, bits 33:31 (patch_dethrace_osdlines.py, 2026-12-14)\n'
     '            static const int percent[8] = { 100, 125, 150, 200, 300, 25, 50, 75 };\n'
     '            v = v * percent[(MH_OSDStatus() >> 31) & 7] / 100;\n'
     '        }\n'
     '        v = v > 65535 ? 65535 : v;\n        gAnalog_steering = x < 0 ? -v : v;\n'),
    ('    if (MISTER_OSD_NO_RUMBLE(osd)) {\n        hit = 0.f;\n        level = 0.f;\n    }\n',
     '    {   // the OSD\'s Rumble line, bits 109:107 (patch_dethrace_osdlines.py, 2026-12-14): a percentage, 0 off\n'
     '        static const int percent[8] = { 100, 125, 150, 200, 0, 25, 50, 75 };\n'
     '        int pct = percent[(MH_OSDStatusHigh() >> (107 - 64)) & 7];\n'
     '        (void)osd;\n'
     '        if (!pct) {\n            hit = 0.f;\n            level = 0.f;\n        }\n'
     '        hit = hit * pct / 100.f;\n'
     '    }\n'),
]
n = 0
for a, b in pairs:
    a, b = a.replace('\n', nl), b.replace('\n', nl)
    if b in s:
        continue
    assert s.count(a) == 1, a[:60]
    s = s.replace(a, b); n += 1
open(p, 'w', encoding='utf-8', newline='').write(s)
print('mister.c', 'patched' if n else 'already')
