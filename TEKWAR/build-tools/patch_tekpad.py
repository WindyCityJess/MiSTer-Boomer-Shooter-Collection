"""MiSTer: TekWar's pad buttons.

The game maps four joystick buttons (joyb bits 0..3) to its actions through
its setup. On the MiSTer joyb's bits 2..9 are the core's eight buttons, R B A
L Y X Select Start (bits 0 and 1 are the OSD's Menu OK/Back): mapped to
  R shoot, B use, A jump, L run, Y prepared item, X inventory, Select map,
  Start nothing (Enter in the menus; the d-pad is the arrow keys).
The joystick is always on.
2026-11-19: A and B swapped to match the OSD labels (A Jump, B Open) and every other Build game on the MiSTer.
usage: patch_tekpad.py <jftekwar>
"""
import os, sys

root = sys.argv[1]
CRLF = chr(13) + chr(10)

def edit(rel, pairs):
    p = os.path.join(root, rel)
    s = open(p, encoding='utf-8', errors='replace', newline='').read()
    crlf = CRLF in s
    for old, new in pairs:
        if crlf:
            old, new = old.replace(chr(10), CRLF), new.replace(chr(10), CRLF)
        if new in s:
            continue
        assert s.count(old) == 1, f'{rel}: {old[:50]!r} x{s.count(old)}'
        s = s.replace(old, new)
    open(p, 'w', encoding='utf-8', newline='').write(s)
    print('patched', rel)

edit('src/tekgame.c', [
    ('''     if ( option[3] & 2 ) {
          for(i=0; i<4; i++) {
               if (!(joyb&(1<<i)) || moreoptions[i+4] < 0 || moreoptions[i+4] >= NUMKEYS-1)
                    continue;
               switch (moreoptions[i+4]) {
''', '''     if ( option[3] & 2 ) {
#ifdef MISTER_HYBRID
          // MiSTer: the core's eight buttons (joyb bits 2..9: R B A L Y X
          // Select Start) and their actions, in the game's numbering
          static const int misterjoyactions[8] = { 6, 7, 8, 4, 21, 26, 14, -1 };
          for(i=0; i<8; i++) {
               int action = misterjoyactions[i];
               if (!(joyb&(4<<i)) || action < 0 || action >= NUMKEYS-1)
                    continue;
               switch (action) {
#else
          for(i=0; i<4; i++) {
               if (!(joyb&(1<<i)) || moreoptions[i+4] < 0 || moreoptions[i+4] >= NUMKEYS-1)
                    continue;
               switch (moreoptions[i+4]) {
#endif
'''),
    ('''                    default:
                         if (moreoptionbits[moreoptions[i+4]] >= 0) {
                              clocbits |= 1<<moreoptionbits[moreoptions[i+4]];
                         }
                         break;
               }
          }
          oldjoyb=joyb;
''', '''                    default:
#ifdef MISTER_HYBRID
                         if (moreoptionbits[action] >= 0) {
                              clocbits |= 1<<moreoptionbits[action];
                         }
#else
                         if (moreoptionbits[moreoptions[i+4]] >= 0) {
                              clocbits |= 1<<moreoptionbits[moreoptions[i+4]];
                         }
#endif
                         break;
               }
          }
          oldjoyb=joyb;
'''),
    ('''     lm("tekloadsetup");
     tekloadsetup();
''', '''     lm("tekloadsetup");
     tekloadsetup();
#ifdef MISTER_HYBRID
     option[3] |= 2; // MiSTer: the pad is always on
#endif
'''),
])
