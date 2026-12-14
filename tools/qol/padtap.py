#!/usr/bin/env python3
"""padtap.py: presses buttons on the MiSTer's own game pad, for menu and start-up tests of the cores.

The events are written into the pad's event device (/dev/input/eventN), so MiSTer Main sees them as that pad's
presses (player 1, its own mapping) and passes them to the core like any other. The pad is found by its USB id
(default 2dc8:6006, the 8BitDo Pro 2 in D-input mode).

  padtap.py [--dev 2dc8:6006] STEP...
  steps: a b x y l r l2 r2 l3 r3 l4 r4 select start home  (a press)
         up down left right                                (the d-pad)
         NAME*ms   holds that long (a*600)      wait:SECONDS   pauses
         shot      a MiSTer screenshot (echo screenshot > /dev/MiSTer_cmd)
The names are the pad's printed labels (8BitDo: A right 0x130, B bottom 0x131, X top 0x133, Y left 0x134).
MiSTer_Tools, WindyCityJess 2026-12-14. Developed with the assistance of AI."""
import os, struct, sys, time, glob

# the 8BitDo Pro 2 (D-input): its buttons as the kernel reports them
BUTTONS = {'a': 0x130, 'b': 0x131, 'r4': 0x132, 'x': 0x133, 'y': 0x134, 'l4': 0x135, 'l': 0x136, 'r': 0x137,
           'l2': 0x138, 'r2': 0x139, 'select': 0x13a, 'start': 0x13b, 'home': 0x13c, 'l3': 0x13d, 'r3': 0x13e}
HAT = {'up': (0x11, -1), 'down': (0x11, 1), 'left': (0x10, -1), 'right': (0x10, 1)}
EV_SYN, EV_KEY, EV_ABS = 0, 1, 3

def find(devid):
    vid, pid = devid.lower().split(':')
    for ev in sorted(glob.glob('/sys/class/input/event*')):
        try:
            v = open(ev + '/device/id/vendor').read().strip(); p = open(ev + '/device/id/product').read().strip()
        except OSError:
            continue
        if v == vid and p == pid:
            return '/dev/input/' + os.path.basename(ev)
    sys.exit('padtap: no pad %s' % devid)

def main(argv):
    devid = '2dc8:6006'
    if len(argv) > 1 and argv[0] == '--dev':
        devid, argv = argv[1], argv[2:]
    fd = os.open(find(devid), os.O_WRONLY)
    def emit(t, c, v):
        now = time.time()
        os.write(fd, struct.pack('llHHi', int(now), int((now % 1) * 1e6), t, c, v))
    def syn():
        emit(EV_SYN, 0, 0)
    for step in argv:
        if step.startswith('wait:'):
            time.sleep(float(step[5:])); continue
        if step == 'shot':
            open('/dev/MiSTer_cmd', 'w').write('screenshot\n'); time.sleep(1.0); continue
        name, _, hold = step.partition('*')
        hold = int(hold) / 1000 if hold else 0.25
        if name in BUTTONS:
            emit(EV_KEY, BUTTONS[name], 1); syn(); time.sleep(hold); emit(EV_KEY, BUTTONS[name], 0); syn()
        elif name in HAT:
            code, value = HAT[name]
            emit(EV_ABS, code, value); syn(); time.sleep(hold); emit(EV_ABS, code, 0); syn()
        else:
            sys.exit('padtap: unknown step ' + step)
        time.sleep(0.25)

if __name__ == '__main__':
    main(sys.argv[1:])
