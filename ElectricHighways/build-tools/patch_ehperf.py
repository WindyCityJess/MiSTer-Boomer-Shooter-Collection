"""Electric Highways on the MiSTer: the frame rate (perf goal, 2026-11-24).

The CON profiler (MISTER_HYBRID_CONPROFILE=1) on the SS1: actors 1.6 s of every 2 s, of which tile 3589,
SKYBOX_SPRITE, 1.5 s (9.5 ms a call): every tic each skybox sprite walks all 2503 sectors and all 16375
walls of the level to turn texture 4920 into 4934. Nothing ever writes 4920 back (the only mentions of
either number are these loops), so the walk is done once per level now: EH_SKYFIXED, cleared at
EVENT_ENTERLEVEL. Same picture, the game tic goes from ~110 ms to a few ms.
Edits the set's GAME.CON and DEFS.CON. usage: patch_ehperf.py <set folder>  (idempotent)"""
import os, re, sys
setdir = sys.argv[1]

def rw(name):
    p = os.path.join(setdir, name); return p, open(p, encoding='latin1', newline='').read()

p, s = rw('DEFS.CON')
if 'EH_SKYFIXED' not in s:
    nl = '\r\n' if '\r\n' in s else '\n'
    anchor = 'gamevar myz 0 0' + nl
    assert s.count(anchor) == 1
    s = s.replace(anchor, anchor + 'gamevar EH_SKYFIXED 0 0   // MiSTer (patch_ehperf.py): the skybox texture walk done for this level' + nl)
    open(p, 'w', encoding='latin1', newline='').write(s); print('DEFS.CON patched')
else:
    print('DEFS.CON already')

p, s = rw('GAME.CON')
if 'EH_SKYFIXED' in s:
    print('GAME.CON already'); sys.exit(0)
nl = '\r\n' if '\r\n' in s else '\n'
start = s.index('\tsetvar TEMP_SKYBOX2 0' + nl + '\twhilevarvarn TEMP_SKYBOX2 numsectors')
endmark = '\taddvar TEMP_SKYBOX3 1' + nl + '\t}' + nl
end = s.index(endmark, start) + len(endmark)
block = s[start:end]
assert block.count('whilevarvarn') == 2, block.count('whilevarvarn')
new = ('\t// MiSTer (patch_ehperf.py, 2026-11-24): the walk over every sector and wall ran every tic for each skybox' + nl +
       '\t// sprite (9.5 ms a call on the MiSTer: the game at 9 frames a second); 4920 never comes back, so once a level' + nl +
       '\tifvare EH_SKYFIXED 0' + nl + '\t{' + nl + '\tsetvar EH_SKYFIXED 1' + nl + block + '\t}' + nl)
s = s[:start] + new + s[end:]
# a fresh level walks again (the one map, but a new game or a load may rebuild textures)
s = s.rstrip('\r\n') + nl + nl + '// MiSTer (patch_ehperf.py): the skybox texture walk runs once per level' + nl + 'onevent EVENT_ENTERLEVEL' + nl + 'setvar EH_SKYFIXED 0' + nl + 'endevent' + nl
open(p, 'w', encoding='latin1', newline='').write(s); print('GAME.CON patched: skybox walk once per level')
