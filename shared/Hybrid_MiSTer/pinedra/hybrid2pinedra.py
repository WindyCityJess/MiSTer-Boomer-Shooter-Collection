#!/usr/bin/env python3
"""hybrid2pinedra.py CORE.sv OUT [--sdk SDK.txt] [--name NAME] [--keep-midi] [--drop-page N]... [--drop REGEX]...

A hybrid core's CONF_STR (core/<Name>.sv) as a configuration string of the
Pinedra GPU core (docs/PINEDRA.md), in the format of pinedra-gpu's
fpga/confstr/*.txt (one entry a line, joined as they are by fpga/mkconfstr.py),
for `fpga/own/build.sh confstr OUT.txt`, which puts it into a finished compile
(no fitter run). Writes:

  OUT.txt   the string: the core's name, Pinedra's Video page (taken from the
            SDK's string, sdk.txt, as it is), the game's own lines with their
            option bits moved to where Pinedra leaves room (bits 25..62 and
            the Reset at 0), its J1 and jn lines, Pinedra's V line
  OUT.env   the launch script's lines: MISTER_HYBRID_BITMAP (where each hybrid
            bit went, which the library reads: hps/mister_pinedra.h),
            MISTER_HYBRID_INFO (the I line's texts 24 and up, which have no
            place in the string), MISTER_HYBRID_JN

and checks the 1,024 bytes of Pinedra's string ROM (fpga/own/conf_rom.sv).

What is left out, as only the hybrid core's sys/ or RTL has it: Aspect ratio
and Scale (121..125), Scandoubler Fx (2..4), HDMI Only (1), the CRT Options
page (64..76) with the flicker filter (105..106) and the HUD margins (77..86),
the MT32-pi's lines (96..104), the I line, and every line hidden or greyed by
the hybrid core's menu mask bits 4 and up (H4..HA, D7, D8, DA, h6). Without
--keep-midi also Music and SoundFont (87..90): the library has no MIDI
synthesizer on the MiSTer's ARM yet.

The framework's lines go where the library looks for them by default
(MH_PND_DEFAULT_BITMAP): Reset R0 at 0, FPS Counter 15 at 25, Save
Diagnostic Report 16 at 26, Rumble 109:107 at 29:27, Stereo Mix 6:5 at 31:30.
A game's own options and triggers get bits from 32 up, in the order of the
string; the game's pages are numbered from P2 on (Pinedra's Video page is P1).
--drop-page N leaves out the game's page N (as numbered in its CONF_STR) and
--drop REGEX every line that matches, for a string that is too long (Turok's
cheat page: --drop-page 2).

--sdk: Pinedra's SDK string (default: the pinedra-gpu checkout next to the
library's, ../../../Home/Claude/cores/pinedra-gpu/fpga/confstr/sdk.txt, or
PINEDRA_GPU in the environment). --name: the core's name in the string
(default: the hybrid core's). With mkconfstr.py found beside sdk.txt the
result is checked by it too (into a temporary .mif; Quartus is not run).
"""
import os
import re
import subprocess
import sys
import tempfile

ROM = 1024
DEFAULT_BITMAP = '0:0t,15:25,16:26t,107:27,108:28,109:29,5:30,6:31'
FRAMEWORK = {0: 0, 15: 25, 16: 26, 107: 27, 108: 28, 109: 29, 5: 30, 6: 31}
FIRST_GAME_BIT = 32
LAST_GAME_BIT = 62          # 63 is Pinedra's "Quit to Pinedra Collection"
DROP_BITS = set(range(1, 5)) | set(range(64, 87)) | set(range(96, 107)) | set(range(121, 126))
MIDI_BITS = set(range(87, 91))


def conf_str(sv):
    """The CONF_STR of a hybrid core's .sv: its string literals joined, `BUILD_DATE as it is"""
    s = open(sv, encoding='utf-8', errors='replace').read()
    m = re.search(r'localparam\s+CONF_STR\s*=\s*\{(.*?)\n\};', s, re.S)
    if not m:
        sys.exit('%s: no "localparam CONF_STR = {...};"' % sv)
    body = re.sub(r'//[^\n]*', '', m.group(1))
    parts = re.findall(r'"((?:[^"\\]|\\.)*)"', body)
    return ''.join(parts).replace('\\n', '\n')


def bits_of(spec):
    """'O[109:107]' / 'T[16]' / legacy 'OAB' / 'o12' -> (letter, [bits])"""
    m = re.match(r'([OoTtRr])\[(\d+)(?::(\d+))?\]', spec)
    if m:
        hi = int(m.group(2))
        lo = int(m.group(3)) if m.group(3) else hi
        return m.group(1).upper(), list(range(min(lo, hi), max(lo, hi) + 1)), m.end()
    m = re.match(r'([OoTtRr])([0-9A-Va-v])([0-9A-Va-v]?)(?=,)', spec)
    if m:
        base = 32 if m.group(1).islower() else 0
        a = int(m.group(2), 32) + base
        b = int(m.group(3), 32) + base if m.group(3) else a
        return m.group(1).upper(), list(range(min(a, b), max(a, b) + 1)), m.end()
    return None


def parse_entry(e):
    """(mask prefixes, page, body)"""
    masks = []
    i = 0
    while i + 1 < len(e) and e[i] in 'HhDd' and e[i + 1] in '0123456789ABCDEF':
        masks.append(e[i:i + 2])
        i += 2
    page = None
    m = re.match(r'P(\d)', e[i:])
    if m and (i + 2 >= len(e) or e[i + 2] in ',-OoTtRrFSC'):
        page = int(m.group(1))
        i += 2
    return masks, page, e[i:]


def main():
    args = sys.argv[1:]
    opts = {}
    for k in ('--sdk', '--name'):
        if k in args:
            j = args.index(k)
            opts[k] = args[j + 1]
            del args[j:j + 2]
    keep_midi = '--keep-midi' in args
    args = [a for a in args if a != '--keep-midi']
    drop_pages, drop_res = set(), []
    while '--drop-page' in args:
        j = args.index('--drop-page')
        drop_pages.add(int(args[j + 1]))
        del args[j:j + 2]
    while '--drop' in args:
        j = args.index('--drop')
        drop_res.append(re.compile(args[j + 1]))
        del args[j:j + 2]
    if len(args) != 2:
        sys.exit(__doc__)
    sv, out = args
    here = os.path.dirname(os.path.abspath(__file__))
    pg = os.environ.get('PINEDRA_GPU') or os.path.normpath(
        os.path.join(here, '..', '..', '..', '..', '..', 'Home', 'Claude', 'cores', 'pinedra-gpu'))
    sdk = opts.get('--sdk') or os.path.join(pg, 'fpga', 'confstr', 'sdk.txt')
    if not os.path.exists(sdk):
        sys.exit('%s: not there (--sdk, or PINEDRA_GPU the pinedra-gpu checkout)' % sdk)
    sdk_lines = [l.strip() for l in open(sdk, encoding='utf-8')]
    sdk_lines = [l for l in sdk_lines if l and not l.startswith('#')]
    video = []
    in_video = False
    for l in sdk_lines:
        if l.startswith('P1,'):
            in_video = True
        if in_video:
            if not l.startswith('P1'):
                break
            video.append(l.rstrip(';'))
    version = [l for l in sdk_lines if l.startswith('V,')]
    if not video or not version:
        sys.exit('%s: no Video page (P1 lines) or V line' % sdk)

    s = conf_str(sv)
    entries = s.split(';')
    name = opts.get('--name') or entries[0]
    rest = entries[2:] if len(entries) > 1 and entries[1] == '' else entries[1:]

    bitmap = dict(FRAMEWORK)        # hybrid bit -> Pinedra bit
    pulse = {0, 16}
    nxt = FIRST_GAME_BIT
    kept, dropped, info, jn = [], [], [], None
    dropped_pages = set(drop_pages)
    page_map = {}
    for e in rest:
        if e == '' or e.startswith('V,'):
            continue
        masks, page, body = parse_entry(e)
        why = None
        if body.startswith('I,'):
            info = body.split(',')[1:]
            why = 'the I line (texts 24 and up go to MISTER_HYBRID_INFO)'
        elif any(int(m[1], 16) >= 4 for m in masks):
            why = "the hybrid core's menu mask bit %s" % ','.join(m for m in masks if int(m[1], 16) >= 4)
        elif page is not None and page in dropped_pages:
            why = 'its page is left out'
        elif any(r.search(e) for r in drop_res):
            why = '--drop'
        if why is None:
            b = bits_of(body)
            if b:
                letter, bits, end = b
                if any(x in DROP_BITS for x in bits):
                    why = "the hybrid core's sys/ or RTL (bits %d..%d)" % (bits[0], bits[-1])
                elif not keep_midi and any(x in MIDI_BITS for x in bits):
                    why = 'MIDI music (no synthesizer on the ARM yet; --keep-midi)'
                else:
                    new = []
                    for x in bits:
                        if x not in bitmap:
                            if nxt > LAST_GAME_BIT:
                                sys.exit('%s: more option bits than Pinedra has free (25..62)' % sv)
                            bitmap[x] = nxt
                            nxt += 1
                        if letter in 'TR':
                            pulse.add(x)
                        new.append(bitmap[x])
                    if new != list(range(new[0], new[0] + len(new))):
                        # a multi-bit option split by the framework's fixed places: give it fresh bits
                        start = nxt
                        for x in bits:
                            bitmap[x] = nxt
                            nxt += 1
                        if nxt - 1 > LAST_GAME_BIT:
                            sys.exit('%s: more option bits than Pinedra has free (25..62)' % sv)
                        new = list(range(start, nxt))
                    spec = '%s[%d]' % (letter, new[0]) if len(new) == 1 else '%s[%d:%d]' % (letter, new[-1], new[0])
                    body = spec + body[end:]
            elif body.startswith('jn,'):
                jn = body[3:]
        if why is not None:
            dropped.append((e, why))
            if page is not None and (body.startswith(',') or re.match(r'^,', body)):
                dropped_pages.add(page)
            continue
        if page is not None:
            # Pinedra's Video page is P1: the game's pages from P2 on, in their order
            page_map.setdefault(page, len(page_map) + 2)
            body = 'P%d%s' % (page_map[page], body)
        kept.append(''.join(masks) + body)

    # the separators: none twice in a row, none at the start of the game's lines
    lines = []
    for k in kept:
        if k == '-' and (not lines or lines[-1] == '-'):
            continue
        lines.append(k)
    while lines and lines[-1] == '-':
        lines.pop()
    out_lines = ['%s;;' % name, '-;'] + ['%s;' % l for l in video] + ['-;'] + ['%s;' % l for l in lines] + [version[0]]
    text = ''.join(out_lines)
    size = len(text.encode('ascii', 'replace')) + 1

    bm = ','.join('%d:%d%s' % (h, p, 't' if h in pulse else '') for h, p in sorted(bitmap.items(), key=lambda t: t[1]))
    with open(out + '.txt', 'w', encoding='ascii', errors='replace', newline='\n') as f:
        f.write('# Made by Hybrid_MiSTer/pinedra/hybrid2pinedra.py from %s (do not edit; docs/PINEDRA.md).\n'
                '# Pinedra GPU core configuration string, %d of %d bytes. The library reads the bits as\n'
                '# MISTER_HYBRID_BITMAP=%s\n' % (os.path.basename(sv), size, ROM, bm))
        for l in out_lines:
            f.write(l.replace('\n', '\\n') + '\n')
    with open(out + '.env', 'w', encoding='utf-8', newline='\n') as f:
        f.write('# The launch script\'s lines for %s on the Pinedra core (hybrid2pinedra.py)\n' % name)
        f.write('export MISTER_HYBRID_BITMAP="%s"\n' % bm)
        if len(info) > 23 and any(info[23:]):
            f.write('export MISTER_HYBRID_INFO="%s"\n' % '|'.join(t.replace('\n', '\\n') for t in info[23:] if t))
        if jn:
            f.write('export MISTER_HYBRID_JN="%s"\n' % jn)

    print('%s -> %s.txt: %d of %d bytes%s' % (os.path.basename(sv), out, size, ROM, '' if size <= ROM else ' TOO LONG'))
    print('kept:')
    for l in lines:
        print('  %s' % l.replace('\n', '\\n'))
    print('left out:')
    for e, why in dropped:
        print('  %-60.60s %s' % (e.replace('\n', '\\n'), why))
    print('bit map (hybrid:Pinedra, t a pulse): %s' % bm)
    if size > ROM:
        print('The string does not fit Pinedra\'s %d-byte ROM: leave lines out (a game\'s cheat page), or a core with a '
              'larger ROM (docs/PINEDRA.md, "Plan B").' % ROM)
        return 1
    mk = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(sdk))), 'mkconfstr.py')
    if os.path.exists(mk):
        with tempfile.TemporaryDirectory() as t:
            r = subprocess.run([sys.executable, mk, out + '.txt', os.path.join(t, 'cfgstr.mif')], capture_output=True,
                               text=True)
            print('mkconfstr.py: %s' % (r.stdout.strip() if r.returncode == 0 else 'REFUSED: ' + (r.stderr or r.stdout).strip()))
            return r.returncode
    return 0


if __name__ == '__main__':
    sys.exit(main())
