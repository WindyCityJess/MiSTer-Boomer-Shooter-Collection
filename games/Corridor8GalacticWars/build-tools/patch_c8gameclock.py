"""Corridor 8 on the MiSTer: a tic clock for the game's own timing, so a demo plays back as recorded (2026-12-16;
claude-ac's sync markers showed every demo drifting within 35-105 tics). Game logic that runs once a tic read
totalclock, the real clock, whose relation to the tic count differs between a recording and its playback (frame
timing, when the menu opened): the sector lights' sync blink (corr7eff.c) and c8design.c's power-ups, Camera Eye
patrol, alarm and spot clocks and the exit warning. c8GameClock advances by TICWAITPERFRAME once a tic
(GAM_doMoveThings); c8design.c uses it and saves it after its block (DSN_saveGame), so a snapshot carries it.
Display timing (the report screen's wait, the test tour, on-screen message throttling) stays on totalclock.
WindyCityJess, written with AI assistance, 2026-12-16 (with claude-ac's OK for c8design.c).
Runs before patch_c8rename.py (corr7 names). Idempotent. usage: patch_c8gameclock.py <jfcorr8 tree>"""
import os, re, sys
root = sys.argv[1]
TAG = 'patch_c8gameclock.py'

def load(rel):
    p = os.path.join(root, 'src', rel)
    s = open(p, encoding='latin1', newline='').read()
    return p, s, ('\r\n' if '\r\n' in s else '\n')

p, s, nl = load('corr7gam.c')
if TAG in s:
    print('corr7gam.c already')
else:
    old = 'GAM_doMoveThings(void)' + nl + '{' + nl
    assert s.count(old) == 1
    s = s.replace(old, old + '     c8GameClock+=TICWAITPERFRAME;   // the tic clock (' + TAG + ')' + nl)
    old = 'void' + nl + 'GAM_doMoveThings(void)'
    s = s.replace(old, 'int  c8GameClock;                // the game\'s tic clock (' + TAG + '): its own timing, saved' + nl + nl + old, 1)
    open(p, 'w', encoding='latin1', newline='').write(s)
    print('corr7gam.c patched')

p, s, nl = load('corr7eff.c')
if TAG in s:
    print('corr7eff.c already')
else:
    n = 0
    for fn in ('EFF_doStatusSyncBlinkOn', 'EFF_doStatusSyncBlinkOff'):
        i = s.index(fn + '(short i,short s)')
        j = s.index(nl + '}', i)
        body = s[i:j]
        n += body.count('totalclock')
        s = s[:i] + body.replace('totalclock', 'c8GameClock') + s[j:]
    old = 'void' + nl + 'EFF_doStatusSyncBlinkOn(short i,short s)'
    assert s.count(old) == 1
    s = s.replace(old, 'extern int c8GameClock;   // the sync blink on the tic clock (' + TAG + ')' + nl + nl + old)
    open(p, 'w', encoding='latin1', newline='').write(s)
    print('corr7eff.c patched (%d)' % n)
