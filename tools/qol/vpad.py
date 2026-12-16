#!/usr/bin/env python3
"""vpad.py: a virtual copy of the MiSTer's game pad (uinput), pressed by a script, for menu and start-up tests.

MiSTer Main holds the real pad's event device to itself, so presses written into it never arrive. This makes a
second pad with the same USB id and name (so Main gives it the same button mapping) and presses its buttons.

  vpad.py STEP...      (lookup lookdown lookleft lookright walk back moveleft moveright: the sticks; the steps of padtap.py: a b x y l r l2 r2 l3 r3 l4 r4 select start home, up down left
                        right, NAME*ms, wait:SECONDS, shot)
The 8BitDo Pro 2 in D-input mode is copied: buttons 0x130-0x13e, the d-pad as the hat, both sticks centered.

Which game function a name sends depends on the core's map for this pad. Seen on the SS1 (2026-12-16):
  name    code   CrispyDoom sets (Main's default map)        notes
  a       0x130  Use; Menu OK                                Menu OK in most hybrid ports' menus
  b       0x131  Run (Heretic/Hexen: fly down; with Allow Jumping on, a jump while not flying), by the
                 port's README layout; Menu Back
  r, r2   0x137  Fire
  start   0x13b  the game's menu (Esc)
  select  0x13a  automap
  r3      0x13e  center the view: the priming tap below; in ECWolf's main menu it acts as Back (the quit prompt)
Timing: in the Crispy, Shadow Warrior and Duke menus a d-pad press held 250-300 ms moves two lines; use up*60 /
down*60 (60-80 ms taps are safe everywhere). Presses right after the pad appears can still be lost: give a menu
an extra A, or use tools/qol/qol_step.sh (start / step "STEPS" / stop) to look at the screen between presses.
MiSTer_Tools, WindyCityJess 2026-12-14. Developed with the assistance of AI."""
import fcntl, os, struct, sys, time

BUTTONS = {'a': 0x130, 'b': 0x131, 'r4': 0x132, 'x': 0x133, 'y': 0x134, 'l4': 0x135, 'l': 0x136, 'r': 0x137,
           'l2': 0x138, 'r2': 0x139, 'select': 0x13a, 'start': 0x13b, 'home': 0x13c, 'l3': 0x13d, 'r3': 0x13e}
HAT = {'up': (0x11, -1), 'down': (0x11, 1), 'left': (0x10, -1), 'right': (0x10, 1)}
STICK = {'lookup': (5, 0), 'lookdown': (5, 255), 'lookleft': (2, 0), 'lookright': (2, 255),   # the right stick (Z, RZ)
         'walk': (1, 0), 'back': (1, 255), 'moveleft': (0, 0), 'moveright': (0, 255)}        # the left stick
UI_SET_EVBIT, UI_SET_KEYBIT, UI_SET_ABSBIT = 0x40045564, 0x40045565, 0x40045567
UI_DEV_CREATE, UI_DEV_DESTROY = 0x5501, 0x5502

def make():
    fd = os.open('/dev/uinput', os.O_WRONLY | os.O_NONBLOCK)
    for ev in (1, 3):
        fcntl.ioctl(fd, UI_SET_EVBIT, ev)
    for code in range(0x130, 0x140):
        fcntl.ioctl(fd, UI_SET_KEYBIT, code)
    axes = {0: (0, 255), 1: (0, 255), 2: (0, 255), 5: (0, 255), 9: (0, 255), 10: (0, 255), 0x10: (-1, 1), 0x11: (-1, 1)}
    for a in axes:
        fcntl.ioctl(fd, UI_SET_ABSBIT, a)
    absmax = [0] * 64; absmin = [0] * 64
    for a, (lo, hi) in axes.items():
        absmin[a], absmax[a] = lo, hi
    name = b'8BitDo 8BitDo Pro 2'
    dev = struct.pack('80sHHHHi', name, 3, 0x2dc8, 0x6006, 0x111, 0)
    dev += struct.pack('64i', *absmax) + struct.pack('64i', *absmin) + struct.pack('64i', *([0] * 64)) * 2
    os.write(fd, dev)
    fcntl.ioctl(fd, UI_DEV_CREATE)
    time.sleep(4)   # Main_MiSTer finds the new pad and loads its map: presses before that are lost
    for a in (0, 1, 2, 5):   # the sticks at rest
        emit(fd, 3, a, 128)
    emit(fd, 0, 0, 0)
    return fd

def emit(fd, t, c, v):
    now = time.time()
    os.write(fd, struct.pack('llHHi', int(now), int((now % 1) * 1e6), t, c, v))

def main(argv):
    fd = make()
    try:
        # Main_MiSTer drops the first press of a newly created pad (claude-2f, 2026-12-16): a throwaway tap of R3
        # (the view's centering in the games, nothing in a menu) so the script's first press counts
        if os.environ.get('VPAD_NO_PRIME') is None:
            time.sleep(0.5)
            emit(fd, 1, BUTTONS['r3'], 1); emit(fd, 0, 0, 0); time.sleep(0.1)
            emit(fd, 1, BUTTONS['r3'], 0); emit(fd, 0, 0, 0); time.sleep(0.3)
        for step in argv:
            if step.startswith('wait:'):
                time.sleep(float(step[5:])); continue
            if step == 'shot':
                try:
                    cmd = os.open('/dev/MiSTer_cmd', os.O_WRONLY | os.O_NONBLOCK); os.write(cmd, b'screenshot\n'); os.close(cmd)
                except OSError as e:
                    print('vpad: no screenshot (%s)' % e)
                time.sleep(1.0); continue
            name, _, hold = step.partition('*')
            hold = int(hold) / 1000 if hold else 0.25
            if name in BUTTONS:
                emit(fd, 1, BUTTONS[name], 1); emit(fd, 0, 0, 0); time.sleep(hold); emit(fd, 1, BUTTONS[name], 0); emit(fd, 0, 0, 0)
            elif name in HAT:
                code, value = HAT[name]
                emit(fd, 3, code, value); emit(fd, 0, 0, 0); time.sleep(hold); emit(fd, 3, code, 0); emit(fd, 0, 0, 0)
            elif name in STICK:
                code, value = STICK[name]
                emit(fd, 3, code, value); emit(fd, 0, 0, 0); time.sleep(hold); emit(fd, 3, code, 128); emit(fd, 0, 0, 0)
            else:
                sys.exit('vpad: unknown step ' + step)
            time.sleep(0.25)
    finally:
        fcntl.ioctl(fd, UI_DEV_DESTROY); os.close(fd)

if __name__ == '__main__':
    main(sys.argv[1:])
