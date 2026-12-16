"""schedkeep.py PID: while PID lives, every 0.5 s put it, vpad.py and this keeper back to SCHED_OTHER. The SS1's
ss1_trim.sh sets other processes to SCHED_IDLE while a game runs, and a test tool at SCHED_IDLE oversleeps: its
press and release land in the same instant and Main_MiSTer drops the press (found by claude-2f, 2026-12-15)."""
import os, sys, time
watch = int(sys.argv[1])

def others():
    out = []
    for d in os.listdir('/proc'):
        if not d.isdigit(): continue
        try:
            cmd = open('/proc/%s/cmdline' % d, 'rb').read()
        except OSError:
            continue
        if b'qol_test/vpad.py' in cmd or b'qol_test/qol_run.sh' in cmd or b'schedkeep.py' in cmd:
            out.append(int(d))
    return out

while True:
    try:
        os.kill(watch, 0)
        # a finished process waits as a zombie until its parent collects it (a pipe still open): it is gone
        if open('/proc/%d/stat' % watch).read().rsplit(')', 1)[1].split()[0] == 'Z':
            break
    except (OSError, IndexError):
        break
    for p in set(others() + [watch]):
        try:
            if os.sched_getscheduler(p) != os.SCHED_OTHER:
                os.sched_setscheduler(p, os.SCHED_OTHER, os.sched_param(0))
        except OSError:
            pass
    time.sleep(0.5)
