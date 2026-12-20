#!/usr/bin/env python3
"""game_agent.py: a generic play test for a first-person game on the MiSTer (Pinedra core), run on the SS1.

WindyCityJess, 2026-12-19; developed with the assistance of AI.

It plays the way a person would, through a virtual gamepad (the 8BitDo Pro 2 in D-input mode, as Jess's real pad, so
Main_MiSTer maps it the same way), and watches what the game sends back:

  - walks forward (left stick), looks around (right stick);
  - finds enemies on the screen: things that move while the player stands still (the frame the Pinedra core shows,
    read from its memory as pinedra_shot.py does, every 8th pixel), the HUD and the weapon left out;
  - turns onto the biggest moving thing (a turn rate measured from the screen at the start) and fires bursts;
  - records every rumble the game sends to the pad: the virtual pad says it can rumble (FF_RUMBLE), so the hybrid
    library (mister_triggers.c) uploads and plays effects on it like on a real pad;
  - sorts the rumbles: one that starts while the fire button is held or within fire_window_ms after it is gunfire;
    any other is damage taken, confirmed when the HUD's health area changed around it.

usage: game_agent.py PROFILE.json [OUT_DIR]
The profile (JSON) names the menu entry, the core's set name, the buttons, the HUD's areas, the timings; see
games/IonFury/pinedra/agent_ionfury.json. Writes OUT_DIR/events.jsonl, OUT_DIR/summary.json, a few PNGs of the
moments it fired, and copies the game's log when the profile names one.

Before loading the core it waits until the SS1 is free (/tmp/ss1_busy.sh, exit 1 = free), marks it in use
(/tmp/ss1_inuse.agent), and afterwards loads the menu again only while its own core is still loaded.
"""
import fcntl, json, os, select, struct, subprocess, sys, threading, time

sys.path.insert(0, "/media/fat/pinedra")
from pinedra_shot import capture, png  # noqa: E402  (the SS1's copy)

# ---------------------------------------------------------------- the virtual pad (uinput)
UI_SET_EVBIT, UI_SET_KEYBIT, UI_SET_ABSBIT, UI_SET_FFBIT = 0x40045564, 0x40045565, 0x40045567, 0x4004556B
UI_DEV_SETUP, UI_ABS_SETUP, UI_DEV_CREATE, UI_DEV_DESTROY = 0x405C5503, 0x401C5504, 0x5501, 0x5502
# struct uinput_ff_upload on 32-bit ARM: request_id, retval, ff_effect (44 bytes) twice = 96 bytes
UI_BEGIN_FF_UPLOAD, UI_END_FF_UPLOAD = 0xC06055C8, 0x406055C9
UI_BEGIN_FF_ERASE, UI_END_FF_ERASE = 0xC00C55CA, 0x400C55CB
EV_SYN, EV_KEY, EV_ABS, EV_FF, EV_UINPUT = 0, 1, 3, 0x15, 0x0101
UI_FF_UPLOAD, UI_FF_ERASE = 1, 2
FF_RUMBLE, FF_GAIN = 0x50, 0x60
ABS_X, ABS_Y, ABS_Z, ABS_RZ, ABS_GAS, ABS_BRAKE, ABS_HAT0X, ABS_HAT0Y = 0, 1, 2, 5, 9, 10, 16, 17
EVFMT = "llHHi"
EVSIZE = struct.calcsize(EVFMT)
KEYS = {"a": 0x130, "b": 0x131, "r4": 0x132, "x": 0x133, "y": 0x134, "l4": 0x135, "lb": 0x136, "rb": 0x137,
        "lt": 0x138, "rt": 0x139, "select": 0x13A, "start": 0x13B, "l3": 0x13D, "r3": 0x13E}
STICKS = {"lx": ABS_X, "ly": ABS_Y, "rx": ABS_Z, "ry": ABS_RZ}


def now_ms():
    return time.monotonic() * 1000.0


class Pad:
    """The 8BitDo Pro 2 (D-input, 2dc8:6006) with rumble; records each rumble played on it."""

    def __init__(self, log):
        self.log = log
        self.fd = os.open("/dev/uinput", os.O_RDWR | os.O_NONBLOCK)
        fd = self.fd
        for ev in (EV_KEY, EV_ABS, EV_FF):
            fcntl.ioctl(fd, UI_SET_EVBIT, ev)
        for c in range(0x130, 0x140):
            fcntl.ioctl(fd, UI_SET_KEYBIT, c)
        for axis, lo, hi, val in ((ABS_X, 0, 255, 128), (ABS_Y, 0, 255, 128), (ABS_Z, 0, 255, 128),
                                  (ABS_RZ, 0, 255, 128), (ABS_GAS, 0, 255, 0), (ABS_BRAKE, 0, 255, 0),
                                  (ABS_HAT0X, -1, 1, 0), (ABS_HAT0Y, -1, 1, 0)):
            fcntl.ioctl(fd, UI_SET_ABSBIT, axis)
            fcntl.ioctl(fd, UI_ABS_SETUP, struct.pack("HHiiiiii", axis, 0, val, lo, hi, 0, 0, 0))
        fcntl.ioctl(fd, UI_SET_FFBIT, FF_RUMBLE)
        fcntl.ioctl(fd, UI_SET_FFBIT, FF_GAIN)
        fcntl.ioctl(fd, UI_DEV_SETUP, struct.pack("HHHH80sI", 3, 0x2dc8, 0x6006, 0x0111,
                                                  b"8BitDo Pro 2 (virtual test)", 16))
        fcntl.ioctl(fd, UI_DEV_CREATE)
        self.effects = {}          # effect id -> (strong, weak) 0..255
        self.playing = {}          # effect id -> start ms
        self.rumbles = []          # dicts: t (ms), strong, weak, len_ms (None: still on)
        self.lock = threading.Lock()
        self.alive = True
        self.thread = threading.Thread(target=self._reader, daemon=True)
        self.thread.start()
        time.sleep(1.5)            # Main_MiSTer picks the device up
        for axis in (ABS_X, ABS_Y, ABS_Z, ABS_RZ):
            self.emit(EV_ABS, axis, 128)
        self.syn()

    def emit(self, type_, code, value):
        os.write(self.fd, struct.pack(EVFMT, 0, 0, type_, code, value))

    def syn(self):
        self.emit(EV_SYN, 0, 0)

    def key(self, name, down):
        self.emit(EV_KEY, KEYS[name], 1 if down else 0)
        self.syn()

    def stick(self, name, value):
        self.emit(EV_ABS, STICKS[name], max(0, min(255, int(value))))
        self.syn()

    def trigger(self, name, value):
        self.emit(EV_ABS, ABS_GAS if name == "r2" else ABS_BRAKE, max(0, min(255, int(value))))
        self.syn()

    def _reader(self):
        while self.alive:
            try:
                r, _, _ = select.select([self.fd], [], [], 0.2)
            except (OSError, ValueError):
                return
            if not r:
                continue
            try:
                buf = os.read(self.fd, EVSIZE * 32)
            except BlockingIOError:
                continue
            except OSError:
                return
            for off in range(0, len(buf) - EVSIZE + 1, EVSIZE):
                _, _, type_, code, value = struct.unpack_from(EVFMT, buf, off)
                if type_ == EV_UINPUT and code == UI_FF_UPLOAD:
                    self._upload(value)
                elif type_ == EV_UINPUT and code == UI_FF_ERASE:
                    self._erase(value)
                elif type_ == EV_FF and code != FF_GAIN:
                    self._play(code, value)

    def _upload(self, request):
        up = bytearray(96)
        struct.pack_into("I", up, 0, request)
        fcntl.ioctl(self.fd, UI_BEGIN_FF_UPLOAD, up, True)
        etype, eid = struct.unpack_from("Hh", up, 8)
        if etype == FF_RUMBLE:
            strong, weak = struct.unpack_from("HH", up, 8 + 16)
            with self.lock:
                self.effects[eid] = (strong >> 8, weak >> 8)
                if eid in self.playing:     # changed while it plays: a new rumble level
                    self._end(eid)
                    self._start(eid)
        struct.pack_into("i", up, 4, 0)
        fcntl.ioctl(self.fd, UI_END_FF_UPLOAD, up)

    def _erase(self, request):
        er = bytearray(12)
        struct.pack_into("I", er, 0, request)
        fcntl.ioctl(self.fd, UI_BEGIN_FF_ERASE, er, True)
        struct.pack_into("i", er, 4, 0)
        fcntl.ioctl(self.fd, UI_END_FF_ERASE, er)

    def _start(self, eid):
        strong, weak = self.effects.get(eid, (0, 0))
        if strong == 0 and weak == 0:
            return
        t = now_ms()
        self.playing[eid] = t
        self.rumbles.append({"t": t, "strong": strong, "weak": weak, "len_ms": None})
        self.log({"ev": "rumble", "strong": strong, "weak": weak})

    def _end(self, eid):
        t0 = self.playing.pop(eid, None)
        if t0 is None:
            return
        for r in reversed(self.rumbles):
            if r["t"] == t0:
                r["len_ms"] = round(now_ms() - t0)
                break

    def _play(self, eid, value):
        with self.lock:
            if value:
                self._end(eid)
                self._start(eid)
            else:
                self._end(eid)

    def close(self):
        for axis in (ABS_X, ABS_Y, ABS_Z, ABS_RZ):
            self.emit(EV_ABS, axis, 128)
        self.syn()
        time.sleep(0.3)
        self.alive = False
        self.thread.join(1.0)
        fcntl.ioctl(self.fd, UI_DEV_DESTROY)
        os.close(self.fd)


# ---------------------------------------------------------------- the screen
CTRL, WINDOW = 0x31000000, (0x30000000, 0x40000000)


def capture_grid(step, box=(0.0, 0.0, 1.0, 1.0), mem="/dev/mem"):
    """(width, height, rows of sampled 0xAARRGGBB words) of the frame on the screen, or None. As pinedra_shot's
    capture(), but reading only every step-th row (the core's memory is uncached: a whole frame takes long), and
    only inside box (screen fractions x0, y0, x1, y1)."""
    import mmap
    fd = os.open(mem, os.O_RDONLY | os.O_SYNC)
    try:
        ctl = mmap.mmap(fd, 0x3000, mmap.MAP_SHARED, mmap.PROT_READ, offset=CTRL)
        ident, version = struct.unpack_from("<II", ctl, 0x10)
        if ident != 0x52444E50:
            return None
        for _ in range(60):
            w0, w1, w2 = struct.unpack_from("<3Q", ctl, 0x180)
            if (w0 & 0xFFFFFFFF) == 0x46524D50 and not (w2 >> 34) & 1:
                break
            time.sleep(0.004)
        else:
            return None
        width, height, stride = (w1 >> 32) & 0xFFFF, w1 >> 48, w2 & 0xFFFFFFFF
        base = struct.unpack_from("<Q", ctl, 0x2008)[0] >> 32 if version >= 6 else 0
        if not base:
            base = w1 & 0xFFFFFFFF
        if not (0 < width <= 4096 and 0 < height <= 4096 and stride >= 4 * width
                and WINDOW[0] <= base and base + stride * height <= WINDOW[1]):
            return None
        page = mmap.PAGESIZE
        start = base & ~(page - 1)
        span = (base - start + stride * height + page - 1) // page * page
        fb = mmap.mmap(fd, span, mmap.MAP_SHARED, mmap.PROT_READ, offset=start)
        cols = width // step
        c0, c1 = int(box[0] * cols), min(cols, int(box[2] * cols + 0.999))
        r0, r1 = int(box[1] * (height // step)), min(height // step, int(box[3] * (height // step) + 0.999))
        rows = []
        for gy in range(r0, r1):
            o = base - start + (gy * step + step // 2) * stride
            line = memoryview(bytes(fb[o:o + 4 * width])).cast("I")
            rows.append(line[step // 2 + c0 * step:step // 2 + c1 * step:step].tolist())
        return width, height, rows
    finally:
        os.close(fd)


class Frame:
    """The shown frame, sampled on a grid (every `step` pixels): per cell 0xAARRGGBB."""

    def __init__(self, step):
        got = None
        for _ in range(5):
            got = capture_grid(step)
            if got:
                break
            time.sleep(0.05)
        if not got:
            raise RuntimeError("no frame (is a Pinedra core loaded?)")
        self.t = now_ms()
        self.w, self.h, self.cells = got
        self.step = step
        self.cols, self.rows = self.w // step, self.h // step

    def region(self, box):
        """the cells of a box in screen fractions (x0, y0, x1, y1), as one tuple (a fingerprint)."""
        x0, y0, x1, y1 = (int(box[0] * self.cols), int(box[1] * self.rows),
                          int(box[2] * self.cols) + 1, int(box[3] * self.rows) + 1)
        return tuple(v for row in self.cells[y0:y1] for v in row[x0:x1])

    def luma_columns(self, y0, y1):
        """each column's mean brightness over rows y0..y1 (fractions): for the turn rate."""
        r0, r1 = int(y0 * self.rows), int(y1 * self.rows)
        out = []
        for gx in range(self.cols):
            s = 0
            for gy in range(r0, r1):
                v = self.cells[gy][gx]
                s += ((v >> 16) & 255) * 3 + ((v >> 8) & 255) * 6 + (v & 255)
            out.append(s / max(1, r1 - r0))
        return out

    def save(self, path, mark=None):
        """a PNG of the screen now (a whole frame, read again), the target boxed"""
        got = capture()
        if not got:
            return
        w, h, stride, data = got
        self.stride = stride
        if mark is not None:       # a box around the target (cell coordinates -> pixels)
            data = bytearray(data)
            x0, y0, x1, y1 = (mark[0] * self.step, mark[1] * self.step, (mark[2] + 1) * self.step,
                              (mark[3] + 1) * self.step)
            x0, y0, x1, y1 = max(0, x0), max(0, y0), min(self.w - 1, x1), min(self.h - 1, y1)
            green = struct.pack("<I", 0xFF00FF00)
            for x in range(x0, x1 + 1):
                for y in (y0, y1):
                    o = y * self.stride + 4 * x
                    data[o:o + 4] = green
            for y in range(y0, y1 + 1):
                for x in (x0, x1):
                    o = y * self.stride + 4 * x
                    data[o:o + 4] = green
            data = bytes(data)
        with open(path, "wb") as f:
            f.write(png(w, h, stride, data))


def save_screen(path):
    """a PNG of the whole screen now"""
    whole = capture()
    if whole:
        with open(path, "wb") as f:
            f.write(png(*whole))


def cell_diff(a, b):
    return (abs(((a >> 16) & 255) - ((b >> 16) & 255)) + abs(((a >> 8) & 255) - ((b >> 8) & 255))
            + abs((a & 255) - (b & 255)))


def in_boxes(fx, fy, boxes):
    return any(b[0] <= fx <= b[2] and b[1] <= fy <= b[3] for b in boxes)


def find_mover(f1, f2, prof):
    """the biggest group of cells that changed between two frames of a still player, outside the ignored areas.
    Returns (center x as -0.5..0.5, size in cells, box in cells, share of the screen that changed) or None."""
    thr = prof.get("diff_threshold", 70)
    ignore = prof.get("ignore_regions", [])
    cols, rows = f1.cols, f1.rows
    moving = [[False] * cols for _ in range(rows)]
    count = usable = 0
    for gy in range(rows):
        fy = (gy + 0.5) / rows
        r1, r2 = f1.cells[gy], f2.cells[gy]
        for gx in range(cols):
            if in_boxes((gx + 0.5) / cols, fy, ignore):
                continue
            usable += 1
            if cell_diff(r1[gx], r2[gx]) > thr:
                moving[gy][gx] = True
                count += 1
    share = count / max(1, usable)
    if share > prof.get("max_change_share", 0.35):   # the whole view changed: still moving, a flash, a cut
        return None, share
    seen = [[False] * cols for _ in range(rows)]
    comps = []
    for gy in range(rows):
        for gx in range(cols):
            if not moving[gy][gx] or seen[gy][gx]:
                continue
            stack, cells = [(gx, gy)], []
            seen[gy][gx] = True
            while stack:
                x, y = stack.pop()
                cells.append((x, y))
                for nx, ny in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1), (x + 1, y + 1), (x - 1, y - 1),
                               (x + 1, y - 1), (x - 1, y + 1)):
                    if 0 <= nx < cols and 0 <= ny < rows and moving[ny][nx] and not seen[ny][nx]:
                        seen[ny][nx] = True
                        stack.append((nx, ny))
            comps.append(cells)
    # the biggest group that looks like an enemy: enough cells; standing on the floor (its lower edge below the eye
    # line: min_bottom, a fraction of the height; the view's middle in a game that looks level); filling its box
    # (min_density: a scrolling sign or water light on a ceiling changes in scattered cells, above the eye line)
    best = box = None
    for cells in sorted(comps, key=len, reverse=True):
        if len(cells) < prof.get("min_cells", 5):
            break
        xs = [c[0] for c in cells]
        ys = [c[1] for c in cells]
        b = (min(xs), min(ys), max(xs), max(ys))
        if (b[3] + 1) / float(rows) < prof.get("min_bottom", 0.0):
            continue
        if len(cells) / float((b[2] - b[0] + 1) * (b[3] - b[1] + 1)) < prof.get("min_density", 0.0):
            continue
        best, box = cells, b
        break
    if best is None:
        return None, share
    cx = (sum(c[0] for c in best) / float(len(best)) + 0.5) / cols - 0.5
    return (cx, len(best), box), share


class Shifted:
    """a stored frame moved s columns (s > 0: its content shifted left, as after a turn to the right), the columns it
    has no picture for taken from `fill` (the frame it is compared with: no difference there)"""

    def __init__(self, stored, fill, s):
        self.cols, self.rows = stored.cols, stored.rows
        self.cells = []
        for gy in range(self.rows):
            src, alt = stored.cells[gy], fill.cells[gy]
            self.cells.append([src[gx + s] if 0 <= gx + s < self.cols else alt[gx] for gx in range(self.cols)])


def best_shift(a, b, limit):
    """the shift s (columns) for which b[i] ~ a[i + s] fits best: the view's horizontal movement between frames."""
    n = len(a)
    best, best_err = 0, None
    for s in range(-limit, limit + 1):
        err = cnt = 0
        for i in range(n):
            j = i + s
            if 0 <= j < n:
                err += abs(b[i] - a[j])
                cnt += 1
        if cnt < n // 2:
            continue
        err /= cnt
        if best_err is None or err < best_err:
            best, best_err = s, err
    return best, best_err


# ---------------------------------------------------------------- the HUD's health
class HealthWatch:
    """The HUD's health area, read about ten times a second on its own thread (a few rows of the frame: cheap). A hit
    is a change of that area that holds for `hold` samples (a blink or a face's animation that comes back is not):
    its time is the first changed sample's."""

    def __init__(self, box, log, every_ms=100, hold=2, step=4, out=None, pngs=0, lit=110, name="hit", color=None):
        self.box, self.log, self.every, self.hold, self.step = box, log, every_ms / 1000.0, hold, step
        self.out, self.pngs, self.name, self.color = out, pngs, name, color
        self.lit = lit * 10        # the luma (0..255) above which a cell counts as a lit part of a digit
        self.hits = []             # ms of each change
        self.samples = 0
        self.stop = threading.Event()
        self.thread = threading.Thread(target=self._run, daemon=True)
        self.thread.start()

    def _run(self):
        steady = cand = None
        cand_t, cand_n = 0.0, 0
        while not self.stop.is_set():
            got = capture_grid(self.step, self.box)
            if got:
                # the digits' shape, not their colors: a tint of the whole screen (a pickup's flash, the haze
                # under water) changes every color, but a bright digit stays brighter than its background
                if self.color:              # the digits' own color (r_min, rb_min: red above blue, b_max)
                    rmin, rbmin, bmax = self.color
                    fp = tuple(((v >> 16) & 255) > rmin and ((v >> 16) & 255) - (v & 255) > rbmin
                               and (v & 255) < bmax for row in got[2] for v in row)
                else:
                    fp = tuple(((v >> 16) & 255) * 3 + ((v >> 8) & 255) * 6 + (v & 255) > self.lit
                               for row in got[2] for v in row)
                t = now_ms()
                self.samples += 1
                if steady is None:
                    steady = fp
                elif fp == steady:
                    cand, cand_n = None, 0
                elif fp == cand:
                    cand_n += 1
                    if cand_n >= self.hold:
                        self.hits.append(cand_t)
                        self.log({"ev": "health_change" if self.name == "hit" else self.name})
                        steady, cand, cand_n = fp, None, 0
                        if self.out and len(self.hits) <= self.pngs:   # what the screen showed then
                            save_screen(os.path.join(self.out, "%s_%02d.png" % (self.name, len(self.hits))))
                else:
                    cand, cand_t, cand_n = fp, t, 1
                    if self.hold <= 1:
                        self.hits.append(cand_t)
                        steady, cand, cand_n = fp, None, 0
            self.stop.wait(self.every)

    def close(self):
        self.stop.set()
        self.thread.join(1.0)


# ---------------------------------------------------------------- the run
class Agent:
    def __init__(self, prof, out):
        self.p = prof
        self.out = out
        os.makedirs(out, exist_ok=True)
        self.t0 = now_ms()
        self.events = open(os.path.join(out, "events.jsonl"), "w")
        self.elock = threading.Lock()
        self.fires = []            # (start ms, end ms) of each fire press
        self.watch = None          # HealthWatch, from the start of play
        self.hits_seen = 0
        self.memory = []           # (frame, its column brightness): the last pictures from where the player stands
        self.appeared_count = 0
        self.kills_logged = None   # kills the game's log names (kill_log_pattern)
        self.enemy_hits_logged = None  # and hits on enemies (hit_log_pattern)
        self.last_frame = None     # the last look's frame: frozen detection
        self.blocked = 0
        self.return_fire = 0
        self.targets = 0
        self.scenery = 0
        self.respawns = 0
        self.look_ms = []
        self.shots_saved = 0
        self.turn_ms_per_screen = prof.get("turn_ms_per_screen", 500.0)
        self.pad = None

    def log(self, rec):
        rec = dict(rec)
        rec["t"] = round(now_ms() - self.t0)
        with self.elock:
            self.events.write(json.dumps(rec) + "\n")
            self.events.flush()

    # -- controls
    def hold_stick(self, name, value, ms):
        self.pad.stick(name, value)
        time.sleep(ms / 1000.0)
        self.pad.stick(name, 128)

    def fire_burst(self):
        b = self.p["fire"]
        for _ in range(self.p.get("burst", 3)):
            t = now_ms()
            if b in ("r2", "l2"):
                self.pad.trigger(b, 255)
            else:
                self.pad.key(b, True)
            time.sleep(self.p.get("fire_hold_ms", 120) / 1000.0)
            if b in ("r2", "l2"):
                self.pad.trigger(b, 0)
            else:
                self.pad.key(b, False)
            self.fires.append((t, now_ms()))
            time.sleep(self.p.get("fire_gap_ms", 150) / 1000.0)
        self.log({"ev": "fire", "presses": self.p.get("burst", 3)})

    def turn(self, frac):
        """turn by frac of the screen's width (+ right)."""
        ms = min(self.p.get("max_turn_ms", 400), abs(frac) * self.turn_ms_per_screen)
        if ms < 15:
            return
        defl = self.p.get("turn_deflection", 127)
        self.hold_stick("rx", 128 + defl if frac > 0 else 128 - defl, ms)
        time.sleep(self.p.get("settle_ms", 250) / 1000.0)

    def walk(self):
        """forward; then whether the view changed: a wall or a shut door in front leaves it as it was. Blocked:
        the use button (a door opens), and when blocked twice running a turn away (a quarter to half a screen)."""
        before = self.frame()
        self.hold_stick("ly", 0, self.p.get("walk_ms", 600))
        time.sleep(0.2)
        after = self.frame()
        thr = self.p.get("diff_threshold", 70)
        changed = sum(1 for r1, r2 in zip(before.cells, after.cells) for a, b in zip(r1, r2)
                      if cell_diff(a, b) > thr) / float(before.cols * before.rows)
        blocked = changed < self.p.get("blocked_change", 0.06)
        self.log({"ev": "walk", "ms": self.p.get("walk_ms", 600), "changed": round(changed, 3), "blocked": blocked})
        if not blocked:
            self.blocked = 0
            self.memory.clear()             # another place: the pictures kept no longer fit
            return
        self.blocked += 1
        if self.p.get("use"):                   # open what is in front (a door, a switch)
            self.pad.key(self.p["use"], True)
            time.sleep(0.1)
            self.pad.key(self.p["use"], False)
            time.sleep(0.6)
        if self.blocked >= 2:
            self.turn((0.25 + 0.25 * (self.blocked % 2)) * (1 if (self.blocked // 2) % 2 else -1))

    def center_view(self):
        """the view level again: the game's center-view button, or the right stick back the other way"""
        if self.p.get("center_view"):
            self.pad.key(self.p["center_view"], True)
            time.sleep(0.12)
            self.pad.key(self.p["center_view"], False)
            time.sleep(0.4)

    def frame(self):
        return Frame(self.p.get("grid", 8))

    def calibrate(self):
        """the turn rate from the screen: a turn of known length, the view's shift measured on the upper band."""
        band = self.p.get("calibration_band", [0.1, 0.55])
        ms = self.p.get("calibration_turn_ms", 120)
        rates = []
        for direction in (1, -1, 1, -1, 1, -1):
            if len(rates) >= 2:
                break
            a = self.frame()
            self.hold_stick("rx", 128 + direction * self.p.get("turn_deflection", 127), ms)
            time.sleep(self.p.get("settle_ms", 250) / 1000.0)
            b = self.frame()
            ca, cb = a.luma_columns(*band), b.luma_columns(*band)
            lim = a.cols // 3
            s, err = best_shift(ca, cb, lim)
            if abs(s) >= lim:      # at the search's edge: no real match (too long a turn, or a plain view)
                err = 0
            # the view turned right: the picture moved left, b[i] ~ a[i + s] with s > 0
            rate = ms * a.cols / abs(s) if s else 0
            if s * direction > 0 and err and self.p.get("min_turn_rate", 100) <= rate <= self.p.get("max_turn_rate", 2500):
                rates.append(rate)
            self.log({"ev": "calibrate", "dir": direction, "shift_cols": s, "err": round(err or 0, 1),
                      "cols": a.cols})
            if not err:            # two identical frames: nothing shown moves yet (a fade, a load)
                time.sleep(2.0)
        if rates:
            self.turn_ms_per_screen = sum(rates) / len(rates)
        self.log({"ev": "turn_rate", "ms_per_screen": round(self.turn_ms_per_screen)})

    def look(self, prof=None):
        """stand still and look for an enemy: something that changes between frames AND moves about. Three frames;
        the change between the first two and between the last two: scenery animation (a sign's scrolling text, a
        screen, flickering lights) changes in the same place, an enemy's change moves (walking, falling) or grows
        and shrinks (its animation frames). Returns (find or None, last frame, changed share)."""
        time.sleep(self.p.get("settle_ms", 250) / 1000.0)
        gap = self.p.get("look_gap_ms", 150) / 1000.0
        t = now_ms()
        f1 = self.frame()
        self.look_ms.append(round(now_ms() - t))       # one frame's capture
        time.sleep(gap)
        f2 = self.frame()
        time.sleep(gap)
        f3 = self.frame()
        prof = prof or self.p
        self.last_look = (f1, f2, f3)
        a, share = find_mover(f1, f2, prof)
        b, share2 = find_mover(f2, f3, prof)
        if a is None or b is None:
            return None, f3, max(share, share2)
        (cxa, na, boxa), (cxb, nb, boxb) = a, b
        cya, cyb = (boxa[1] + boxa[3]) / 2.0, (boxb[1] + boxb[3]) / 2.0
        moved = abs(cxa - cxb) * f1.cols + abs(cya - cyb)          # in cells
        grew = abs(na - nb) / float(max(na, nb))
        if moved < self.p.get("min_move_cells", 1.0) and grew < self.p.get("min_size_change", 0.35):
            self.scenery += 1
            self.log({"ev": "scenery", "x": round(cxb, 3), "cells": nb, "box": boxb, "moved": round(moved, 2),
                      "grew": round(grew, 2)})
            return None, f3, share2
        return b, f3, share2

    def appeared(self):
        """something that is in view now and was not in an earlier picture of the same view from this spot, and
        does not change between the look's last two frames: an enemy standing still (one that shoots from where it
        stands). The last pictures from where the player stands are kept (a walk that moved clears them); the one
        that lines up best with the view (column brightness, up to a third of the screen sideways) is compared,
        when it lines up well (match_err). Returns the find or None."""
        if not self.p.get("still_enemies", True) or not getattr(self, "last_look", None):
            return None
        f1, f2, f3 = self.last_look
        band = self.p.get("calibration_band", [0.1, 0.55])
        lim = max(2, f3.cols // 3)
        cols3 = f3.luma_columns(*band)
        best = None
        for old, oldcols in self.memory:
            s, err = best_shift(oldcols, cols3, lim)
            if err is not None and abs(s) < lim and (best is None or err < best[2]):
                best = (old, s, err)
        self.memory.append((f3, cols3))
        del self.memory[:-self.p.get("memory_pictures", 10)]
        if best is None or best[2] > self.p.get("match_err", 60):
            return None
        stored, s, err = best
        found, share = find_mover(Shifted(stored, f3, s), f3, self.p)
        self.log({"ev": "memory", "shift": s, "err": round(err, 1), "changed": round(share, 3),
                  "found": found is not None})
        if found is None:
            return None
        cx, size, box = found
        # still now: few of its cells change between the last two frames (scenery animation changes all the time)
        thr = self.p.get("diff_threshold", 70)
        moving = sum(1 for gy in range(box[1], box[3] + 1) for gx in range(box[0], box[2] + 1)
                     if cell_diff(f2.cells[gy][gx], f3.cells[gy][gx]) > thr)
        area = (box[2] - box[0] + 1) * (box[3] - box[1] + 1)
        if moving > self.p.get("still_max_moving", 0.3) * area:
            self.log({"ev": "appeared_animated", "x": round(cx, 3), "cells": size, "box": box})
            return None
        self.appeared_count += 1
        self.log({"ev": "appeared", "x": round(cx, 3), "cells": size, "box": box, "shift": s})
        return found

    def play(self, seconds):
        end = now_ms() + seconds * 1000.0
        misses = 0
        scan_dir = 1
        scans = 0
        if self.p.get("walk_first_ms"):     # the way the level starts facing is usually the way on
            self.log({"ev": "walk_first", "ms": self.p["walk_first_ms"]})
            self.hold_stick("ly", 0, self.p["walk_first_ms"])
        frozen = 0
        next_view, views = now_ms(), 0
        while now_ms() < end:
            if self.p.get("view_png_s") and now_ms() >= next_view and views < 20:
                views += 1
                next_view = now_ms() + self.p["view_png_s"] * 1000.0
                save_screen(os.path.join(self.out, "view_%02d.png" % views))
            if corename() != self.p["core_name"]:
                raise RuntimeError("the core went away (CORENAME %r)" % corename())
            found, f, share = self.look()
            if found is None:
                found = self.appeared()
            pitched = False
            hits = len(self.watch.hits) if self.watch else 0
            if found is None and hits > self.hits_seen and self.p.get("under_fire", True):
                # hit, and nothing in view: the attacker is above or below the view. Look up (and down) for it;
                # with nothing found either way, fire a burst anyway (a game's auto-aim may find it)
                for direction, stick in ((("up", 0), ("down", 255)) if self.p.get("pitch_search", True) else ()):
                    self.log({"ev": "under_fire", "look": direction})
                    self.memory.clear()
                    self.hold_stick("ry", stick, self.p.get("pitch_ms", 350))
                    found, f, share = self.look(dict(self.p, min_bottom=0.0))
                    if found is not None:
                        pitched = True
                        break
                    self.hold_stick("ry", 255 - stick, self.p.get("pitch_ms", 350))
                if found is None and self.p.get("return_fire", True):
                    self.log({"ev": "return_fire"})
                    self.return_fire += 1
                    self.fire_burst()
            self.hits_seen = len(self.watch.hits) if self.watch else 0
            # frozen: what the player did since the last look (a turn, a walk) left the picture exactly as it was
            if self.last_frame is not None and found is None:
                same = sum(1 for r1, r2 in zip(self.last_frame.cells, f.cells) for a, b in zip(r1, r2)
                           if cell_diff(a, b) > self.p.get("diff_threshold", 70))
                frozen = frozen + 1 if same == 0 else 0
            else:
                frozen = 0
            self.last_frame = f
            if frozen >= self.p.get("frozen_looks", 4) and self.p.get("respawn") and self.respawns < self.p.get(
                    "max_respawns", 3):
                # nothing changes though the player walks and turns: a death screen ("press use to continue")
                self.respawns += 1
                self.log({"ev": "respawn", "n": self.respawns})
                self.memory.clear()
                self.pad.key(self.p["respawn"], True)
                time.sleep(0.15)
                self.pad.key(self.p["respawn"], False)
                time.sleep(self.p.get("respawn_wait_s", 4))
                frozen = 0
                continue
            if frozen >= self.p.get("frozen_looks", 4) * 2:   # and still nothing: the game ended or hangs
                raise RuntimeError("the picture stopped changing (the game ended or hangs?)")
            if found is None:
                misses += 1
                if misses % self.p.get("walk_every", 2) == 0:
                    self.walk()
                else:
                    # a sweep back and forth (sweep_steps each way): the same views come round again, where
                    # the pictures kept show what appeared since (appeared())
                    self.log({"ev": "scan", "dir": scan_dir, "changed": round(share, 3)})
                    self.turn(scan_dir * self.p.get("scan_step", 0.3))
                    scans += 1
                    if scans % self.p.get("sweep_steps", 3) == 0:
                        scan_dir = -scan_dir
                continue
            cx, size, box = found
            self.targets += 1
            self.log({"ev": "target", "x": round(cx, 3), "cells": size, "box": box, "changed": round(share, 3)})
            if abs(cx) > self.p.get("center_tolerance", 0.07):
                self.turn(cx)
                found2, f, share = self.look()
                if found2 is None:
                    # turned onto it and it stopped moving (an enemy stands still to shoot): fire where it was
                    self.log({"ev": "lost", "fire": bool(self.p.get("fire_on_lost", True))})
                    if self.p.get("fire_on_lost", True):
                        self.fire_burst()
                        time.sleep(self.p.get("after_fire_ms", 600) / 1000.0)
                    continue
                cx, size, box = found2
                self.log({"ev": "target", "x": round(cx, 3), "cells": size, "box": box, "after_turn": True})
                if abs(cx) > self.p.get("center_tolerance", 0.07) * 2:
                    self.turn(cx)
            if self.shots_saved < self.p.get("save_pngs", 6):
                self.shots_saved += 1
                f.save(os.path.join(self.out, "target_%02d.png" % self.shots_saved), box)
            self.fire_burst()
            if pitched:
                self.center_view()
            misses = 0
            time.sleep(self.p.get("after_fire_ms", 600) / 1000.0)   # a pause: damage rumbles stand apart

    # -- the report
    def classify(self):
        """gunfire: a rumble that starts while the fire button is held or within fire_window_ms after; damage: one
        that starts around a hit the HUD showed (hit_window_ms before to 250 ms after the health area changed: the
        game rumbles in the same tic it takes the health, the HUD shows it a frame or two later); other: the
        level's own rumbles (machinery, a quake)."""
        win = self.p.get("fire_window_ms", 250)
        hb = self.p.get("hit_window_ms", 400)
        hits = self.watch.hits if self.watch else []
        out = []
        for r in self.pad.rumbles:
            t = r["t"]
            if any(s - 30 <= t <= e + win for s, e in self.fires):
                kind = "gunfire"
            elif any(h - hb <= t <= h + 250 for h in hits):
                kind = "damage"
            else:
                kind = "other"
            out.append({"t": round(t - self.t0), "strong": r["strong"], "weak": r["weak"], "len_ms": r["len_ms"],
                        "kind": kind})
        return out

    def summary(self, launched_ok, note):
        rum = self.classify()
        gun = [r for r in rum if r["kind"] == "gunfire"]
        dmg = [r for r in rum if r["kind"] == "damage"]
        other = [r for r in rum if r["kind"] == "other"]
        s = {
            "profile": self.p.get("name"), "launched": launched_ok, "note": note,
            "turn_ms_per_screen": round(self.turn_ms_per_screen),
            "targets_seen": self.targets, "still_targets": self.appeared_count, "return_fire_bursts": self.return_fire, "scenery_rejected": self.scenery, "respawns": self.respawns,
            "capture_ms_median": sorted(self.look_ms)[len(self.look_ms) // 2] if self.look_ms else None,
            "fire_presses": len(self.fires), "kills_logged": self.kills_logged,
            "enemy_hits_logged": self.enemy_hits_logged,
            "rumbles": len(rum), "gunfire_rumbles": len(gun), "damage_rumbles": len(dmg),
            "other_rumbles": len(other),
            "hud_hits": len(self.watch.hits) if self.watch else None,
            "hud_samples": self.watch.samples if self.watch else None,
            "hud_hits_with_rumble": sum(1 for h in (self.watch.hits if self.watch else [])
                                        if any(h - self.p.get("hit_window_ms", 400) <= r["t"] + self.t0 <= h + 250
                                               for r in dmg)),
            "hud_hit_times": [round(h - self.t0) for h in (self.watch.hits if self.watch else [])],
            "fire_presses_with_rumble": sum(1 for s_, e in self.fires
                                            if any(s_ - 30 <= r["t"] + self.t0 <= e + self.p.get("fire_window_ms", 250)
                                                   for r in gun)),
            "gunfire_strength": sorted({(r["strong"], r["weak"]) for r in gun}),
            "damage_strength": sorted({(r["strong"], r["weak"]) for r in dmg}),
            "rumble_list": rum,
        }
        with open(os.path.join(self.out, "summary.json"), "w") as f:
            json.dump(s, f, indent=1)
        return s


def keep_priority(stop):
    """Pinedra's daemon puts every program it did not start at SCHED_IDLE while a game runs: put ours back."""
    while not stop.is_set():
        try:
            for tid in os.listdir("/proc/self/task"):
                try:
                    os.sched_setscheduler(int(tid), os.SCHED_OTHER, os.sched_param(0))
                except OSError:
                    pass
        except OSError:
            pass
        stop.wait(1.0)


def corename():
    try:
        return open("/tmp/CORENAME").read().strip()
    except OSError:
        return ""


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    prof = json.load(open(sys.argv[1]))
    out = sys.argv[2] if len(sys.argv) > 2 else "/tmp/game_agent/" + prof.get("name", "game")
    stop = threading.Event()
    threading.Thread(target=keep_priority, args=(stop,), daemon=True).start()

    # the SS1 free? (ss1_busy.sh: exit 1 = free). Then the marker, and the check again 4 s later: another session
    # that checked in the same moment set its own marker meanwhile (seen 2026-12-19); then both back off
    def ss1_free():
        return subprocess.call(["sh", "/tmp/ss1_busy.sh", "agent"], stdout=subprocess.DEVNULL,
                               env=dict(os.environ, PAD_SECONDS="0")) == 1
    for _ in range(prof.get("wait_free_tries", 60)):
        if ss1_free():
            open("/tmp/ss1_inuse.agent", "w").close()
            time.sleep(4)
            if ss1_free():
                break
            os.remove("/tmp/ss1_inuse.agent")
        time.sleep(10)
    else:
        print("the SS1 stayed busy")
        return 1
    import glob
    saves_before = {f for g in prof.get("save_globs", []) for f in glob.glob(g)}

    env_file, kept = prof.get("env_file"), None
    agent = Agent(prof, out)
    launched, note = False, ""
    try:
        if env_file:
            if os.path.exists(env_file):
                kept = env_file + ".agent_kept"
                os.rename(env_file, kept)
            with open(env_file, "w") as f:
                f.write("\n".join(prof.get("env_lines", [])) + "\n")
        agent.pad = Pad(agent.log)          # before the core: as a connected pad
        agent.log({"ev": "load", "mgl": prof["mgl"]})
        with open("/dev/MiSTer_cmd", "w") as f:
            f.write("load_core %s\n" % prof["mgl"])
        t_end = time.time() + prof.get("core_timeout_s", 40)
        while time.time() < t_end and corename() != prof["core_name"]:
            time.sleep(0.5)
        if corename() != prof["core_name"]:
            note = "the core did not load (CORENAME %r)" % corename()
            return 1
        launched = True
        time.sleep(prof.get("settle_s", 50))   # the game into its level
        for step in prof.get("start_presses", []):  # e.g. a press past a "Press any key" screen
            agent.pad.key(step, True)
            time.sleep(0.12)
            agent.pad.key(step, False)
            time.sleep(0.8)
        agent.calibrate()
        if prof.get("health_region"):       # from here: the level's fade-in (the HUD appearing) is over
            agent.watch = HealthWatch(prof["health_region"], agent.log, prof.get("health_every_ms", 100),
                                      out=out, pngs=prof.get("hit_pngs", 4), lit=prof.get("health_lit", 110),
                                      step=prof.get("health_step", 4),
                                      color=prof.get("health_color"))
        agent.play(prof.get("play_s", 90))
        note = "played"
    except Exception as e:   # noqa: BLE001  (the report is still written)
        note = "error: %r" % (e,)
        agent.log({"ev": "error", "what": repr(e)})
    finally:
        if agent.watch:
            agent.watch.close()
        if agent.pad:
            agent.pad.close()
        if prof.get("game_log"):
            subprocess.call(["cp", prof["game_log"], out])
            if prof.get("kill_log_pattern"):    # a game that logs its kills (a test build): count them
                import re
                try:
                    text = open(os.path.join(out, os.path.basename(prof["game_log"])), errors="replace").read()
                    agent.kills_logged = len(re.findall(prof["kill_log_pattern"], text))
                    if prof.get("hit_log_pattern"):
                        agent.enemy_hits_logged = len(re.findall(prof["hit_log_pattern"], text))
                except OSError:
                    pass
        if corename() == prof["core_name"]:
            with open("/dev/MiSTer_cmd", "w") as f:
                f.write("load_core /media/fat/menu.rbf\n")
            for _ in range(30):
                if corename() == "MENU":
                    break
                time.sleep(1)
        if prof.get("save_globs"):          # what the game saved during the run (autosaves): not left behind
            made = sorted({f for g in prof["save_globs"] for f in glob.glob(g)} - saves_before)
            for f in made:
                try:
                    os.remove(f)
                except OSError:
                    pass
            agent.log({"ev": "saves_removed", "files": made})
        if env_file:
            try:
                os.remove(env_file)
            except OSError:
                pass
            if kept:
                os.rename(kept, env_file)
        try:
            os.remove("/tmp/ss1_inuse.agent")
        except OSError:
            pass
        s = agent.summary(launched, note)
        stop.set()
        short = {k: v for k, v in s.items() if k != "rumble_list"}
        print(json.dumps(short, indent=1))
    return 0


if __name__ == "__main__":
    sys.exit(main())
