#!/usr/bin/env python3
"""A virtual 8BitDo Pro 2 in D-input mode (2dc8:6006) for live mapping tests on the MiSTer (WindyCityJess,
2026-12-12, developed with the assistance of AI). gamecontrollerdb knows this pad, so Main_MiSTer maps it exactly
as it maps Jess's real one: its buttons go Main_MiSTer -> core -> hybrid library -> game the same way. The keys are
the real pad's (BTN_SOUTH..BTN_THUMBR, L4 = BTN_Z, R4 = BTN_C as measured 2026-12-08), sticks on X/Y and Z/RZ
(0..255), the d-pad a hat.

usage: pad_8bitdo_test.py "<ms> <control> <hold_ms>" ...
  controls: k130 .. k13e (a key by its code: 130 south-ish .. 13e right stick click), l4 r4 l3 r3 select start lb rb
            lt rt, up down left right (d-pad), lookup lookdown (right stick), fwd (left stick)
"""
import fcntl, os, struct, sys, time

UI_SET_EVBIT, UI_SET_KEYBIT, UI_SET_ABSBIT = 0x40045564, 0x40045565, 0x40045567
UI_DEV_SETUP, UI_ABS_SETUP, UI_DEV_CREATE, UI_DEV_DESTROY = 0x405C5503, 0x401C5504, 0x5501, 0x5502
EV_SYN, EV_KEY, EV_ABS = 0, 1, 3
ABS_X, ABS_Y, ABS_Z, ABS_RZ, ABS_GAS, ABS_BRAKE, ABS_HAT0X, ABS_HAT0Y = 0, 1, 2, 5, 9, 10, 16, 17
# exactly the real pad's capabilities (/proc/bus/input/devices on the SS1, 2026-12-12: KEY=ffff0000 = 0x130..0x13f,
# ABS=30627 = X Y Z RZ GAS BRAKE HAT0X HAT0Y, version 0111): gamecontrollerdb counts buttons (bN) and axes (aN) in
# code order, so a missing one shifts the rest and Main_MiSTer's mapping falls apart
KEYS = {f"k{c:x}": c for c in range(0x130, 0x140)}
KEYS.update({"r4": 0x132, "l4": 0x135, "lb": 0x136, "rb": 0x137, "lt": 0x138, "rt": 0x139, "select": 0x13A,
             "start": 0x13B, "l3": 0x13D, "r3": 0x13E})
AXES = {"up": (ABS_HAT0Y, -1, 0), "down": (ABS_HAT0Y, 1, 0), "left": (ABS_HAT0X, -1, 0),
        "right": (ABS_HAT0X, 1, 0), "lookup": (ABS_RZ, 0, 128), "lookdown": (ABS_RZ, 255, 128),
        "fwd": (ABS_Y, 0, 128), "lt": (ABS_BRAKE, 255, 0), "rt": (ABS_GAS, 255, 0)}
# the real triggers are analog (lefttrigger a5 = BRAKE, righttrigger a4 = GAS); their keys stay as k138 / k139
del KEYS["lt"], KEYS["rt"]

fd = os.open("/dev/uinput", os.O_WRONLY | os.O_NONBLOCK)
fcntl.ioctl(fd, UI_SET_EVBIT, EV_KEY)
fcntl.ioctl(fd, UI_SET_EVBIT, EV_ABS)
for c in range(0x130, 0x140):
    fcntl.ioctl(fd, UI_SET_KEYBIT, c)
for axis, lo, hi, val in ((ABS_X, 0, 255, 128), (ABS_Y, 0, 255, 128), (ABS_Z, 0, 255, 128), (ABS_RZ, 0, 255, 128),
                          (ABS_GAS, 0, 255, 0), (ABS_BRAKE, 0, 255, 0), (ABS_HAT0X, -1, 1, 0), (ABS_HAT0Y, -1, 1, 0)):
    fcntl.ioctl(fd, UI_SET_ABSBIT, axis)
    fcntl.ioctl(fd, UI_ABS_SETUP, struct.pack("HHiiiiii", axis, 0, val, lo, hi, 0, 0, 0))
fcntl.ioctl(fd, UI_DEV_SETUP, struct.pack("HHHH80sI", 3, 0x2dc8, 0x6006, 0x0111, b"8BitDo Pro 2 (virtual test)", 0))
fcntl.ioctl(fd, UI_DEV_CREATE)
time.sleep(1.5)  # Main_MiSTer picks the device up


def emit(type_, code, value):
    os.write(fd, struct.pack("llHHi", 0, 0, type_, code, value))


for axis, val in ((ABS_X, 128), (ABS_Y, 128), (ABS_Z, 128), (ABS_RZ, 128)):
    emit(EV_ABS, axis, val)
emit(EV_SYN, 0, 0)

events = []
for arg in sys.argv[1:]:
    t, name, hold = arg.split()
    events.append((int(t), name, 1))
    events.append((int(t) + int(hold), name, 0))
events.sort()

start = time.monotonic()
for t, name, value in events:
    delay = start + t / 1000.0 - time.monotonic()
    if delay > 0:
        time.sleep(delay)
    print(f"{t} {name} {'down' if value else 'up'}", flush=True)
    if name in KEYS:
        emit(EV_KEY, KEYS[name], value)
    else:
        axis, on, off = AXES[name]
        emit(EV_ABS, axis, on if value else off)
    emit(EV_SYN, 0, 0)
time.sleep(0.5)
fcntl.ioctl(fd, UI_DEV_DESTROY)
os.close(fd)
