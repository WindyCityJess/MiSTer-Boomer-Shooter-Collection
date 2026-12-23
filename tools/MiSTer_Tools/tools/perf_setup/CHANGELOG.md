# perf_setup changes

## Helper scripts (2026-12-23, not part of the installed tool: no new version)
- `helpers/`: `perf_port.sh`, `perf_main.sh`, `perf_sched.sh`, `perf_forks.sh` + `perf_forks.py` (on the MiSTer),
  `perf_buildid.py`, `perf_lines.py` (on a PC). See the README.

## 1.0.0 (2026-12-22)
- First version: installs Debian 11's ARM perf 5.10.223 in `/media/fat/perf`, with only the libraries the MiSTer
  lacks, each package downloaded from Debian and checked against its SHA256. `--check`, `--all`, `--remove`.
- Test `tests/test_perf_setup.py` (no network: packages made by the test itself).
