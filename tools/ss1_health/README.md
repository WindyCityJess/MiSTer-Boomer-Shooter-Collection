# ss1_health: a health log on the SS1

The SS1 restarted on its own on 2026-12-21 at about 18:54, during a test, and the MiSTer keeps no logs across a restart. This small logger writes what was going on just before the next one.

- Every 30 seconds it writes one line to `/media/fat/logs/ss1_health/health.log`:
  - the time, uptime and load average;
  - MemAvailable, MemFree and swap used;
  - the running core (`/tmp/CORENAME`);
  - the process using the most memory, and the number of processes.
- Each line is flushed to the SD card at once (`fsync`), so the last lines before a sudden restart survive.
- Kernel messages that matter are copied in as they appear: out of memory, oops, panic, I/O and filesystem errors, undervoltage, hung tasks.
- Each start writes a `boot` line, followed by the kernel's messages of note since that boot.
- At 2 MB the log moves to `health.log.1`; one old log is kept.
- The loop starts no other programs and reads `/proc` itself. It uses about 6 MB of memory and well under 0.1 % of a processor.

**Installed on the SS1 on 2026-12-22**
- The script is at `/media/fat/Scripts/.ss1tool/health/ss1_health.py`.
- It starts from `/media/fat/linux/user-startup.sh`, which ends with:

      # SS1 health log, every 30 s to /media/fat/logs/ss1_health/health.log (collection tools/ss1_health, 2026-12-22)
      [ "${1:-start}" = start ] && [ -f /media/fat/Scripts/.ss1tool/health/ss1_health.py ] && setsid python3 /media/fat/Scripts/.ss1tool/health/ss1_health.py </dev/null >/dev/null 2>&1 &

- The previous `user-startup.sh` is kept as `user-startup.sh.b1222`.

**After an unexpected restart**, look at the lines before the newest `boot` line:

    grep -n boot /media/fat/logs/ss1_health/health.log | tail -2

**To stop it**, delete those two lines from `user-startup.sh` and run `pkill -f ss1_health.py`.

Collection tool, WindyCityJess. This project was developed with the assistance of AI.
