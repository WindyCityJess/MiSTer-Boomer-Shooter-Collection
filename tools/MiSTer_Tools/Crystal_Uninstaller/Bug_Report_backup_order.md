# Uninstaller restores the post-merge section INI backup instead of the pre-install one

**Affects:** CRysTal Fantasy 1.00 / Console Mode 1.1.4.2, the universal installer and uninstaller

| File | SHA-256 |
|---|---|
| `Install_CRysTal_Fantasy_1.00.sh` | `c72242b47cb0109faf67f7c78878a9d965fbdd0aed91d73a8cc0d853e5c7f305` |
| `Uninstall_CRysTal_Fantasy_1.00.sh` | `cade1d9d817310aa946d14c6312421776e1d71ed8d1422155263be79d5284436` |

## Summary

The installer saves two backups of `Console.ini` and `Handheld.ini`. The `.before_cm114` copy is taken
before any CRysTal edits. The `.before_crystal_x43` copy is taken **later**, after the 1.1.4.2 merge has
already changed the file. The uninstaller checks for `.before_crystal_x43` first. That copy is created on
every first install, so the uninstaller always restores the merged file and never reaches `.before_cm114`.
The result is that uninstalling leaves the merge changes in place.

## Where it happens (installer)

The order of operations in `Install_CRysTal_Fantasy_1.00.sh`:

1. **Lines 235–240:** the merge loop saves the untouched original as `<group>.ini.before_cm114`
   (only when the merge changes something), then writes the merged file.
2. **Line 360:** the Jaguar CD `romDirs` change is written to `Console.ini`.
3. **Lines 269–271** (`ensure_virtual_boy`, called at line 362): `Console.ini.before_crystal_x43` is created
   when neither x43 nor x42 exists. That is always true on a first install, so this copy holds the **merged**
   file with the Jaguar CD change already applied.
4. **Lines 330–332** (`remove_super_gameboy_system`, called at line 363): `Handheld.ini.before_crystal_x43`
   is created from the **merged** file.

### The Jaguar CD change has no clean backup

If the merge makes no changes to `Console.ini`, line 239 skips it, so `Console.ini.before_cm114` is never
written. The Jaguar CD edit at line 360 then runs with no backup at all, and the x43 copy taken afterward
already contains it. Neither recovery file holds the original `romDirs = /media/fat/games/JaguarCD/`, so
no uninstaller can undo that change. Fixing the uninstaller's order alone does not cover this case. The
installer has to back up `Console.ini` before line 360.

Reproduced with the steps below by setting `[JAGUAR CD] romDirs = /media/fat/games/JaguarCD/` before
installing and leaving the rest of `Console.ini` alone. After uninstalling, `romDirs` is still
`/media/fat/games/Jaguar/`.

## Where it happens (uninstaller)

In `Uninstall_CRysTal_Fantasy_1.00.sh`, step 5:

- **Line 168:** Handheld checks `HANDHELD_INI_BACKUP` (x43) first; `.before_cm114` (line 173) is only a fallback.
- **Line 180:** Console checks x43, then x42 (line 185), then `.before_cm114` (line 190).

## Steps to reproduce

Both scripts honor `CRYSTAL_FAT_ROOT`, so this reproduces on any Linux or Git Bash machine without a MiSTer:

1. Make a fake `<root>/ConsoleMode/` with the stock 1.1.4.2 `ConsoleMode_arm` (the payload's
   `recovery/ConsoleMode_arm.stock_1.1.4.2`) and the baseline section INIs.
2. Edit `Handheld.ini` so the merge has work to do, for example remove the Neo Geo Pocket `romDirs`
   entries. Optionally edit `Console.ini` too, for example remove `.iso` from `[3DO] romExts`.
3. Snapshot `<root>/ConsoleMode`.
4. Run `CRYSTAL_FAT_ROOT=<root> sh Install_CRysTal_Fantasy_1.00.sh`.
5. Run `CRYSTAL_FAT_ROOT=<root> sh Uninstall_CRysTal_Fantasy_1.00.sh`.
6. Compare `themeconfig/section_groups/*.ini` with the snapshot.

**Expected:** the section INIs are byte-identical to the pre-install snapshot.
**Actual:** `Handheld.ini` (and `Console.ini`, when its merge changed something) still contains the
1.1.4.2 merge additions. The uninstaller prints "Restored ... from recovery backup", but the file it
restored is the post-merge copy.

## Seen on real hardware

On a MiSTer running CRysTal 1.00, `recovery/` contains both `Handheld.ini.before_cm114` and
`Handheld.ini.before_crystal_x43`. Their only difference is the merge's added Neo Geo Pocket /
Neo Geo Pocket Color `romDirs` (`/media/fat/games/NeoGeoPocket/`, `/media/fat/games/NeoGeoPocket-Color/`).
The stock uninstaller would restore the x43 copy and leave those entries behind.

That MiSTer was then uninstalled with a corrected uninstaller that restores `.before_cm114` first. After
a reboot, `Handheld.ini` matched `Handheld.ini.before_cm114` byte for byte, with the Super Game Boy entry
back and the Neo Geo Pocket additions gone. The frontend binary matched the stock 1.1.4.2 copy in
`recovery/`, `gameStyle` was back to its earlier value (`Big Grid View`), and ConsoleMode rebuilt
`global_cache.json` normally.

## Suggested fix

**Uninstaller (minimal):** check `.before_cm114` first, then fall back to the x43/x42 copies:

```sh
restore_ini(){
  name="$1"; dst="$2"; shift 2
  for src in "$@"; do
    [ -f "$src" ] || continue
    cp "$src" "$dst.crystal-uninstall.$$" || fail "Could not stage $name restore."
    mv -f "$dst.crystal-uninstall.$$" "$dst" || fail "Could not restore $name."
    printf 'Restored %s from recovery backup (%s).\n' "$name" "$(basename "$src")"
    CHANGED=1
    return 0
  done
}
restore_ini Handheld.ini "$HANDHELD_INI" "$RECOVERY/Handheld.ini.before_cm114" "$HANDHELD_INI_BACKUP"
restore_ini Console.ini  "$CONSOLE_INI"  "$RECOVERY/Console.ini.before_cm114" "$CONSOLE_INI_BACKUP" "$CONSOLE_INI_X42_BACKUP"
restore_ini Ports.ini    "$PORTS_INI"    "$RECOVERY/Ports.ini.before_cm114"
```

**Installer (root cause):** take one pre-install snapshot of every section INI before the merge loop
(line 235), and have `ensure_virtual_boy` / `remove_super_gameboy_system` skip their own backups when that
snapshot exists. Then there is exactly one authoritative "before CRysTal" copy per file. This also covers
the Jaguar CD case above.

**Installer (more robust):** record what the install did, meaning a list of the files it creates plus a hash
of each edited INI after its edits. The uninstaller can then restore only the files the user hasn't
changed since installing. For an edited file, it keeps the file and saves the pre-install copy for a manual
merge instead of overwriting it.

## Other uninstaller issues found while testing (smaller)

- **Later INI edits are lost:** the restore copies the whole saved file back, so ROM-path changes made
  after install are lost. Consider saving the current file to `ConsoleMode_Reset_Backups` before overwriting it.
- **USB cache left behind:** when the USB cache option is on, the frontend writes `<usb>/CRysTal/cache/`,
  and the uninstaller never removes it.
- **Helpers left running:** only 4 of the 16 helpers are stopped
  (`bf_video_audio_helper`, `bf_quest_helper`, `bf_status_helper`, `bf_pdf_session`, … keep running until reboot).
- **`--keep-data` leftovers:** it leaves `CRysTal/menu_logos/` behind.
- **SS4 restored after old releases:** if an older release (1.1.2) had already forced `gameStyle=SS4`,
  the installer records SS4 as the "previous" style and the uninstaller puts it back. Older releases
  could save the earlier `gameStyle` before forcing SS4, which would remove the guesswork.

## Corrected scripts (available on request)

- **Installer:** snapshots `Console.ini`, `Handheld.ini` and `Ports.ini` as `.before_cm114` before any edit.
  If an older release left a recovery copy, that copy stays authoritative. The installer no longer takes x43
  copies on top of the snapshot. It writes `recovery/install_manifest.txt` (created files plus post-install
  hashes) and doesn't record an SS4 forced by an older release as the previous style. The payload and
  `VERSION_LINE` are unchanged.
- **Uninstaller:** fixes the restore order and every smaller issue above. It also reads the manifest and
  keeps INIs edited after install (`CRYSTAL_RESTORE_ALL_INIS=1` restores them anyway). Without a manifest,
  it behaves as before.
- **Test script:** runs 18 install-then-uninstall checks against a fake tree.
  - Corrected installer: 18/18 pass.
  - Original installer: fails the Jaguar CD case and the manifest-dependent checks.

The Jaguar CD case needs the installer fix; the uninstaller alone can't recover it.
