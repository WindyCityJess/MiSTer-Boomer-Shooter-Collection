#!/usr/bin/env python3
"""Defaults of every hybrid port on the SS1 (Jess, 2026-11-19):
  OSD: HDMI Only No, Aspect Ratio Full Screen, Scandoubler Fx HQ2x, Resolution 640x200 (2026-11-19 16:50, was 640x240; the nearest a core
       has: 320x200 where there is no 640 mode, 640x240 where there is no 200-line mode), stick sensitivity 50%
  EDuke32 games: Aspect ratio Stretched, FOV 120 (the menu's maximum), Upscaling 2x,
       Weighted Aiming and View Centering at their maximum (8), Aim Assist on
Only these options are set; everything else in a saved OSD state (CRT options, cheats,
music, HUD margins...) is kept, and the player can still change and save them in the OSD
(dnk_osd_autosave.py keeps every change). The OSD state of a set is
/media/fat/config/<setname>.CFG, 16 bytes = the 128-bit status word, little-endian; the
sets are the <setname> of every _Other/*.mgl of a dnk core. The bit layout of each core's
game options is from its core/<Core>.sv CONF_STR (ItsDanik's repositories, 2026-11-19).
An entry without a <setname> (SiN, Dark Forces, Moto Racer, NFS SE, the MIDI Player) is its core's own set: its
state is config/<Core>.CFG (2026-12-14). --only limits the run to the sets named (the others keep whatever the
player chose since).
usage: apply_defaults_v2.py [--dry-run] [--skip <setname running now>] [--only <set>[,<set>...]]
"""
import glob, os, re, sys

CFG = '/media/fat/config'
GAMES = '/media/fat/games/dnk'

# per core: (resolution bits lsb, width, index of 640x200 or the nearest), [(stick lsb, width, index of 50%)...]
CORES = {
    'EDuke32':        ((24, 2, 1), [(26, 3, 6), (29, 3, 6)]),
    'jfSW':           ((24, 2, 1), [(26, 3, 6), (29, 3, 6)]),
    'NBloodD':        ((24, 2, 1), [(26, 3, 6), (29, 3, 6)]),
    'ECWolf':         ((32, 2, 1), [(28, 4, 6)]),                 # Stick Sensitivity; Mouse Sensitivity (24..27) left
    'CrispyDoom':     ((50, 2, 3), [(37, 3, 6), (40, 3, 6)]),     # 320x240,640x240,320x200,640x200; Turn / Look
    'ChocolateQuake': ((24, 2, 1), []),
    'YQuake2':        ((24, 1, 0), []),                           # 320x200, 320x240
    'Xash3D':         ((25, 1, 0), []),                           # 320x200, 320x240
    'TheForceEngine': ((30, 2, 1), [(25, 3, 5)]),                 # Look Sensitivity 100,125,150,200,300,50,75
    'DXXRebirth':     ((24, 1, 0), []),
    'Dethrace':       ((27, 1, 0), []),
    'OpenMotoRacer':  ((24, 1, 1), []),                           # 320x240, 640x240
    'OpenScreamer':   ((24, 2, 2), []),                           # 320x200,320x240,640x200,640x240
    'ReNFS':          ((24, 3, 2), []),                           # ...,640x240,640x480
    'SiN':            (None, []),                                 # its own core: no resolution or stick lines
    'MIDIPlayer':     (None, []),
}
HDMIONLY = (1, 1, 0)         # O[1] HDMI Only No,Yes (2026-11-19: No)
SCANDOUBLER = (2, 3, 1)      # O[4:2] None,HQ2x,...
ASPECT = (121, 2, 1)         # O[122:121] Original,Full Screen,...

EDUKE_SETTINGS = [('r_usenewaspect', '0'), ('fov', '120'), ('r_upscalefactor', '2'),
                  ('in_joystickaimweight', '8'), ('in_joystickviewcentering', '8'), ('in_joystickaimassist', '1')]

def setbits(value, lsb, width, v):
    mask = ((1 << width) - 1) << lsb
    return (value & ~mask) | ((v << lsb) & mask)

def setnames():
    names = {}
    for mgl in glob.glob('/media/fat/_Other/*.mgl'):
        s = open(mgl, encoding='utf-8', errors='replace').read()
        m = re.search(r'<rbf>_Other/dnk/dnk-(\w+)</rbf>', s); n = re.search(r'<setname[^>]*>([^<]+)</setname>', s)
        if m and n:
            names[n.group(1).strip()] = m.group(1)
        elif m:   # no set name: the core's own (config/<Core>.CFG)
            names[m.group(1)] = m.group(1)
    return names

def main():
    dry = '--dry-run' in sys.argv
    skip = sys.argv[sys.argv.index('--skip') + 1] if '--skip' in sys.argv else None
    only = set(sys.argv[sys.argv.index('--only') + 1].split(',')) if '--only' in sys.argv else None
    names = setnames()
    print('%d sets from the menu entries' % len(names))
    for setname, core in sorted(names.items()):
        if core not in CORES:
            print('%-26s core %s: no layout known, skipped' % (setname, core)); continue
        if only is not None and setname not in only:
            continue
        if setname == skip:
            print('%-26s running now, skipped' % setname); continue
        path = '%s/%s.CFG' % (CFG, setname)
        old = open(path, 'rb').read() if os.path.exists(path) else b''
        old = (old + b'\0' * 16)[:16]
        if old[12:16] == b'\0\0\0\0':
            old = old[:12] + b'\0\0\0\x02'
        v = int.from_bytes(old, 'little')
        v = setbits(v, *HDMIONLY); v = setbits(v, *SCANDOUBLER); v = setbits(v, *ASPECT)
        res, sticks = CORES[core]
        if res:
            v = setbits(v, *res)
        for st in sticks:
            v = setbits(v, *st)
        new = v.to_bytes(16, 'little')
        print('%-26s %s -> %s%s' % (setname, old.hex(), new.hex(), '' if new != old else ' (same)'))
        if not dry and new != old:
            tmp = path + '.tmp'
            with open(tmp, 'wb') as f:
                f.write(new)
            os.replace(tmp, path)
    # the EDuke32 games' own settings (settings.cfg of each set, DukePlus's in its mod folder)
    for d in sorted(glob.glob(GAMES + '/EDuke32*')):
        if skip and os.path.basename(d) == skip:
            continue
        if only is not None and os.path.basename(d) not in only:
            continue
        for f in [d + '/settings.cfg'] + ([d + '/DukePlus/settings.cfg'] if os.path.isdir(d + '/DukePlus') else []):
            lines = open(f, encoding='utf-8', errors='replace').read().splitlines() if os.path.exists(f) else []
            changed = []
            for key, val in EDUKE_SETTINGS:
                want = '%s "%s"' % (key, val)
                idx = [i for i, l in enumerate(lines) if l.startswith(key + ' ')]
                if idx:
                    if lines[idx[0]] != want:
                        lines[idx[0]] = want; changed.append(key)
                else:
                    lines.append(want); changed.append(key)
            print('%-44s %s' % (f[len(GAMES) + 1:], ', '.join(changed) if changed else '(same)'))
            if changed and not dry:
                with open(f, 'w', encoding='utf-8', newline='\n') as out:
                    out.write('\n'.join(lines) + '\n')

if __name__ == '__main__':
    main()
