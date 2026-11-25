"""MiSTer: rumble in TekWar (after patch_rumble.py in the engine): a light
burst when the local player's gun goes off, a heavy one when the local player
loses health (changehealth with a negative amount; the game's health runs to
the hundreds, so a quarter of the loss sets the strength).
usage: patch_tekrumble.py <jftekwar>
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

edit('src/tekchng.c', [
    ('''changehealth(short snum, short deltahealth)
{
     int       healthmax;
''', '''changehealth(short snum, short deltahealth)
{
     int       healthmax;
#ifdef MISTER_HYBRID
     extern int myconnectindex;
     void misterrumble(int strong, int weak, int ms);
     if (snum == myconnectindex && deltahealth < 0) { // MiSTer: hit; harder for a bigger one
          int strong = 80 - deltahealth / 4;
          misterrumble(strong > 255 ? 255 : strong, 60, 220);
     }
#endif
'''),
])
edit('src/tekgun.c', [
    ('''                    shootgun(p,posx[p],posy[p],posz[p],ang[p],horiz[p],
                              cursectnum[p],usegun);
''', '''#ifdef MISTER_HYBRID
                    {
                         extern int myconnectindex;
                         void misterrumble(int strong, int weak, int ms);
                         if (p == myconnectindex) {
                              misterrumble(0, 150, 110); // MiSTer: the weapon
                         }
                    }
#endif
                    shootgun(p,posx[p],posy[p],posz[p],ang[p],horiz[p],
                              cursectnum[p],usegun);
'''),
])
