#!/usr/bin/env python3
"""ss1_health.py: a small health log on the SS1 (MiSTer), for finding out why it restarted.

Every 30 seconds one line goes to /media/fat/logs/ss1_health/health.log, flushed to the SD card at once (os.fsync),
so the last lines before a sudden restart survive:
    time, uptime, load average, MemAvailable, MemFree, swap used, the running core (/tmp/CORENAME),
    the process using the most memory (name and RSS), the number of processes
Kernel messages that matter (out of memory, oops, panic, I/O and filesystem errors, undervoltage) are copied in as
they appear. A line "boot" starts each run; the log is rotated at 2 MB (health.log.1 kept).

Started from /media/fat/linux/user-startup.sh:
    [ "${1:-start}" = start ] && [ -f /media/fat/Scripts/.ss1tool/health/ss1_health.py ] && \
        setsid python3 /media/fat/Scripts/.ss1tool/health/ss1_health.py </dev/null >/dev/null 2>&1 &
No forks in the loop (it reads /proc itself); about 7 MB of memory and well under 0.1 % of a processor.
Collection tool, WindyCityJess, 2026-12-22.
"""
import os
import re
import time

DIR = "/media/fat/logs/ss1_health"
LOG = os.path.join(DIR, "health.log")
EVERY = 30
MAX = 2 * 1024 * 1024
KERN = re.compile(r"out of memory|oom|killed process|oops|panic|i/o error|exfat|fat-fs|ext4-fs|mmc|undervolt|"
                  r"segfault|watchdog|hung task|call trace", re.I)


def read(path, default=""):
    try:
        with open(path) as f:
            return f.read()
    except OSError:
        return default


def meminfo():
    m = {}
    for line in read("/proc/meminfo").splitlines():
        k, _, v = line.partition(":")
        m[k] = int(v.split()[0]) if v.split() else 0
    return m


def top_process():
    best, name, n = 0, "?", 0
    for pid in os.listdir("/proc"):
        if not pid.isdigit():
            continue
        n += 1
        st = read("/proc/%s/status" % pid)
        rss = re.search(r"VmRSS:\s+(\d+)", st)
        if rss and int(rss.group(1)) > best:
            best = int(rss.group(1))
            nm = re.search(r"Name:\s+(\S+)", st)
            name = nm.group(1) if nm else pid
    return name, best, n


def write(line):
    os.makedirs(DIR, exist_ok=True)
    try:
        if os.path.getsize(LOG) > MAX:
            os.replace(LOG, LOG + ".1")
    except OSError:
        pass
    fd = os.open(LOG, os.O_WRONLY | os.O_CREAT | os.O_APPEND, 0o644)
    try:
        os.write(fd, (line + "\n").encode("utf-8", "replace"))
        os.fsync(fd)
    finally:
        os.close(fd)


def kmsg_reader():
    """the kernel's messages from now on, without blocking (None where /dev/kmsg can't be read)"""
    try:
        fd = os.open("/dev/kmsg", os.O_RDONLY | os.O_NONBLOCK)
        os.lseek(fd, 0, os.SEEK_END)
        return fd
    except OSError:
        return None


def kmsg_new(fd):
    out = []
    while fd is not None:
        try:
            rec = os.read(fd, 8192).decode("utf-8", "replace")
        except BlockingIOError:
            break
        except BrokenPipeError:     # messages overwritten before they were read: go on with the next
            continue
        except OSError:
            break
        msg = rec.split(";", 1)[-1].strip()
        if KERN.search(msg):
            out.append(msg[:300])
    return out


def main():
    fd = kmsg_reader()
    up = read("/proc/uptime").split()
    write("%s boot: uptime %s s, previous kernel messages of note follow" % (time.strftime("%Y-%m-%d %H:%M:%S"),
                                                                         up[0] if up else "?"))
    # what the kernel said since it started (this boot only)
    try:
        bfd = os.open("/dev/kmsg", os.O_RDONLY | os.O_NONBLOCK)
        for m in kmsg_new(bfd):
            write("  kernel (boot): " + m)
        os.close(bfd)
    except OSError:
        pass
    while True:
        m = meminfo()
        name, rss, n = top_process()
        load = " ".join(read("/proc/loadavg").split()[:3])
        up = read("/proc/uptime").split()
        core = read("/tmp/CORENAME", "?").strip() or "?"
        swap = m.get("SwapTotal", 0) - m.get("SwapFree", 0)
        write("%s up %s s load %s avail %d MB free %d MB swap %d MB core %s top %s %d MB procs %d" % (
            time.strftime("%Y-%m-%d %H:%M:%S"), up[0].split(".")[0] if up else "?", load,
            m.get("MemAvailable", 0) // 1024, m.get("MemFree", 0) // 1024, swap // 1024, core, name, rss // 1024, n))
        for k in kmsg_new(fd):
            write("  kernel: " + k)
        time.sleep(EVERY)


if __name__ == "__main__":
    main()
