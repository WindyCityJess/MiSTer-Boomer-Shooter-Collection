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
    print('GAME.CON already (skybox)')
else:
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

# 2026-12-09: LIGHT_SPRITE (tile 5490) moves 256 units toward -y every tic for 200 tics. From tic 186 on, every light's
# path is past the end of the map (scene.map; spawners 250-257, all STUFF_SPRITE pal 5), and the engine's setsprite then
# finds no sector and walks all 2,503 sectors each tic (127 us a call on the SS1, the costliest actor in VM_Move).
# The light is now removed at the first tic after tic 100 that it is off the map. The tracer (build-tools/
# eh_lightpath.py) shows no light comes back onto the map after tic 100: the same picture. One light (spawner 252)
# crosses a gap at tics 70-77 and re-enters, hence the tic-100 floor.
p, s = rw('DEFS.CON')
if 'EH_LSSECT' not in s:
    nl = '\r\n' if '\r\n' in s else '\n'
    anchor = 'gamevar myz 0 0' + nl
    s = s.replace(anchor, anchor + 'gamevar EH_LSSECT 0 0   // MiSTer (patch_ehperf.py): LIGHT_SPRITE off the map' + nl + 'gamevar EH_LSX 0 0' + nl, 1)
    open(p, 'w', encoding='latin1', newline='').write(s); print('DEFS.CON patched (light)')
p, s = rw('GAME.CON')
if 'EH_LSSECT' not in s:
    nl = '\r\n' if '\r\n' in s else '\n'
    anchor = 'getactor[THISACTOR].y my' + nl + 'subvar my 256' + nl + 'setactor[THISACTOR].y my' + nl
    assert s.count(anchor) == 1, s.count(anchor)
    add = ('// MiSTer (patch_ehperf.py, 2026-12-09): past the end of the map after tic 100 the light never comes back;' + nl +
           '// removed there instead of a full sector walk every tic' + nl +
           'ifvarg COUNTER 100 { getactor[THISACTOR].x EH_LSX setvar EH_LSSECT -1 updatesector EH_LSX my EH_LSSECT ifvarl EH_LSSECT 0 killit }' + nl)
    s = s.replace(anchor, anchor + add, 1)
    open(p, 'w', encoding='latin1', newline='').write(s); print('GAME.CON patched (light)')
else:
    print('GAME.CON already (light)')
