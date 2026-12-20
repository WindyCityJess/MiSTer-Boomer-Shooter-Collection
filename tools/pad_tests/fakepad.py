#!/usr/bin/env python3
"""A pretend 8BitDo pad in D-input mode on the MiSTer (/dev/uinput), to test the back buttons L4 / R4 without a
person at the pad (WindyCityJess, written with AI assistance, 2026-12-08).

The hybrid library's MH_ReadPaddles reads L4 (BTN_Z) and R4 (BTN_C) of any pad with 8BitDo's vendor id 0x2dc8. This
one has that vendor id and product 0xfff0, so Main_MiSTer's button maps of the real pad (2dc8:6006) are not touched.

usage: fakepad.py STEP...      each STEP is  wait:<ms>  or  <button>:<ms>  (pressed that long, then released)
       buttons: l4 r4 a b x y l1 r1 select start l3 r3
       sticks (pushed fully for <ms>): lleft lright lup ldown rleft rright rup rdown
example: fakepad.py wait:3000 l4:300 wait:2000 r4:300
"""
import fcntl, os, struct, sys, time

UI_SET_EVBIT, UI_SET_KEYBIT, UI_SET_ABSBIT = 0x40045564, 0x40045565, 0x40045567
UI_DEV_CREATE, UI_DEV_DESTROY = 0x5501, 0x5502
EV_SYN, EV_KEY, EV_ABS = 0, 1, 3
BUTTONS = {'a': 0x130, 'b': 0x131, 'r4': 0x132, 'x': 0x133, 'y': 0x134, 'l4': 0x135, 'l1': 0x136, 'r1': 0x137,
           'select': 0x13a, 'start': 0x13b, 'l3': 0x13d, 'r3': 0x13e}   # r4 = BTN_C, l4 = BTN_Z
AXES = (0, 1, 3, 4)   # ABS_X, ABS_Y, ABS_RX, ABS_RY
STICKS = {'lleft': (0, 0), 'lright': (0, 255), 'lup': (1, 0), 'ldown': (1, 255),
          'rleft': (3, 0), 'rright': (3, 255), 'rup': (4, 0), 'rdown': (4, 255)}
EVENT = 'llHHi'       # struct input_event on the MiSTer's 32-bit ARM


def emit(fd, typ, code, value):
    os.write(fd, struct.pack(EVENT, 0, 0, typ, code, value))


def main(steps):
    fd = os.open('/dev/uinput', os.O_WRONLY | os.O_NONBLOCK)
    fcntl.ioctl(fd, UI_SET_EVBIT, EV_KEY)
    fcntl.ioctl(fd, UI_SET_EVBIT, EV_ABS)
    for code in BUTTONS.values():
        fcntl.ioctl(fd, UI_SET_KEYBIT, code)
    for a in AXES:
        fcntl.ioctl(fd, UI_SET_ABSBIT, a)
    absmax, absmin = [0] * 64, [0] * 64
    for a in AXES:
        absmax[a], absmin[a] = 255, 0
    # struct uinput_user_dev: name[80], input_id (bustype, vendor, product, version), ff_effects_max, abs arrays
    dev = struct.pack('80sHHHHi', b'fakepad 8BitDo (test)', 0x03, 0x2dc8, 0xfff0, 1, 0)
    dev += struct.pack('64i', *absmax) + struct.pack('64i', *absmin) + struct.pack('64i', *([0] * 64)) * 2
    os.write(fd, dev)
    fcntl.ioctl(fd, UI_DEV_CREATE)
    try:
        for a in AXES:   # sticks centered
            emit(fd, EV_ABS, a, 128)
        emit(fd, EV_SYN, 0, 0)
        for step in steps:
            name, ms = step.split(':')
            if name == 'wait':
                time.sleep(int(ms) / 1000)
                continue
            if name in STICKS:      # a stick pushed fully one way for that long, then centered
                axis, value = STICKS[name]
                print('stick', name, flush=True)
                emit(fd, EV_ABS, axis, value); emit(fd, EV_SYN, 0, 0)
                time.sleep(int(ms) / 1000)
                emit(fd, EV_ABS, axis, 128); emit(fd, EV_SYN, 0, 0)
                continue
            code = BUTTONS[name]
            print('press', name, flush=True)
            emit(fd, EV_KEY, code, 1); emit(fd, EV_SYN, 0, 0)
            time.sleep(int(ms) / 1000)
            emit(fd, EV_KEY, code, 0); emit(fd, EV_SYN, 0, 0)
    finally:
        fcntl.ioctl(fd, UI_DEV_DESTROY)
        os.close(fd)


if __name__ == '__main__':
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    main(sys.argv[1:])
