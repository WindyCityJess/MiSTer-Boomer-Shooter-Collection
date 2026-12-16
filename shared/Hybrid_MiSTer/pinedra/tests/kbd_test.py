#!/usr/bin/env python3
"""A virtual keyboard for OSD tests on the MiSTer (WindyCityJess, 2026-12-13, developed with the assistance of AI):
Main_MiSTer reads every keyboard, so F12 opens the core's OSD and the arrows and Enter walk it.

usage: kbd_test.py "<ms> <key>" ...   keys: f12 up down left right enter esc"""
import fcntl, os, struct, sys, time

UI_SET_EVBIT, UI_SET_KEYBIT, UI_DEV_SETUP, UI_DEV_CREATE = 0x40045564, 0x40045565, 0x405C5503, 0x5501
EV_SYN, EV_KEY = 0, 1
KEYS = {"f12": 88, "up": 103, "down": 108, "left": 105, "right": 106, "enter": 28, "esc": 1}

fd = os.open("/dev/uinput", os.O_WRONLY | os.O_NONBLOCK)
fcntl.ioctl(fd, UI_SET_EVBIT, EV_KEY)
for c in list(KEYS.values()) + [30, 31, 32]:   # a few letters too, so it counts as a keyboard
    fcntl.ioctl(fd, UI_SET_KEYBIT, c)
fcntl.ioctl(fd, UI_DEV_SETUP, struct.pack("HHHH80sI", 3, 0x1234, 0x5678, 1, b"virtual test keyboard", 0))
fcntl.ioctl(fd, UI_DEV_CREATE)
time.sleep(1.5)


def emit(type_, code, value):
    os.write(fd, struct.pack("llHHi", 0, 0, type_, code, value))


steps = sorted((int(a.split()[0]), a.split()[1]) for a in sys.argv[1:])
start = time.monotonic()
for ms, key in steps:
    wait = start + ms / 1000.0 - time.monotonic()
    if wait > 0:
        time.sleep(wait)
    emit(EV_KEY, KEYS[key], 1); emit(EV_SYN, 0, 0)
    time.sleep(0.12)
    emit(EV_KEY, KEYS[key], 0); emit(EV_SYN, 0, 0)
    print(f"{ms} {key} at {time.monotonic() - start:.1f}", flush=True)
time.sleep(1)
