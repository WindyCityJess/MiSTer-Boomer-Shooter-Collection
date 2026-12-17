#!/usr/bin/env python3
"""pad_rumble_test.py: pad_8bitdo_test.py with force feedback: the virtual pad also takes rumble (FF_RUMBLE through
uinput) and prints every effect a game sends it, with the time and the strong / weak magnitudes (0..65535), so a
test can see that a game rumbles and how the OSD's Rumble strength line scales it. PAD_SECONDS=<n> keeps the pad
alive that long after the last press (default 0). WindyCityJess, 2026-12-17, developed with the assistance of AI.

The pad itself: a virtual 8BitDo Pro 2 in D-input mode (2dc8:6006) for live mapping tests on the MiSTer (WindyCityJess,
2026-12-12, developed with the assistance of AI). gamecontrollerdb knows this pad, so Main_MiSTer maps it exactly
as it maps Jess's real one: its buttons go Main_MiSTer -> core -> hybrid library -> game the same way. The keys are
the real pad's (BTN_SOUTH..BTN_THUMBR, L4 = BTN_Z, R4 = BTN_C as measured 2026-12-08), sticks on X/Y and Z/RZ
(0..255), the d-pad a hat.

usage: pad_8bitdo_test.py "<ms> <control> <hold_ms>" ...
  controls: k130 .. k13e (a key by its code: 130 south-ish .. 13e right stick click), l4 r4 l3 r3 select start lb rb
            lt rt, up down left right (d-pad), lookup lookdown (right stick), fwd (left stick)
"""
import fcntl, os, select, struct, sys, threading, time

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

fd = os.open("/dev/uinput", os.O_RDWR | os.O_NONBLOCK)
fcntl.ioctl(fd, UI_SET_EVBIT, EV_KEY)
fcntl.ioctl(fd, UI_SET_EVBIT, EV_ABS)
for c in range(0x130, 0x140):
    fcntl.ioctl(fd, UI_SET_KEYBIT, c)
for axis, lo, hi, val in ((ABS_X, 0, 255, 128), (ABS_Y, 0, 255, 128), (ABS_Z, 0, 255, 128), (ABS_RZ, 0, 255, 128),
                          (ABS_GAS, 0, 255, 0), (ABS_BRAKE, 0, 255, 0), (ABS_HAT0X, -1, 1, 0), (ABS_HAT0Y, -1, 1, 0)):
    fcntl.ioctl(fd, UI_SET_ABSBIT, axis)
    fcntl.ioctl(fd, UI_ABS_SETUP, struct.pack("HHiiiiii", axis, 0, val, lo, hi, 0, 0, 0))
# force feedback: FF_RUMBLE (0x50), up to 16 effects; uploads and erases arrive as EV_UINPUT events on this file
EV_FF, EV_UINPUT, FF_RUMBLE, UI_SET_FFBIT = 0x15, 0x0101, 0x50, 0x4004556B
UI_BEGIN_FF_UPLOAD, UI_END_FF_UPLOAD, UI_BEGIN_FF_ERASE, UI_END_FF_ERASE = 0xC06055C8, 0x406055C9, 0xC00C55CA, 0x400C55CB
fcntl.ioctl(fd, UI_SET_EVBIT, EV_FF)
fcntl.ioctl(fd, UI_SET_FFBIT, FF_RUMBLE)
fcntl.ioctl(fd, UI_DEV_SETUP, struct.pack("HHHH80sI", 3, 0x2dc8, 0x6006, 0x0111, b"8BitDo Pro 2 (virtual test)", 16))
fcntl.ioctl(fd, UI_DEV_CREATE)
time.sleep(1.5)  # Main_MiSTer picks the device up


def emit(type_, code, value):
    os.write(fd, struct.pack("llHHi", 0, 0, type_, code, value))


for axis, val in ((ABS_X, 128), (ABS_Y, 128), (ABS_Z, 128), (ABS_RZ, 128)):
    emit(EV_ABS, axis, val)
emit(EV_SYN, 0, 0)

T0 = time.monotonic()
effects = {}
running = True


def ff_reader():
    """Answer the kernel's upload / erase requests (32-bit ARM layout: ff_effect is 44 bytes, the rumble magnitudes
    at offset 16) and print what is uploaded and what is played."""
    while running:
        r, _, _ = select.select([fd], [], [], 0.2)
        if not r:
            continue
        try:
            data = os.read(fd, 16 * 64)
        except OSError:
            continue
        for o in range(0, len(data) - 15, 16):
            _, _, type_, code, value = struct.unpack_from("llHHi", data, o)
            now = time.monotonic() - T0
            if type_ == EV_UINPUT and code == 1:      # UI_FF_UPLOAD
                buf = bytearray(struct.pack("Ii", value & 0xFFFFFFFF, 0) + bytes(88))
                fcntl.ioctl(fd, UI_BEGIN_FF_UPLOAD, buf)
                eff_type, eff_id = struct.unpack_from("Hh", buf, 8)
                strong, weak = struct.unpack_from("HH", buf, 8 + 16)
                effects[eff_id] = (strong, weak)
                print(f"{now:8.2f} rumble effect {eff_id}: strong {strong} weak {weak}", flush=True)
                struct.pack_into("i", buf, 4, 0)
                fcntl.ioctl(fd, UI_END_FF_UPLOAD, buf)
            elif type_ == EV_UINPUT and code == 2:    # UI_FF_ERASE
                buf = bytearray(struct.pack("IiI", value & 0xFFFFFFFF, 0, 0))
                fcntl.ioctl(fd, UI_BEGIN_FF_ERASE, buf)
                struct.pack_into("i", buf, 4, 0)
                fcntl.ioctl(fd, UI_END_FF_ERASE, buf)
            elif type_ == EV_FF and code < 0x50:
                s_, w_ = effects.get(code, (0, 0))
                print(f"{now:8.2f} rumble {'play' if value else 'stop'} effect {code}: strong {s_} weak {w_}", flush=True)


threading.Thread(target=ff_reader, daemon=True).start()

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
time.sleep(0.5 + float(os.environ.get("PAD_SECONDS", "0")))
running = False
time.sleep(0.3)
fcntl.ioctl(fd, UI_DEV_DESTROY)
os.close(fd)
