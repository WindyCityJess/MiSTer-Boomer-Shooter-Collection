"""Rise of the Triad on the MiSTer, rottexpr and Taradino (WindyCityJess, written with AI assistance, 2026-12-03):
Start + L3 is the quick save (the F6 key), Start + R3 the quick load (F9); Start alone is Esc on its release, and
nothing after a combo, so the menu does not open first. The pad-as-keys code is patch_rottmister.py's /
patch_taradino_mister.py's (rt_in.c): a key pulse is pushed down on one keyboard update and up on the next, so
the game's per-frame polls see it. Runs after those patches; idempotent.
usage: patch_rottquicksave.py <tree> <src dir: src|rott>"""
import os, re, sys
root, sub = sys.argv[1], sys.argv[2]
p = os.path.join(root, sub, 'rt_in.c')
s = open(p, encoding='latin1', newline='').read(); n = 0
nl = '\r\n' if '\r\n' in s else '\n'

def edit(old, new):
    global s, n
    old, new = old.replace('\n', nl), new.replace('\n', nl)
    # applied already when the block's own first line is there (another patch may have edited inside it)
    marker = next((l for l in new.splitlines() if l.strip() and l not in old and not l.strip().startswith('/*')
                   and l.strip() not in ('{', '}')), None)
    if new in s or (marker and marker in s):
        return
    assert s.count(old) == 1, (old[:60], s.count(old))
    s = s.replace(old, new); n += 1

edit('''    case 7: return 0x01;            /* Menu: Esc */
''', '''    case 7: return 0;               /* Menu: Esc on its release (mh_pad_event), unless L3 / R3 was clicked meanwhile */
''')
# the pulse: a key down on one keyboard update, up on the next
edit('''static void mh_push(int k)
{
''', '''/* A key pressed for one keyboard update (mh_pulse_tick, from IN_UpdateKeyboard): Start's Esc on its release, the
   quick save's F6 and the quick load's F9 (WindyCityJess, 2026-12-03) */
static int mh_pulse_key = 0, mh_pulse_state = 0;
static void mh_push(int k);
static void mh_pulse(int k) { if (!mh_pulse_state) { mh_pulse_key = k; mh_pulse_state = 1; } }
static void mh_pulse_tick(void)
{
    if (mh_pulse_state == 1) { mh_push(mh_pulse_key); mh_pulse_state = 2; }
    else if (mh_pulse_state == 2) { mh_push(mh_pulse_key | 0x80); mh_pulse_state = 0; }
}
static void mh_push(int k)
{
''')
edit('''        if (e->type == SDL_JOYBUTTONDOWN)
        {
            int k = mh_button_key(b);
            if (!k || mh_btn_key[b]) return 0;
''', '''        /* Start + L3 is the quick save (F6), Start + R3 the quick load (F9); Start alone is Esc on its release,
           so the menu does not open first (WindyCityJess, 2026-12-03) */
        {
            static int startHeld = 0, combo = 0;
            if (b == 7)
            {
                if (e->type == SDL_JOYBUTTONDOWN) { startHeld = 1; combo = 0; }
                else { startHeld = 0; if (!combo) mh_pulse(0x01); combo = 0; }
                return 1;
            }
            if ((b == 30 || b == 31) && startHeld && e->type == SDL_JOYBUTTONDOWN)
            {
                combo = 1; mh_pulse(b == 30 ? 0x40 : 0x43);
                return 1;
            }
        }
        if (e->type == SDL_JOYBUTTONDOWN)
        {
            int k = mh_button_key(b);
            if (!k || mh_btn_key[b]) return 0;
''')
# IN_UpdateKeyboard, which the two builds indent differently (spaces, tabs)
if 'mh_pulse_tick();   /* MiSTer' not in s:
    m = re.search(r'(?m)^([ \t]*)if \(!queuegotit\)\r?\n[ \t]*IN_PumpEvents\(\);\r?\n', s)
    assert m, 'IN_UpdateKeyboard not found'
    s = s[:m.end()] + m.group(1) + "mh_pulse_tick();   /* MiSTer: the pad's one-update key pulses */" + nl + s[m.end():]
    n += 1
if n:
    open(p, 'w', encoding='latin1', newline='').write(s)
print('rt_in.c', 'patched' if n else 'already')
