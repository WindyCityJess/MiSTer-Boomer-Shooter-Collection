#!/bin/sh
# unpack_patch11.sh: the 1.1 patch (data/patches/v1.1/khg_v11.exe) unpacked without running it. The .exe is an
# InstallShield self-extractor: a Microsoft cabinet follows the program (found by its MSCF signature after the
# PE sections), holding an InstallShield setup whose data1.cab has the patched files.
# Result: data/patches/v1.1/setup (the installer) and data/patches/v1.1/files (one folder per file group).
# Run in WSL; needs cabextract and unshield (apt install cabextract unshield).
set -e
cd "$(dirname "$0")/../data/patches/v1.1"
off=$(grep -abo MSCF khg_v11.exe | tail -1 | cut -d: -f1)
tail -c +$((off + 1)) khg_v11.exe > _khg_v11.cab
rm -rf setup files
cabextract -q -d setup _khg_v11.cab
rm _khg_v11.cab
unshield -d files x setup/data1.cab | tail -2
find files -type f -printf '%10s  %p\n' | sort -k2
