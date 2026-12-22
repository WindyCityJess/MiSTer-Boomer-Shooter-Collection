# perf_setup changes

## 1.0.0 (2026-12-22)
- First version: installs Debian 11's ARM perf 5.10.223 in `/media/fat/perf`, with only the libraries the MiSTer
  lacks, each package downloaded from Debian and checked against its SHA256. `--check`, `--all`, `--remove`.
- Test `tests/test_perf_setup.py` (no network: packages made by the test itself).
