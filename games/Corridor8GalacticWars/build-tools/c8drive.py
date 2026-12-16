#!/usr/bin/env python3
"""Corridor 8 test tour driver (WindyCityJess, 2026-12-16, developed with the assistance of AI): a virtual
8BitDo Pro 2 (as pad_8bitdo_test.py) that presses on the screens the game reports instead of on a stopwatch.
The game (C8_TEST on) writes "menu <title>" to /tmp/c8test.log each time a menu screen opens, and "map ..." when
the tour's level is ready.
  1. Start on the title until the main menu's line appears (first try at 12 s, then every 3 s, at most 6 times).
  2. A on every new menu screen, 1.2 s after its line, until the tour's "map" line (at most 12 presses; an A is
     repeated after 4 s when no new screen came, for screens that are not menus).
  3. Then fire (R) and next weapon (L2) seven times, as the fixed-time script did.
  --play N instead of 3.: walk, turn, fire and change weapons for N seconds (for recording a demo; the game logs
     the screens with C8_MENULOG=1 then).
usage: c8drive.py [--play N] [log]   (prints what it does; exit 0 when the level was reached, 2 when not)"""
import fcntl, os, struct, sys, time

args = sys.argv[1:]
PLAY, MENUONLY = 0, False
if args[:1] == ["--play"]:
    PLAY = float(args[1]); args = args[2:]
if args[:1] == ["--menu-only"]:   # only Start on the title until the main menu is up
    MENUONLY = True; args = args[1:]
LOG = args[0] if args else "/tmp/c8test.log"
UI_SET_EVBIT, UI_SET_KEYBIT, UI_SET_ABSBIT = 0x40045564, 0x40045565, 0x40045567
UI_DEV_SETUP, UI_ABS_SETUP, UI_DEV_CREATE, UI_DEV_DESTROY = 0x405C5503, 0x401C5504, 0x5501, 0x5502
EV_SYN, EV_KEY, EV_ABS = 0, 1, 3
ABS_X, ABS_Y, ABS_Z, ABS_RZ, ABS_GAS, ABS_BRAKE, ABS_HAT0X, ABS_HAT0Y = 0, 1, 2, 5, 9, 10, 16, 17
KEY_A, KEY_START, KEY_RB = 0x130, 0x13B, 0x137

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
time.sleep(1.5)
t0 = time.monotonic()


def say(msg):
    print(f"{time.monotonic() - t0:6.1f} {msg}", flush=True)


def emit(type_, code, value):
    os.write(fd, struct.pack("llHHi", 0, 0, type_, code, value))
    emit_syn()


def emit_syn():
    os.write(fd, struct.pack("llHHi", 0, 0, EV_SYN, 0, 0))


def press(code, hold=0.2, name=""):
    say(f"press {name or hex(code)}")
    os.write(fd, struct.pack("llHHi", 0, 0, EV_KEY, code, 1)); emit_syn()
    time.sleep(hold)
    os.write(fd, struct.pack("llHHi", 0, 0, EV_KEY, code, 0)); emit_syn()


def trigger_l2(hold=0.2):
    say("press L2")
    os.write(fd, struct.pack("llHHi", 0, 0, EV_ABS, ABS_BRAKE, 255)); emit_syn()
    time.sleep(hold)
    os.write(fd, struct.pack("llHHi", 0, 0, EV_ABS, ABS_BRAKE, 0)); emit_syn()


def lines():
    try:
        with open(LOG, errors="replace") as f:
            return f.read().splitlines()
    except OSError:
        return []


def menus(ls):
    return [l for l in ls if "] menu " in l]


def level(ls):
    return any("] map " in l for l in ls)


for axis, val in ((ABS_X, 128), (ABS_Y, 128), (ABS_Z, 128), (ABS_RZ, 128)):
    os.write(fd, struct.pack("llHHi", 0, 0, EV_ABS, axis, val))
emit_syn()

ok = False
try:
    # 1. the title: Start until the first menu screen is logged
    while time.monotonic() - t0 < 12:
        if menus(lines()):
            break
        time.sleep(0.25)
    for attempt in range(6):
        if menus(lines()):
            break
        press(KEY_START, name="Start")
        end = time.monotonic() + 3
        while time.monotonic() < end and not menus(lines()):
            time.sleep(0.2)
    seen = len(menus(lines()))
    if seen == 0:
        say("no menu screen after Start")
    elif MENUONLY:
        say(f"menu: {menus(lines())[-1].split('] menu ', 1)[1]}")
        ok = True
    else:
        say(f"menu: {menus(lines())[-1].split('] menu ', 1)[1]}")
        # 2. A on every screen until the level
        presses, last = 0, None
        time.sleep(1.2)
        while presses < 12 and not level(lines()):
            press(KEY_A, name="A")
            presses += 1
            end = time.monotonic() + 4
            while time.monotonic() < end:
                ls = lines()
                if level(ls):
                    break
                m = menus(ls)
                if len(m) > seen:
                    seen = len(m)
                    say(f"menu: {m[-1].split('] menu ', 1)[1]}")
                    time.sleep(1.2)
                    break
                time.sleep(0.2)
        ok = level(lines())
        say(f"level {'reached' if ok else 'not reached'} after {presses} A presses")
    # 3. a little play for a demo: forward, a turn, a burst, now and then the next weapon
    if ok and PLAY:
        time.sleep(1.0)
        end, step = time.monotonic() + PLAY, 0
        while time.monotonic() < end:
            say("walk")
            os.write(fd, struct.pack("llHHi", 0, 0, EV_ABS, ABS_Y, 0)); emit_syn()
            time.sleep(2.2)
            os.write(fd, struct.pack("llHHi", 0, 0, EV_ABS, ABS_Y, 128)); emit_syn()
            turn = 255 if step % 3 != 2 else 0
            say("turn")
            os.write(fd, struct.pack("llHHi", 0, 0, EV_ABS, ABS_Z, turn)); emit_syn()
            time.sleep(0.5)
            os.write(fd, struct.pack("llHHi", 0, 0, EV_ABS, ABS_Z, 128)); emit_syn()
            press(KEY_RB, hold=0.6, name="R")
            if step % 2:
                trigger_l2()
            step += 1
            time.sleep(0.3)
    # 3. the weapons
    elif ok and not MENUONLY:
        time.sleep(8)
        for i in range(7):
            press(KEY_RB, hold=0.7, name="R")
            time.sleep(1.3)
            if i < 6:
                trigger_l2()
                time.sleep(1.8)
finally:
    time.sleep(0.5)
    fcntl.ioctl(fd, UI_DEV_DESTROY)
    os.close(fd)
sys.exit(0 if ok else 2)
