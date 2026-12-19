# CRysTal Fantasy 1.00 — install/uninstall scripts

Third-party MiSTer FPGA frontend overlay for ConsoleMode 1.1.4.2. These are POSIX `sh`
scripts for the MiSTer (BusyBox, ARM). **Never run them against the real PC filesystem.**

## Files
- `Install_CRysTal_Fantasy_1.00.sh` — original installer (~21.6 MB, sha256 c72242b4…). Script text is lines 1–482
  (`exit 0` at 465, blank padding after); a gzipped tar payload follows the marker line
  `__CRYSTAL_FANTASY_100_CM1142_PAYLOAD_BELOW__` (line 483).
- `Install_CRysTal_Fantasy_1.00_fixed.sh` — CORRECTED installer (sha256 01270111…), written 2026-10-23. Marker at
  line 539; the payload bytes are copied unchanged from the original. To edit it, split it at the marker, edit
  the script text, and join the two parts again (cat). Never edit the payload. Not yet run on the MiSTer.
- `Bug_Report_backup_order.md` — finished upstream report (backup order + Jaguar CD gap), not yet posted.
  The upstream repo is github.com/Hinph/CRysTal-Fantasy. Post it as a new issue, not in #3 (the "how to uninstall" question).
- `Uninstall_CRysTal_Fantasy_1.00.sh` — the CORRECTED uninstaller (sha256 eb48be65…), updated 2026-10-23 to read the
  install manifest. LF line endings only. The 3bb70c8a… version (without manifest support) is the one that ran on the MiSTer.
  The original upstream uninstaller (sha256 cade1d9d…) was deleted by the user; it is described in `Bug_Report_backup_order.md`.

## Inspecting the payload (read-only)
Extract into the session scratchpad, never into this folder:
```sh
line=$(LC_ALL=C grep -an '^__CRYSTAL_FANTASY_100_CM1142_PAYLOAD_BELOW__$' Install_CRysTal_Fantasy_1.00.sh | cut -d: -f1)
tail -n +$((line+1)) Install_CRysTal_Fantasy_1.00.sh | tar -xzf - -C <scratch> --no-same-owner
```
The payload contains `ConsoleMode_arm` (modified frontend), `recovery/ConsoleMode_arm.stock_1.1.4.2`,
`baseline/` and `migration/` section INIs plus `merge.awk`, and `runtime/` (ARM helpers, shell
helpers, wavs).

## What the installer touches (all under `/media/fat`)
- Replaces `ConsoleMode/ConsoleMode_arm`; the stock copy is saved in `ConsoleMode/CRysTal/recovery/`.
- `ConsoleMode/config.ini`: forces `gameStyle=SS4`; the prior value is saved as `recovery/gameStyle.before_crystal_1.1.4.2`.
- `themeconfig/section_groups/{Console,Handheld,Ports}.ini`: additive merge. The original is saved as
  `recovery/<name>.ini.before_cm114` (only if the merge changed it). Then a Virtual Boy add,
  the Jaguar CD path and Super Game Boy removal; the `.before_crystal_x43` copies are taken **after** the merge.
- Creates missing Console/Handheld/Computer/Arcade/Ports.ini from stock baseline (intentionally not undone).
- Deletes `caches/global_cache.json`; removes the legacy guardian block from `linux/user-startup.sh`.
- Everything else lives in `ConsoleMode/CRysTal/`. At runtime it also uses `/tmp/bluefantasy_*`, `/tmp/crystal_*`,
  and `<usb>/CRysTal/cache/` when the USB cache option is on. User backups go to `<usb>/Crystal Fantasy Backups`.
- Never touches `MiSTer_ConsoleMode` or `menu_ConsoleMode.rbf`.

## Fixes in the corrected uninstaller (vs upstream original)
1. INI restore prefers `.before_cm114` over `.before_crystal_x43`/`x42`. The original restored the post-merge copy (bug confirmed by test).
2. Current INIs are copied to `ConsoleMode_Reset_Backups/CRysTal_Uninstall_<ts>/section_groups_before_uninstall/` before restore (all modes).
3. Removes `<usb>/CRysTal/cache` (`/media/usb*`, override with `CRYSTAL_USB_ROOTS`).
4. Kills all 16 helper names, plus any process whose argv[0] (or argv[1] after sh/ash/bash) is under
   `ConsoleMode/CRysTal/`. Skips `$$`/`$PPID`. An earlier substring match also caught an SSH shell
   whose command line merely mentioned the path; found on-device and fixed.
5. `--keep-data` removes everything in `CRysTal/` except `state/`.
6. A recorded SS4 plus older-CRysTal traces → the gameStyle line is removed. Override with `CRYSTAL_RESTORE_STYLE=<style>`.
7. Manifest-aware (2026-10-23): if `recovery/install_manifest.txt` has a `hash` line for a section INI and the
   live file no longer matches it (edited after install), the uninstaller keeps the live file. It copies the
   pre-install backup to `section_groups_before_uninstall/pre_install/<name>` for a manual merge and lists the
   kept files at the end. `CRYSTAL_RESTORE_ALL_INIS=1` restores them anyway, as before.
   With no manifest (original installer), behavior is unchanged. `created` lines are not acted on.

## Fixes in the corrected installer (vs original)
1. Console/Handheld/Ports.ini are snapshotted as `.before_cm114` after the missing-file bootstrap and before ANY edit
   (merge, Jaguar CD path, Virtual Boy, Super Game Boy). The earliest copy wins: it is skipped if `.before_cm114`
   or an older release's x43/x42 already exists. The merge loop no longer writes `.before_cm114`.
2. `ensure_virtual_boy` / `remove_super_gameboy_system` skip their x43 copies when `.before_cm114` exists.
   As a result, the x43 copies are never newly created now.
3. Original-installer bug (confirmed by test): if the merge doesn't change `Console.ini`, the Jaguar CD
   `JaguarCD/`→`Jaguar/` edit had no backup, so no uninstaller could undo it. Fix 1 covers this.
4. `recovery/install_manifest.txt`: `created <path>` lines (missing INIs/config.ini it created, carried over
   across reinstalls) and `hash <sha256> <path>` lines for ConsoleMode_arm, config.ini, and the 3 INIs as the
   installer left them. The corrected uninstaller uses the `hash` lines (see fix 7 below).
5. If gameStyle is SS4 and an older CRysTal is present (legacy dirs, CRysTal_Install_Backups, x42/x43 files), it
   records `__ABSENT__` instead of SS4. `CRYSTAL_PREVIOUS_STYLE=<style>` overrides this.
- Kept unchanged: `VERSION_LINE`, all hashes, and the payload, so the frontend sees the same 1.00 install.

## The MiSTer (checked 2026-10-22)
- SSH `root@192.168.1.111`. Windows OpenSSH has no sshpass, so use an `SSH_ASKPASS` .cmd with
  `SSH_ASKPASS_REQUIRE=force` and delete it after. Never store the password in this folder.
- BusyBox v1.33.1, kernel 6.18 armv7l. Verified there: `sh -n` passes on the fixed uninstaller, `test -ot` works, `killall` present.
- CRysTal 1.00 installed; recovery has a stock binary (hash OK), `Handheld.ini.before_cm114` + x43, `Console.ini` x43,
  saved gameStyle `Big Grid View`. No legacy traces, no USB CRysTal folders.
- Current `Handheld.ini` matches neither backup, so a restore overwrites it; the fixed uninstaller saves a copy first.
- `Handheld.ini` differences are all installer-made (NGP romDirs merge + Super Game Boy removal; mtime = install time),
  so restoring `.before_cm114` is an exact undo. The added `games/NeoGeoPocket*` dirs don't exist; `games/NGPC` exists with no ROMs.
- The Oct 20 `.bak` files (ConsoleMode_arm, MiSTer_ConsoleMode, menu_ConsoleMode.rbf), byte-identical to the live files,
  were moved on 2026-10-22 to `/media/fat/ConsoleMode_Reset_Backups/bak_files_moved_20261022/` with a README.
  `ConsoleMode_arm.bak` there is the CRysTal frontend, NOT stock.
- User declined changing the root password; ConsoleMode is already backed up by the user.
- **UNINSTALLED 2026-10-22 15:52** with the fixed uninstaller (default mode). Backup + `uninstall.log` are in
  `/media/fat/ConsoleMode_Reset_Backups/CRysTal_Uninstall_20261022_155209/`. After reboot: stock frontend (dd3d9282),
  `gameStyle=Big Grid View`, Handheld.ini == `.before_cm114` (Super Game Boy back), global cache rebuilt,
  no CRysTal helpers or temp files. Script copy left at `/media/fat/Uninstall_CRysTal_Fantasy_1.00_fixed.sh`.

## Testing
`tests/test_uninstall.sh --all [uninstaller]` runs 18 PASS/FAIL checks (default uninstaller: the corrected one).
The installer is `$CRYSTAL_INSTALLER`, by default `Install_CRysTal_Fantasy_1.00_fixed.sh`. Checks added 2026-10-23:
- `JAGUAR_OLD=1` case and an install-manifest check.
- The `edit` case now expects the edited Console.ini to be KEPT, with a `pre_install/` copy.
- A new `editall` case (`CRYSTAL_RESTORE_ALL_INIS=1`) expects a restore, with the edited copy saved.
Results on 2026-10-23 (manifest-aware uninstaller): fixed installer 18/18 PASS. Original installer (no manifest): 14/18.
It fails, as expected, the jaguar check, the manifest check, and the two `edit` keep checks. Every check that doesn't
depend on the manifest still passes, so the no-manifest behavior is unchanged.
ON SS1 (BusyBox, 2026-10-23): identical results. Fixed installer 18/18 PASS; original 14/18 with the same 4 expected FAILs.
Both runs took 2328 s in total. Workdir: `/media/fat/crystal_ss1_tests`, because `/tmp` is a 245 MB tmpfs and a full run needs about 250 MB.
It was deleted afterward. On SS1, a non-zero exit from `ps | grep` (no helpers left) is expected and not a test failure.
BusyBox `diff` has no `-x`. The harness detects this and filters `diff -r -q` output instead; the filter was verified on SS1
output and on sample lines. Checks never depended on that listing.
The upstream original uninstaller no longer exists here, so that comparison run is gone.
Work files go to `$CRYSTAL_TEST_DIR` or `${TMPDIR:-/tmp}/crystal_tests`. One full run takes several minutes.

Both scripts honor `CRYSTAL_FAT_ROOT`, so they can be run in Git Bash against a fake tree:
copy the payload's stock `ConsoleMode_arm` plus baseline INIs into `<fake>/ConsoleMode`, then run
`CRYSTAL_FAT_ROOT=<fake> TMPDIR=<fake>/tmp sh Install...` and `CRYSTAL_FAT_ROOT=<fake> CRYSTAL_USB_ROOTS=<fakeusb> sh Uninstall...`.
Then diff against a pre-install snapshot. Not covered on PC: BusyBox `killall`/`/proc` behavior and `test -ot`.
These must be checked on the MiSTer itself (`sh -n`, `[ a -ot b ]`).

## Real-device guidance
- Back up `/media/fat/ConsoleMode` first; run the uninstaller over SSH, not from the ConsoleMode script menu; reboot after.
- Default mode keeps a playtime/profile backup that a reinstall restores automatically.
- Upstream bug worth reporting: the installer should take `Console.ini.before_crystal_x43` before its own edits.
  This is written up in `Bug_Report_backup_order.md` and fixed in `Install_CRysTal_Fantasy_1.00_fixed.sh`.
- The user calls this MiSTer (Super Station One) "SS1". Login credentials are stored outside this folder (see memory).
- Checked on SS1 2026-10-23:
  - `[JAGUAR CD] romDirs = /media/fat/games/Jaguar/`, which equals the stock 1.1.4.2 baseline. `games/Jaguar` is the
    only Jaguar folder (BIOS files and a gamelist, no Jaguar CD games). Nothing to fix.
  - `/media/fat/Uninstall_CRysTal_Fantasy_1.00_fixed.sh` was already gone.
  - On SS1's BusyBox: `sh -n` passes for the new uninstaller, the test script, and both installers' script text.
    Running `sh -n` on a whole installer always fails because it also parses the payload.
- `/media/fat/scripts/` as of 2026-10-23:
  - `Install_CRysTal_Fantasy_1.00.sh` — original (c72242b4…).
  - `Install_CRysTal_Fantasy_1.00_fixed.sh` — fixed installer (01270111…).
  - `Uninstall_CRysTal_Fantasy_1.00.sh` — manifest-aware uninstaller (eb48be65…).
  - The older 3bb70c8a… uninstaller is saved in `/media/fat/ConsoleMode_Reset_Backups/old_scripts_20261023/` with a README.
- Deleting `bak_files_moved_20261022/`, `old_scripts_20261023/` or the uninstall backup folder needs the user's explicit OK first.
- Before using the fixed installer on the MiSTer, run `sh -n` on it there. CRysTal is uninstalled right now,
  so a reinstall would be a clean first install.
