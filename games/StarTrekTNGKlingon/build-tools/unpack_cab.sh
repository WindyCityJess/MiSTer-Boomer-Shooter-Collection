#!/bin/sh
# unpack_cab.sh: the install disc's InstallShield cabinet (data/cd1/files/data1.cab) unpacked to data/khg and put
# in the layout the installer makes: System/, Maps/, Textures/, Sounds/, and Editor/ for UnrealEd's Windows
# controls. Run in WSL; needs the unshield package (apt install unshield).
set -e
cd "$(dirname "$0")/../data"
[ -d khg ] || unshield -d khg x cd1/files/data1.cab | tail -3
cd khg
mkdir -p System Editor
for g in Program_DLLs Program_Executable_Files Shared_Klingon_Files Editor_Executable_Files; do
    [ -d "$g" ] && mv -n "$g"/* System/ && rmdir "$g"
done
for g in Editor_Shared_Controls Editor_Shared_DLLs; do
    [ -d "$g" ] && mv -n "$g"/* Editor/ && rmdir "$g"
done
for d in */; do
    echo "$d: $(ls "$d" | wc -l) files, $(du -sm "$d" | cut -f1) MB"
done
