# SS1 Linux helpers

Small commands the MiSTer's Linux lacks, for test scripts and SSH sessions on the SS1. They go in
`/media/fat/linux/`, which is on the MiSTer's PATH and on the SD card, so a Linux update (which replaces the read-only
root filesystem) leaves them in place.

| File | What it does |
|---|---|
| `pgrep` | `pgrep [-f] [-x] [-l] REGEX`: the PIDs of processes whose name (or with `-f` whole command line) matches |
| `pkill` | `pkill [-SIGNAL] [-f] [-x] REGEX`: signals them (TERM by default) |

Both read `/proc` and never match themselves. As with the real tools, `-f` also matches a `bash -c` whose own command
line holds the pattern. Install: `scp pgrep pkill root@<SS1>:/media/fat/linux/`.

This project was developed with the assistance of AI.
