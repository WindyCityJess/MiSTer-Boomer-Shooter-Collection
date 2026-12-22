#!/bin/sh
# Put the collection's patched Pinedra driver back after a Pinedra Collection update replaced it (driver-patches in
# the collection repo: shared/Hybrid_MiSTer/pinedra/driver-patches; 0.5.83 with the overread fix, texture-heap
# statistics and in-place sub-images). Run with no Pinedra game running. The update's own library is kept as
# libGL.so.1.update. If the update brought a newer driver than 0.5.83, rebuild the patch on it instead.
K=/media/fat/Scripts/.ss1tool/pinedra_patch
L=/media/fat/pinedra/lib/libGL.so.1
cmp -s "$K/libGL.so.1" "$L" && { echo "the patched driver is already installed"; exit 0; }
grep -qx MENU /tmp/CORENAME || { echo "a core other than the menu is running; stop it first"; exit 1; }
cp -p "$L" "$L.update"
cp -p "$K/libGL.so.1" "$L.part" && mv "$L.part" "$L" && sync
python3 /media/fat/Scripts/.config/update_all_check_first/ucf.py --watch pinedra/lib/libGL.so.1
echo "patched driver back: $(md5sum < $L | cut -d' ' -f1)"
