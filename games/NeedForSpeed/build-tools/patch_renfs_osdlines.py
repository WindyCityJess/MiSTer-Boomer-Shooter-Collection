"""Need for Speed SE (ReNFS) on the MiSTer: the OSD lines of the collection's standard (Jess, 2026-12-14).
  Rumble 100/125/150/200%, Off, 25/50/75% at status bits 109:107 (was On / Strong / Off at 29:28):
  mister_rumble_strength() returns that percentage (ffdev.c takes it as the force feedback's strength).
  L. Stick Sensitivity 100/125/150/200/300/25/50/75% at bits 41:39: the left stick's steering scaled by it.
  A racer has no right-stick control: no R. Stick line.
The core's lines: renfs_core_lines.patch. Idempotent. usage: patch_renfs_osdlines.py <ReNFS_MiSTer tree>"""
import os, sys
p = os.path.join(sys.argv[1], 'renfs', 'port', 'src', 'mister.c')
s = open(p, encoding='utf-8', newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
pairs = [
    ('    static const int strength[4] = { 100, 160, 0, 0 };\n'
     '    return MH_IsOpen() ? strength[MH_OSD_GAME_BITS(MH_OSDStatus(), 28, 2)] : -1;\n',
     '    /* the collection\'s line, bits 109:107 (patch_renfs_osdlines.py, 2026-12-14): a percentage, 0 off */\n'
     '    static const int strength[8] = { 100, 125, 150, 200, 0, 25, 50, 75 };\n'
     '    return MH_IsOpen() ? strength[(MH_OSDStatusHigh() >> (107 - 64)) & 7] : -1;\n'),
    ('    count[0] = (axis(0) + 32768) >> 7;\n',
     '    {   /* the OSD\'s L. Stick Sensitivity, bits 41:39 (patch_renfs_osdlines.py, 2026-12-14) */\n'
     '        static const int percent[8] = { 100, 125, 150, 200, 300, 25, 50, 75 };\n'
     '        int x = axis(0) * (MH_IsOpen() ? percent[MH_OSD_GAME_BITS(MH_OSDStatus(), 39, 3)] : 100) / 100;\n'
     '        x = x > 32767 ? 32767 : x < -32768 ? -32768 : x;\n'
     '        count[0] = (x + 32768) >> 7;\n'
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
