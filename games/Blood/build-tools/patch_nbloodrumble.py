"""NBlood (Blood, Redneck Rampage, PowerSlave) on the MiSTer: the OSD's rumble strength line, the collection's
standard (QOL.txt "Rumble strength configurable in OSD"; WindyCityJess, written with AI assistance, 2026-12-14).

The NBloodD core's "Rumble,On,Strong,Off" (status bits 34:33) becomes the line every other core has:
"O[109:107],Rumble,100%,125%,150%,200%,Off,25%,50%,75%" (core/NBlood.sv, games/Blood/build-tools/
nblood_core_rumble.patch). Danik's hybrid library in this tree has no MH_RumbleStrength(), so the game scales its
own rumble: misterRumble() returns the percentage (0 = off) from the status word's high half (bit 109 = bit 45 of
MH_OSDStatusHigh()), and Blood's ctrlJoystickRumble() takes it as a percentage instead of 1 / 2 / 0.
Idempotent. usage: patch_nbloodrumble.py <nblood tree>"""
import os, sys
root = sys.argv[1]

def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read(); n = 0
    nl = '\r\n' if '\r\n' in s else '\n'
    for old, new in pairs:
        old, new = old.replace('\n', nl), new.replace('\n', nl)
        if new in s:
            continue
        assert s.count(old) == 1, (rel, old[:70], s.count(old))
        s = s.replace(old, new); n += 1
    if n:
        open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched' if n else 'already')

edit('source/build/src/mister.cpp', [
    ('    static const int rumble[4] = { 1, 2, 0, 0 };\n',
     '    // the OSD\'s strength line, status bits 109:107 (patch_nbloodrumble.py, 2026-12-14): a percentage, 0 off\n'
     '    static const int percent[8] = { 100, 125, 150, 200, 0, 25, 50, 75 };\n'
     '    if (MH_IsOpen())\n'
     '        return percent[(MH_OSDStatusHigh() >> (107 - 64)) & 7];\n'
     '    static const int rumble[4] = { 1, 2, 0, 0 };\n'),
])
edit('source/blood/src/controls.cpp', [
    ('''    const int nRumble = (nTime<<9)*strength;
    nTime = (ClipLow(nTime, 28)<<3)*(strength+1)/2;
''', '''    // strength: the OSD's percentage (patch_nbloodrumble.py, 2026-12-14); 100 is the game's own
    const int nRumble = (nTime<<9)*strength/100;
    nTime = ClipLow(nTime, 28)<<3;
'''),
])
