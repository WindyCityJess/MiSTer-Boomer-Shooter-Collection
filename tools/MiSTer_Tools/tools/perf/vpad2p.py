#!/usr/bin/env python3
"""vpad2p.py: TWO virtual game pads at once (uinput), for a two-player test on the MiSTer.

Why not two runs of vpad.py: Main_MiSTer (input.cpp) forgets every pad's player number whenever an input device
comes or goes (it scans all devices again) and gives a number back only to a pad it can recognize by its "id",
which is the device's phys and uniq text. A uinput pad made without a phys has an empty id: its number is lost
at the next scan, and the next pad that presses a button gets the lowest free number, player 1. Pads with the SAME
non-empty id are merged into one controller. So this tool:
  - makes both pads first, each with its own phys ("vpad2p/pad1", "vpad2p/pad2"), the same USB id and name as the
    real 8BitDo Pro 2 (so Main uses the same button map for them);
  - waits for Main's scan, then presses R3 twice on pad 1 and then on pad 2: Main numbers pads at their first
    mapped button press, so pad 1 gets the lower player number (VPAD_ORDER=21: pad 2 first, as a cross-check);
  - keeps both pads alive until the last step, then removes them.

  vpad2p.py STEP...    STEP = PAD:NAME[*ms] (PAD 1 or 2; NAME as in vpad.py: a b x y l r l2 r2 l3 r3 select start,
                       up down left right, walk back moveleft moveright, lookup lookdown lookleft lookright),
                       wait:SECONDS, shot
  e.g.  vpad2p.py 1:a wait:1 2:start*300 wait:2 2:walk*2000 wait:1 2:lookright*2000 wait:1 1:back*2000 wait:2

VPAD_PID2=6007 (hex): pad 2 with another USB product id, in case MiSTer.ini pins this pad model to one player
(player_1_controller=...) or keeps a map that differs; Main then uses its default map for pad 2 (Start, A, B, the
d-pad and the left stick are the same; the right stick is not: axes 3 and 4 by default, this pad sends 2 and 5).
The player numbers the two pads get also depend on the real pad: if it holds player 1 already, these become
players 2 and 3. Do not touch the real pad during the test.
MiSTer_Tools, WindyCityJess 2026-12-22. Developed with the assistance of AI."""
import fcntl, os, struct, sys, time

BUTTONS = {'a': 0x130, 'b': 0x131, 'r4': 0x132, 'x': 0x133, 'y': 0x134, 'l4': 0x135, 'l': 0x136, 'r': 0x137,
           'l2': 0x138, 'r2': 0x139, 'select': 0x13a, 'start': 0x13b, 'home': 0x13c, 'l3': 0x13d, 'r3': 0x13e}
HAT = {'up': (0x11, -1), 'down': (0x11, 1), 'left': (0x10, -1), 'right': (0x10, 1)}
STICK = {'lookup': (5, 0), 'lookdown': (5, 255), 'lookleft': (2, 0), 'lookright': (2, 255),
         'walk': (1, 0), 'back': (1, 255), 'moveleft': (0, 0), 'moveright': (0, 255)}
UI_SET_EVBIT, UI_SET_KEYBIT, UI_SET_ABSBIT = 0x40045564, 0x40045565, 0x40045567
UI_SET_PHYS = 0x40000000 | (struct.calcsize('P') << 16) | (ord('U') << 8) | 108      # _IOW('U', 108, char *)
UI_DEV_CREATE, UI_DEV_DESTROY = 0x5501, 0x5502


def emit(fd, t, c, v):
    now = time.time()
    os.write(fd, struct.pack('llHHi', int(now), int((now % 1) * 1e6), t, c, v))


def make(phys, pid=0x6006):
    fd = os.open('/dev/uinput', os.O_WRONLY | os.O_NONBLOCK)
    for ev in (1, 3):
        fcntl.ioctl(fd, UI_SET_EVBIT, ev)
    for code in range(0x130, 0x140):
        fcntl.ioctl(fd, UI_SET_KEYBIT, code)
    axes = {0: (0, 255), 1: (0, 255), 2: (0, 255), 5: (0, 255), 9: (0, 255), 10: (0, 255), 0x10: (-1, 1), 0x11: (-1, 1)}
    for a in axes:
        fcntl.ioctl(fd, UI_SET_ABSBIT, a)
    absmax = [0] * 64
    absmin = [0] * 64
    for a, (lo, hi) in axes.items():
        absmin[a], absmax[a] = lo, hi
    fcntl.ioctl(fd, UI_SET_PHYS, phys.encode() + b'\0')
    dev = struct.pack('80sHHHHi', b'8BitDo 8BitDo Pro 2', 3, 0x2dc8, pid, 0x111, 0)
    dev += struct.pack('64i', *absmax) + struct.pack('64i', *absmin) + struct.pack('64i', *([0] * 64)) * 2
    os.write(fd, dev)
    fcntl.ioctl(fd, UI_DEV_CREATE)
    return fd


def tap(fd, name, hold):
    if name in BUTTONS:
        emit(fd, 1, BUTTONS[name], 1); emit(fd, 0, 0, 0); time.sleep(hold); emit(fd, 1, BUTTONS[name], 0); emit(fd, 0, 0, 0)
    elif name in HAT:
        code, value = HAT[name]
        emit(fd, 3, code, value); emit(fd, 0, 0, 0); time.sleep(hold); emit(fd, 3, code, 0); emit(fd, 0, 0, 0)
    elif name in STICK:
        code, value = STICK[name]
        emit(fd, 3, code, value); emit(fd, 0, 0, 0); time.sleep(hold); emit(fd, 3, code, 128); emit(fd, 0, 0, 0)
    else:
        sys.exit('vpad2p: unknown step name ' + name)


def show_devices():
    """what the kernel lists for the two pads: Main builds its id from the P: (phys) and U: (uniq) lines"""
    try:
        blocks = open('/proc/bus/input/devices').read().split('\n\n')
    except OSError as e:
        print('vpad2p: cannot read /proc/bus/input/devices (%s)' % e)
        return
    for b in blocks:
        if 'vpad2p/' in b or '8BitDo' in b:
            for line in b.splitlines():
                if line[:2] in ('N:', 'P:', 'U:', 'H:', 'I:'):
                    print('vpad2p: ' + line)
            print('vpad2p: --')


def main(argv):
    pads = {}
    try:
        pads[1] = make('vpad2p/pad1')
        pads[2] = make('vpad2p/pad2', int(os.environ.get('VPAD_PID2', '6006'), 16))
        time.sleep(5)          # Main_MiSTer's scan of the new devices and their maps: presses before it are lost
        show_devices()
        for fd in pads.values():
            for a in (0, 1, 2, 5):
                emit(fd, 3, a, 128)
            emit(fd, 0, 0, 0)
        order = (2, 1) if os.environ.get('VPAD_ORDER') == '21' else (1, 2)
        for n in order:        # the first mapped press gives the pad its player number: one pad after the other
            for _ in range(2):
                tap(pads[n], 'r3', 0.1)
                time.sleep(0.4)
            print('vpad2p: pad %d pressed R3 (its player number is given now)' % n)
            time.sleep(0.6)
        sys.stdout.flush()
        for step in argv:
            if step.startswith('wait:'):
                time.sleep(float(step[5:]))
                continue
            if step == 'shot':
                try:
                    cmd = os.open('/dev/MiSTer_cmd', os.O_WRONLY | os.O_NONBLOCK)
                    os.write(cmd, b'screenshot\n')
                    os.close(cmd)
                except OSError as e:
                    print('vpad2p: no screenshot (%s)' % e)
                time.sleep(1.0)
                continue
            which, _, rest = step.partition(':')
            if which not in ('1', '2') or not rest:
                sys.exit('vpad2p: a step is PAD:NAME[*ms], wait:SECONDS or shot, not ' + step)
            name, _, hold = rest.partition('*')
            print('vpad2p: %.2f pad %s %s' % (time.time() % 1000, which, rest))
            sys.stdout.flush()
            tap(pads[int(which)], name, int(hold) / 1000 if hold else 0.25)
            time.sleep(0.25)
    finally:
        for fd in pads.values():
            try:
                fcntl.ioctl(fd, UI_DEV_DESTROY)
            except OSError:
                pass
            os.close(fd)


if __name__ == '__main__':
    main(sys.argv[1:])
