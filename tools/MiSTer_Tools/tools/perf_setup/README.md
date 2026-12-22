# perf_setup

Puts **perf**, Linux's profiler, on the MiSTer. perf shows where a program, or the whole machine, spends its
processor time: which functions, how much in the kernel, how many system calls. It is for people who build or
tune programs that run on the MiSTer's ARM side (hybrid ports, scripts, daemons).

MiSTer's Linux has the kernel half of perf but no perf program, and nothing to build one with.

## What it does

- Downloads Debian 11 ("bullseye") ARM packages **from Debian's servers**: `linux-perf-5.10` (perf 5.10.223) and
  the packages of the libraries perf needs. Debian 11 was built against glibc 2.31, the C library MiSTer's Linux
  has, so its programs run on the MiSTer as they are.
- Checks every package against the size and SHA256 that Debian's package index gives for it
  (`perf_table.json`). A package that differs is not used.
- Takes the perf program and only the libraries the MiSTer does not have (about 7 MB on a current MiSTer; one,
  `libcrypt`, is always Debian's because Debian's Perl library needs it).
- Tries perf before anything is installed. If it does not start with the MiSTer's own libraries, it tries again
  with every library from Debian (never the C library itself). If it still does not start, nothing is installed.
- Installs to `/media/fat/perf`: `perf` (start it with this), `perf.bin`, `lib/`, `README.txt`.

Nothing outside `/media/fat/perf` is written, nothing is started at boot, and no Debian file is part of this
tool: they are downloaded from Debian when you run it.

## Install

Install through the MiSTer Tools database (see the [main README](../../README.md#install)), or copy these files
to the SD card (`/media/fat`):

```
/media/fat/Scripts/perf_setup.sh
/media/fat/Scripts/.config/perf_setup/perf_setup.py
/media/fat/Scripts/.config/perf_setup/perf_table.json
```

Then run **perf_setup** from the MiSTer Scripts menu, or over SSH. It needs the network once.

```
/media/fat/Scripts/perf_setup.sh            install, or put right what is missing
/media/fat/Scripts/perf_setup.sh --check    say what is installed, change nothing
/media/fat/Scripts/perf_setup.sh --all      bring every library from Debian
/media/fat/Scripts/perf_setup.sh --remove   delete /media/fat/perf
```

Requires `python3` (included in MiSTer Linux) and a kernel with perf events (it says so if the kernel has none).

## Using perf

Over SSH:

```
/media/fat/perf/perf top -e cpu-clock
/media/fat/perf/perf record -e cpu-clock -F 999 -g -o /tmp/perf.data -p <pid> -- sleep 10
/media/fat/perf/perf report -i /tmp/perf.data --stdio --no-children --sort dso,symbol -g none | head -n 60
/media/fat/perf/perf stat -p <pid> -- sleep 10
/media/fat/perf/perf stat -e raw_syscalls:sys_enter -p <pid> -- sleep 5
```

- **Always give `record` and `top` the option `-e cpu-clock`.** The DE10-Nano's processor counter counts (so
  `perf stat` works) but raises no interrupt, and the default event records no samples.
- Keep `perf.data` in `/tmp`, not on the SD card.
- A program needs its symbols (not stripped) for function names. The kernel's names come from `/proc/kallsyms`.
- `perf trace` prints nothing on the MiSTer.

## Notes and limits

- Tried on one machine: a SuperStation One (MiSTer kernel 6.18.38, glibc 2.31). perf's user program need not
  match the kernel's version.
- The packages are pinned to Debian 11's last versions. If Debian moves the release, the script also looks on
  `archive.debian.org`.
- `perf_table.json` is made on a PC by [`perf_fetch.py`](perf_fetch.py) from Debian's package index (Linux or
  WSL, with `dpkg-deb` and an ARM `readelf`; not installed on the card).

## Tests

`tests/test_perf_setup.py` needs no network: it builds small Debian packages itself and checks that files are
taken out of them, a package with a wrong checksum is refused, libraries the machine has are left out, and a
failed start installs nothing. It writes only under `/tmp/perf_setup_test`. Run it on the MiSTer or a PC:
`python3 test_perf_setup.py` (set `PERF_SETUP_HELPER` to the folder of `perf_setup.py` if it is elsewhere).

## Credits and license

perf is part of the Linux kernel (GPL-2.0); the libraries have their own licenses (LGPL, GPL, BSD, MIT,
Artistic). They are Debian's builds, downloaded from Debian; their sources are in the same archive. This script
is GPL-3.0-or-later.

This project was developed with the assistance of AI.
