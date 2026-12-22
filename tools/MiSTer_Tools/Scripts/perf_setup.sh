#!/bin/bash
# perf_setup.sh: puts perf, Linux's profiler, on the MiSTer as /media/fat/perf/perf.
#
# Run it from the MiSTer's Scripts menu (it needs the network) or over SSH. It downloads Debian 11's ARM perf and
# the few libraries the MiSTer lacks from Debian's servers, checks every package against its SHA256, and installs
# them in /media/fat/perf. Nothing else on the card is changed and nothing is started at boot. Running it again
# puts right what is missing.
#
#   perf_setup.sh            install
#   perf_setup.sh --check    say what is installed, change nothing
#   perf_setup.sh --all      bring every library from Debian, also those the MiSTer has
#   perf_setup.sh --remove   delete /media/fat/perf
#
# Helper: Scripts/.config/perf_setup/perf_setup.py with perf_table.json (the packages and their checksums).
# https://github.com/WindyCityJess/MiSTer-Boomer-Shooter-Collection/tree/main/tools/MiSTer_Tools
#
# Copyright (c) 2026 WindyCityJess. Written with AI assistance.
# This program is free software: you can redistribute it and/or modify it under the terms of the GNU General
# Public License as published by the Free Software Foundation, either version 3 of the License, or (at your
# option) any later version. It comes WITHOUT ANY WARRANTY; see the License for details.

HELPER="$(dirname "$(readlink -f "$0")")/.config/perf_setup/perf_setup.py"
if [ ! -s "${HELPER}" ] ; then
    echo "The helper is missing: ${HELPER}"
    exit 1
fi
python3 -B "${HELPER}" "$@"
RET=$?
echo
[ ${RET} -eq 0 ] || echo "perf_setup stopped (code ${RET})."
exit ${RET}
