"""Rise of the Triad on the MiSTer, rottexpr and Taradino (WindyCityJess, written with AI assistance, 2026-12-04; Jess:
"Give all games an aim down the barrel option like AWOL"): a click of R3 aims down the barrel, another click lets
go. While aiming the focal width grows (ChangeFocalWidth: the view zooms in, the shot still goes down the middle)
and the right stick turns and looks at half speed. R3 with Start held stays the quick load. The pad-as-keys code is
patch_rottmister.py's / patch_taradino_mister.py's (rt_in.c), the quick save block patch_rottquicksave.py's: this
runs after both. Idempotent. usage: patch_rottads.py <tree> <src dir: src|rott>"""
import os, sys
root, sub = sys.argv[1], sys.argv[2]
ADS_FOCAL = 107   # on top of the 160 of the plain view: the view 1.67 times closer
p = os.path.join(root, sub, 'rt_in.c')
s = open(p, encoding='latin1', newline='').read(); n = 0
nl = '\r\n' if '\r\n' in s else '\n'

def edit(old, new):
    global s, n
    old, new = old.replace('\n', nl), new.replace('\n', nl)
    marker = next((l for l in new.splitlines() if l.strip() and l not in old and not l.strip().startswith('#')
                   and l.strip().strip('{}();') != ''), None)
    if new in s or (marker and marker in s):
        return
    assert s.count(old) == 1, (old[:60], s.count(old))
    s = s.replace(old, new); n += 1

# the toggle: next to the quick save combo, which takes R3 with Start
edit('''            if ((b == 30 || b == 31) && startHeld && e->type == SDL_JOYBUTTONDOWN)
            {
                combo = 1; mh_pulse(b == 30 ? 0x40 : 0x43);
                return 1;
            }
''', '''            if ((b == 30 || b == 31) && startHeld && e->type == SDL_JOYBUTTONDOWN)
            {
                combo = 1; mh_pulse(b == 30 ? 0x40 : 0x43);
                return 1;
            }
            /* R3 alone aims down the barrel, a toggle (mh_ads; the focal width follows in mh_pad_look)
               (WindyCityJess, 2026-12-04) */
            if (b == 31 && !startHeld)
            {
                if (e->type == SDL_JOYBUTTONDOWN) mh_ads ^= 1;
                return 1;
            }
''')
# the state, before the pad event code
edit('''static int mh_pulse_key = 0, mh_pulse_state = 0;
''', '''static int mh_pulse_key = 0, mh_pulse_state = 0;
/* Aim down the barrel (R3): the focal width ADS_FOCAL wider than the plain view while on, the right stick at half
   speed (WindyCityJess, 2026-12-04) */
static int mh_ads = 0, mh_ads_applied = 0;
extern int focalwidth, iGLOBAL_FOCALWIDTH;
extern void ChangeFocalWidth(int amount);
#define MH_ADS_FOCAL %d
''' % ADS_FOCAL)
# the right stick read: the half speed, and the focal width kept in step with the toggle
edit('''    x = SDL_JoystickGetAxis(mh_joy, 2); y = SDL_JoystickGetAxis(mh_joy, 3);
''', '''    x = SDL_JoystickGetAxis(mh_joy, 2); y = SDL_JoystickGetAxis(mh_joy, 3);
    /* aiming down the barrel: the stick at half speed; the focal width set when the toggle changes, and again
       when the game put the plain one back (a new level) */
    if (mh_ads) { x /= 2; y /= 2; }
    if (mh_ads && (!mh_ads_applied || focalwidth == iGLOBAL_FOCALWIDTH)) { ChangeFocalWidth(MH_ADS_FOCAL); mh_ads_applied = 1; }
    else if (!mh_ads && mh_ads_applied) { if (focalwidth == iGLOBAL_FOCALWIDTH + MH_ADS_FOCAL) ChangeFocalWidth(0); mh_ads_applied = 0; }
''')
if n:
    open(p, 'w', encoding='latin1', newline='').write(s)
print('rt_in.c', 'patched' if n else 'already')
