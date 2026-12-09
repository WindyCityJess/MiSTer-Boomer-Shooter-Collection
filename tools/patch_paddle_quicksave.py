"""L4 = quick save, R4 = quick load in every port that has the Start + L3 / Start + R3 quick save (WindyCityJess,
written with AI assistance, 2026-12-08; Jess: "Change all quick save to L4 and quick load to R4"). L4 / R4 are the
back buttons of an 8BitDo pad in D-input mode (the Pro 2 sends BTN_Z and BTN_C there, measured on the SS1), read
from Linux by the hybrid library's MH_ReadPaddles() (shared/Hybrid_MiSTer hps/mister_triggers.c), as L3 / R3 are.
Start + L3 / Start + R3 keep working (a pad in X-input mode has no L4 / R4 of its own).

Each engine gets one helper with the edge detection, called next to its Start + L3 block. Some trees carry that
block more than once (a quick-save patch re-applied); the helper's state is shared, so a press counts once.
Idempotent. usage: patch_paddle_quicksave.py [--strip] <engine> <tree>
  --strip takes the edit out again (exactly what it put in): the build scripts strip first, so that the older
  patches, whose "already applied" checks look for their own text whole, find it as they left it, and apply
  this one again after them.
  engine: eduke32 (eduke32 / nblood tree: source/build/src/sdlayer.cpp), jfbuild (tree with jfbuild/),
          crispy (crispydoom tree), rott (taradino: rott, rottexpr: src), ec7wolf, ecwolf, turok (turok-port tree)"""
import os, sys

args = [a for a in sys.argv[1:] if a != '--strip']
STRIP = '--strip' in sys.argv
engine, root = args[0], args[1]
MARK = 'MH_ReadPaddles(&l4, &r4)'
WHY = 'L4 alone is the quick save, R4 the quick load: the back buttons of an 8BitDo pad (MH_ReadPaddles; ' \
      'WindyCityJess, 2026-12-08)'


def patch(rel, proto_anchor, proto, call_anchor, call, more=()):
    """proto (the helper) goes after proto_anchor (must be once); call goes after every call_anchor; each
    (anchor, call) of more goes in too (once per frame where the pad code only runs on the core's pad events)"""
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
    nl = '\r\n' if '\r\n' in s else '\n'
    proto_anchor, proto = proto_anchor.replace('\n', nl), proto.replace('\n', nl)
    calls = [(a.replace('\n', nl), c.replace('\n', nl)) for a, c in [(call_anchor, call)] + list(more)]
    if STRIP:
        if MARK not in s:
            print(rel, 'not applied'); return
        assert s.count(proto_anchor + proto) == 1, (rel, 'strip: helper not as put in')
        s = s.replace(proto_anchor + proto, proto_anchor)
        for a, c in calls:
            s = s.replace(a + c, a)
        assert MARK not in s, (rel, 'strip: left over')
        open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
        print(rel, 'stripped'); return
    if MARK in s:
        print(rel, 'already'); return
    assert s.count(proto_anchor) == 1, (rel, 'proto anchor', s.count(proto_anchor))
    n = s.count(calls[0][0])
    assert n >= 1, (rel, 'call anchor missing')
    for a, c in calls[1:]:
        assert s.count(a) == 1, (rel, 'per-frame anchor', s.count(a))
    s = s.replace(proto_anchor, proto_anchor + proto, 1)
    for a, c in calls:
        s = s.replace(a, a + c)
    open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
    print(rel, 'patched (%d call%s)' % (n, '' if n == 1 else 's'))


def helper(decl, flag_save, flag_load, static='static ', indent=''):
    """a function misterPaddles(): sets the game's quick save request on the press of L4 / R4"""
    return (f'{decl}\n'
            f'// {WHY}\n'
            f'{static}void misterPaddles(void)\n{{\n'
            f'    static int l4Was, r4Was;\n    int l4 = 0, r4 = 0;\n\n'
            f'    {MARK};\n'
            f'    if (l4 && !l4Was) {flag_save};\n'
            f'    if (r4 && !r4Was) {flag_load};\n'
            f'    l4Was = l4; r4Was = r4;\n}}\n')


if engine == 'eduke32':
    patch('source/build/src/sdlayer.cpp',
          'int misterQuickSave = 0;   // Start + L3 = 1, Start + R3 = 2 (patch_quicksave_pad.py)\n',
          helper('extern "C" int MH_ReadPaddles(int* left, int* right);', 'misterQuickSave = 1', 'misterQuickSave = 2'),
          '        menuWas = menu; l3Was = l3; r3Was = r3;\n',
          '        misterPaddles();\n')
elif engine == 'jfbuild':
    patch('jfbuild/src/sdlayer2.c',
          'int misterquicksave = 0;   // Start + L3 = 1, Start + R3 = 2 (patch_padquicksave.py)\n',
          helper('', 'misterquicksave = 1', 'misterquicksave = 2'),
          '\t\tstartWas = start; l3Was = l3; r3Was = r3;\n',
          '\t\tmisterPaddles();\n',
          # misterjoyupdate only runs on the core's pad events, and L4 / R4 are none: once a frame too (2026-12-08)
          more=[('int handleevents(void)\n{\n', '\tmisterPaddles();   // L4 / R4 alone send the core nothing\n')])
elif engine == 'crispy':
    # the key events are posted by the block itself: only its first copy, the one with Doom's L3 (it is once)
    patch('src/i_joystick.c',
          '#include "crispy.h"   // crispy->jump: the house layout\'s A (WindyCityJess, 2026-12-08)\n',
          'int MH_ReadPaddles(int *left, int *right);   // ' + WHY + '\n',
          '        else if (l3 && !start) buttons |= 1u << MISTER_JOY_L3;\n',
          '        // ' + WHY + '\n'
          '        {\n'
          '            static int l4Was, r4Was;\n'
          '            int l4 = 0, r4 = 0;\n'
          '            ' + MARK + ';\n'
          '            if (l4 && !l4Was) quick = key_menu_qsave;\n'
          '            if (r4 && !r4Was) quick = key_menu_qload;\n'
          '            l4Was = l4; r4Was = r4;\n'
          '        }\n')
elif engine == 'rott':
    sub = 'rott' if os.path.isdir(os.path.join(root, 'rott')) else 'src'
    patch(sub + '/rt_in.c',
          'static void mh_pulse(int k) { if (!mh_pulse_state) { mh_pulse_key = k; mh_pulse_state = 1; } }\n',
          helper('int MH_ReadPaddles(int *left, int *right);', 'mh_pulse(0x40)', 'mh_pulse(0x43)')
          .replace('// L4 alone is the quick save', '/* L4 alone is the quick save').replace('2026-12-08)\n', '2026-12-08) */\n', 1),
          'static void mh_pad_look(void)\n{\n',
          '    misterPaddles();   /* F6 / F9, as Start + L3 / R3 */\n')
elif engine == 'ec7wolf':
    patch('src/id_in.cpp',
          'static int g_misterQuickSave = 0;\n',
          helper('extern "C" int MH_ReadPaddles(int* left, int* right);', 'g_misterQuickSave = 1', 'g_misterQuickSave = 2'),
          '\t\tmenuWas = menuNow; l3Was = l3; r3Was = r3;\n',
          '\t\tmisterPaddles();\n')
elif engine == 'ecwolf':
    patch('src/wl_play.cpp',
          'static int misterQuickSave = 0;\n',
          helper('extern "C" int MH_ReadPaddles(int* left, int* right);', 'misterQuickSave = 1', 'misterQuickSave = 2'),
          '\t\tmenuWas = menu; l3Was = l3; r3Was = r3;\n',
          '\t\tmisterPaddles();\n')
elif engine == 'turok':
    patch('port/fast3d/gfx_mister.cpp',
          'extern "C" int turokMenuInputWanted(void);   /* tengine.c: a menu is up or the game is not in play */\n',
          helper('extern "C" int MH_ReadPaddles(int* left, int* right);', 'g_quicksave_req = 1', 'g_quickload_req = 1'),
          '          startWas = start; l3Was = l3; r3Was = r3; }\n',
          '        misterPaddles();\n')
else:
    raise SystemExit('unknown engine ' + engine)
