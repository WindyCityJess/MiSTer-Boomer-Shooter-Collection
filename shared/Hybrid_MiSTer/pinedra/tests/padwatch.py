# padwatch.py [seconds]: counts the events of every /dev/input/event* for some seconds (read only): is a person at
# the pad? Prints each device's name, whether it is a uinput (virtual) device, and its event count.
import os, select, struct, sys, time, glob
secs = float(sys.argv[1]) if len(sys.argv) > 1 else 8
fds = {}
for p in sorted(glob.glob('/dev/input/event*')):
    try:
        fd = os.open(p, os.O_RDONLY | os.O_NONBLOCK)
    except OSError:
        continue
    n = os.path.basename(p)
    try:
        name = open('/sys/class/input/%s/device/name' % n).read().strip()
    except OSError:
        name = '?'
    virt = '/virtual/' in os.path.realpath('/sys/class/input/%s' % n)
    fds[fd] = [p, name, virt, 0]
end = time.time() + secs
while time.time() < end:
    r, _, _ = select.select(list(fds), [], [], 0.5)
    for fd in r:
        try:
            d = os.read(fd, 16 * 64)
        except OSError:
            continue
        fds[fd][3] += len(d) // 16
for p, name, virt, n in fds.values():
    print('%s %-40s %s events %d' % (p, name, 'virtual' if virt else 'real', n))
