#!/usr/bin/env python3
"""Press keys on $DISPLAY at given times through XTest (ctypes, no packages).
usage: xkeys.py t:keysym[:hold_seconds] ...   e.g. 12:Return 20:Up:5"""
import ctypes, ctypes.util, os, sys, time

x11 = ctypes.CDLL(ctypes.util.find_library('X11') or 'libX11.so.6')
xtst = ctypes.CDLL(ctypes.util.find_library('Xtst') or 'libXtst.so.6')
x11.XOpenDisplay.restype = ctypes.c_void_p
x11.XStringToKeysym.restype = ctypes.c_ulong
x11.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
x11.XFlush.argtypes = [ctypes.c_void_p]
xtst.XTestFakeKeyEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
dpy = x11.XOpenDisplay(os.environ['DISPLAY'].encode())
if not dpy:
    sys.exit('no display')
t0 = time.time()
events = []
for a in sys.argv[1:]:
    p = a.split(':')
    t, name, hold = float(p[0]), p[1], float(p[2]) if len(p) > 2 else 0.15
    code = x11.XKeysymToKeycode(dpy, x11.XStringToKeysym(name.encode()))
    events.append((t, code, 1, name)); events.append((t + hold, code, 0, name))
for t, code, down, name in sorted(events):
    d = t0 + t - time.time()
    if d > 0:
        time.sleep(d)
    xtst.XTestFakeKeyEvent(dpy, code, down, 0); x11.XFlush(dpy)
    print('%.1f %s %s (keycode %d)' % (t, name, 'down' if down else 'up', code), flush=True)
