#!/bin/sh
# CRysTal Fantasy 1.00 / Console Mode 1.1.4.2 - public universal uninstaller.
# Restores the stock ConsoleMode 1.1.4.2 frontend binary, reverts config.ini
# gameStyle to its pre-installation value, restores section INIs from recovery
# backups, clears stale caches, stops runtime helpers, and safely archives
# CRysTal playtime journals, rankings, and user profile state.
#
# Fixed revision:
#  - Section INIs restore from the earliest pre-install snapshot (.before_cm114)
#    instead of the post-merge .before_crystal_x43 copy.
#  - Section INIs that would be overwritten are preserved first, so edits made
#    after installation (ROM paths etc.) can be recovered.
#  - The CRysTal USB cache (<usb>/CRysTal/cache) is removed.
#  - Every CRysTal runtime helper is stopped, not only four of them.
#  - --keep-data removes everything under CRysTal except state/.
#  - A recorded gameStyle of SS4 that was itself forced by an older CRysTal
#    release is not restored; CRYSTAL_RESTORE_STYLE=<style> overrides.
#  - When the installer left recovery/install_manifest.txt, a section INI whose
#    hash no longer matches it (edited after install) is kept, and its pre-install
#    copy is saved for a manual merge instead. CRYSTAL_RESTORE_ALL_INIS=1 restores anyway.
set -u

STOCK_SHA='dd3d9282ecc1207652a899deace9607fe17d4fcc3a4730649dcbf6b33ad1925d'
FRONT_SHA='9c4ea7a14dda5368a2e41721752fd2ce26002a9b14dccc51831e3f150ab77252'

FAT_ROOT=${CRYSTAL_FAT_ROOT:-${BF_FAT_ROOT:-/media/fat}}
CM_TARGET=${CM_TARGET:-$FAT_ROOT/ConsoleMode}
FRONT_TARGET="$CM_TARGET/ConsoleMode_arm"
OWN="$CM_TARGET/CRysTal"
STATE="$OWN/state"
RECOVERY="$OWN/recovery"
STOCK_BACKUP="$RECOVERY/ConsoleMode_arm.stock_1.1.4.2"
CONFIG="$CM_TARGET/config.ini"
STYLE_BACKUP="$RECOVERY/gameStyle.before_crystal_1.1.4.2"
SECTION_DIR="$CM_TARGET/themeconfig/section_groups"
CONSOLE_INI="$SECTION_DIR/Console.ini"
CONSOLE_INI_BACKUP="$RECOVERY/Console.ini.before_crystal_x43"
CONSOLE_INI_X42_BACKUP="$RECOVERY/Console.ini.before_crystal_x42"
HANDHELD_INI="$SECTION_DIR/Handheld.ini"
HANDHELD_INI_BACKUP="$RECOVERY/Handheld.ini.before_crystal_x43"
PORTS_INI="$SECTION_DIR/Ports.ini"
MANIFEST="$RECOVERY/install_manifest.txt"
GLOBAL_CACHE="$CM_TARGET/caches/global_cache.json"
USER_STARTUP="$FAT_ROOT/linux/user-startup.sh"
USB_ROOTS=${CRYSTAL_USB_ROOTS:-}

MODE="safe"
for arg in "$@"; do
  case "$arg" in
    --purge) MODE="purge" ;;
    --keep-data) MODE="keep_data" ;;
    -h|--help)
      printf 'Usage: %s [OPTIONS]\n' "$0"
      printf 'Uninstalls CRysTal Fantasy and restores stock ConsoleMode 1.1.4.2.\n\n'
      printf 'Options:\n'
      printf '  (default)     Restore stock ConsoleMode, archive user playtime/profiles to\n'
      printf '                ConsoleMode_Reset_Backups, and remove CRysTal runtime.\n'
      printf '  --keep-data   Restore stock ConsoleMode and remove runtime, but keep the\n'
      printf '                CRysTal/state directory in place.\n'
      printf '  --purge       Remove all CRysTal files and state without backing up.\n'
      printf '  -h, --help    Show this help message.\n\n'
      printf 'In every mode, section INIs replaced by the restore are first copied to\n'
      printf 'ConsoleMode_Reset_Backups so later edits (ROM paths etc.) are not lost.\n'
      printf 'If the install manifest shows a section INI was edited after install, it is\n'
      printf 'kept and its pre-install copy is saved there instead.\n'
      printf 'Set CRYSTAL_RESTORE_ALL_INIS=1 to restore every section INI regardless.\n'
      printf 'Set CRYSTAL_RESTORE_STYLE=<style> to choose the restored gameStyle.\n\n'
      exit 0
      ;;
    *)
      printf 'Unknown option: %s (use -h for help)\n' "$arg" >&2
      exit 1
      ;;
  esac
done

CHANGED=0
BACKUP_MADE=0
INI_SAVED=0
INI_KEPT=''
ts=$(date +%Y%m%d_%H%M%S 2>/dev/null || date +%s)
BACKUP_DIR="$FAT_ROOT/ConsoleMode_Reset_Backups/CRysTal_Uninstall_$ts"
INI_SAVE_DIR="$BACKUP_DIR/section_groups_before_uninstall"

sha_file(){ sha256sum "$1" 2>/dev/null | awk '{print $1}'; }
fail(){ printf '\nCRYSTAL_FANTASY_1.00 UNINSTALL FAILED: %s\n' "$1" >&2; exit 1; }

printf '\n========================================\n'
printf '        CRysTal Fantasy 1.00\n'
printf '========================================\n\n'
printf 'Uninstalling...\n'

[ -d "$CM_TARGET" ] || fail "ConsoleMode directory was not found at $CM_TARGET."
[ -f "$FRONT_TARGET" ] || fail "ConsoleMode_arm was not found at $FRONT_TARGET."

# 1. Locate stock ConsoleMode frontend binary
CURRENT_SHA=$(sha_file "$FRONT_TARGET")
STOCK_SOURCE=""
if [ "$CURRENT_SHA" = "$STOCK_SHA" ]; then
  CURRENT_IS_STOCK=1
else
  CURRENT_IS_STOCK=0
  if [ -f "$STOCK_BACKUP" ] && [ "$(sha_file "$STOCK_BACKUP")" = "$STOCK_SHA" ]; then
    STOCK_SOURCE="$STOCK_BACKUP"
  elif [ -f "$RECOVERY/ConsoleMode_arm.stock" ] && [ "$(sha_file "$RECOVERY/ConsoleMode_arm.stock")" = "$STOCK_SHA" ]; then
    STOCK_SOURCE="$RECOVERY/ConsoleMode_arm.stock"
  else
    for cand in "$FAT_ROOT"/ConsoleMode_Reset_Backups/*/ConsoleMode_arm.stock_1.1.4.2; do
      if [ -f "$cand" ] && [ "$(sha_file "$cand")" = "$STOCK_SHA" ]; then
        STOCK_SOURCE="$cand"
        break
      fi
    done
  fi

  [ -n "$STOCK_SOURCE" ] || fail "Stock ConsoleMode 1.1.4.2 recovery binary ($STOCK_SHA) was not found."
fi

# 2. Stop running CRysTal runtime helpers and clean FIFOs
for p in bf_audio_helper bf_cache_maint bf_jpg_helper bf_media_helper bf_media_helper.bin \
         bf_pdf_helper bf_pdf_session bf_playtime_helper bf_playtime_helper.bin \
         bf_png_helper bf_quest_helper bf_status_helper bf_video_helper bf_video_helper.bin \
         bf_viewer_image_helper bf_video_audio_helper; do
  killall "$p" >/dev/null 2>&1 || true
done
# Catch anything else launched from the CRysTal folder (shell helpers run as
# "sh <path>", and names longer than 15 characters can evade killall).
# Match only the program itself (argv[0], or argv[1] after a shell), never a
# command line that merely mentions the path, and never this script or its parent.
for d in /proc/[0-9]*; do
  pid=${d#/proc/}
  [ "$pid" = "$$" ] && continue
  [ "$pid" = "$PPID" ] && continue
  [ -r "$d/cmdline" ] || continue
  arg0=$(tr '\000' '\n' < "$d/cmdline" 2>/dev/null | sed -n '1p')
  arg1=$(tr '\000' '\n' < "$d/cmdline" 2>/dev/null | sed -n '2p')
  case "$arg0" in
    "$OWN/"*) kill "$pid" 2>/dev/null || true ;;
    sh|*/sh|ash|*/ash|bash|*/bash)
      case "$arg1" in "$OWN/"*) kill "$pid" 2>/dev/null || true ;; esac ;;
  esac
done

LEGACY_APP="$FAT_ROOT/Apps/CRysTal_Fantasy"
LEGACY_GUARD="$LEGACY_APP/crystalfantasy_guardian.sh"
if [ -x "$LEGACY_GUARD" ]; then
  CF_FAT_ROOT="$FAT_ROOT" CF_APP_ROOT="$LEGACY_APP" CM_TARGET="$CM_TARGET" "$LEGACY_GUARD" stop >/dev/null 2>&1 || true
fi
if [ -s /tmp/crystalfantasy_guardian.pid ]; then
  gp=$(sed -n '1p' /tmp/crystalfantasy_guardian.pid 2>/dev/null || true)
  case "$gp" in ''|*[!0-9]*) ;; *) kill "$gp" 2>/dev/null || true ;; esac
  rm -f /tmp/crystalfantasy_guardian.pid
fi
if [ -f "$USER_STARTUP" ] && LC_ALL=C grep -q '^# CRYSTAL_FANTASY_GUARD_BEGIN$' "$USER_STARTUP" 2>/dev/null; then
  sed '/^# CRYSTAL_FANTASY_GUARD_BEGIN$/,/^# CRYSTAL_FANTASY_GUARD_END$/d' "$USER_STARTUP" > "$USER_STARTUP.crystal-uninstall.$$" || fail "Could not remove legacy guard startup block."
  mv -f "$USER_STARTUP.crystal-uninstall.$$" "$USER_STARTUP" || fail "Could not activate cleaned user-startup.sh."
  CHANGED=1
fi

rm -f /tmp/bluefantasy_* /tmp/crystal_* /tmp/bluefantasy_cursor_audio.fifo 2>/dev/null || true

# 3. Restore stock ConsoleMode 1.1.4.2 frontend binary
if [ "$CURRENT_IS_STOCK" -eq 1 ]; then
  printf 'Stock ConsoleMode 1.1.4.2 frontend is already active.\n'
else
  tmp="$FRONT_TARGET.crystal-uninstall.$$"
  cp "$STOCK_SOURCE" "$tmp" || fail "Could not stage stock ConsoleMode frontend."
  chmod 755 "$tmp" 2>/dev/null || true
  [ "$(sha_file "$tmp")" = "$STOCK_SHA" ] || fail "Staged stock recovery frontend failed verification."
  mv -f "$tmp" "$FRONT_TARGET" || fail "Could not restore stock ConsoleMode frontend."
  printf 'Restored stock ConsoleMode 1.1.4.2 frontend.\n'
  CHANGED=1
fi

# 4. Restore gameStyle in config.ini
# An older CRysTal release (1.1.2) forced SS4 without recording the prior value.
# If this installer then recorded "SS4" as the previous style, that value came
# from CRysTal, not the user, so treat it as absent.
legacy_crystal_traces(){
  [ -d "$FAT_ROOT/Apps/CRysTal_Fantasy" ] && return 0
  [ -d "$CM_TARGET/BlueFantasy" ] && return 0
  [ -d "$FAT_ROOT/Config/CRT_Fantasy" ] && return 0
  for d in "$CM_TARGET"/CRysTal_Install_Backups/*; do [ -e "$d" ] && return 0; done
  for f in "$RECOVERY"/*x42* "$RECOVERY"/*x43*; do
    [ -e "$f" ] || continue
    [ "$f" -ot "$STYLE_BACKUP" ] && return 0
  done
  return 1
}
if [ -n "${CRYSTAL_RESTORE_STYLE:-}" ]; then
  prev_style="$CRYSTAL_RESTORE_STYLE"
elif [ -f "$STYLE_BACKUP" ]; then
  prev_style=$(sed -n '1p' "$STYLE_BACKUP" 2>/dev/null | tr -d '\r\n')
  if [ "$prev_style" = 'SS4' ] && legacy_crystal_traces; then
    printf 'Recorded gameStyle SS4 was set by an older CRysTal release; reverting to the ConsoleMode default.\n'
    printf '(Run with CRYSTAL_RESTORE_STYLE=SS4 to keep SS4.)\n'
    prev_style='__ABSENT__'
  fi
else
  prev_style=''
fi

if [ "$prev_style" = '__CONFIG_MISSING__' ]; then
  if [ -f "$CONFIG" ]; then
    clean_lines=$(grep -v '^[[:space:]]*$' "$CONFIG" 2>/dev/null | grep -v '^[[:space:]]*\[APPLICATION\][[:space:]]*$' | grep -v '^[[:space:]]*gameStyle=SS4[[:space:]]*$' | wc -l)
    if [ "$clean_lines" -eq 0 ]; then
      rm -f "$CONFIG" || fail "Could not remove generated config.ini."
      printf 'Removed generated config.ini (none existed prior to install).\n'
    else
      sed '/^[[:space:]]*gameStyle=/d' "$CONFIG" > "$CONFIG.crystal-uninstall.$$" && mv -f "$CONFIG.crystal-uninstall.$$" "$CONFIG"
      printf 'Removed gameStyle=SS4 from config.ini.\n'
    fi
    CHANGED=1
  fi
elif [ "$prev_style" = '__ABSENT__' ]; then
  if [ -f "$CONFIG" ]; then
    sed '/^[[:space:]]*gameStyle=/d' "$CONFIG" > "$CONFIG.crystal-uninstall.$$" && mv -f "$CONFIG.crystal-uninstall.$$" "$CONFIG"
    printf 'Removed gameStyle from config.ini (was absent prior to install).\n'
    CHANGED=1
  fi
elif [ -n "$prev_style" ]; then
  if [ -f "$CONFIG" ]; then
    awk -v st="$prev_style" 'BEGIN{done=0} /^[[:space:]]*gameStyle=/{if(!done){print "gameStyle=" st;done=1}next} {print} END{if(!done)print "gameStyle=" st}' "$CONFIG" > "$CONFIG.crystal-uninstall.$$" || fail "Could not update config.ini with previous gameStyle."
    mv -f "$CONFIG.crystal-uninstall.$$" "$CONFIG" || fail "Could not activate previous gameStyle."
    printf 'Restored config.ini gameStyle to "%s".\n' "$prev_style"
    CHANGED=1
  fi
elif [ -f "$CONFIG" ]; then
  cur_style=$(sed -n 's/^[[:space:]]*gameStyle=[[:space:]]*//p' "$CONFIG" 2>/dev/null | sed -n '1p')
  if [ "$cur_style" = 'SS4' ]; then
    sed '/^[[:space:]]*gameStyle=/d' "$CONFIG" > "$CONFIG.crystal-uninstall.$$" && mv -f "$CONFIG.crystal-uninstall.$$" "$CONFIG"
    printf 'Removed gameStyle=SS4 from config.ini.\n'
    CHANGED=1
  fi
fi

# 5. Restore themeconfig section INIs from recovery backups
# .before_cm114 is taken first, before any CRysTal 1.00 edit; the x43/x42 copies
# are taken later (after the merge) or by older releases, so they are fallbacks.
# The manifest (fixed installer only) holds each INI's hash as the installer left it.
manifest_hash(){ [ -f "$MANIFEST" ] || return 0; awk -v p="$1" '$1=="hash" && $3==p {print $2; exit}' "$MANIFEST"; }
restore_ini(){
  name="$1"; dst="$2"; shift 2
  src=''
  for cand in "$@"; do
    [ -f "$cand" ] && { src="$cand"; break; }
  done
  [ -n "$src" ] || return 0
  if [ -f "$dst" ] && cmp -s "$src" "$dst"; then
    return 0
  fi
  want=$(manifest_hash "themeconfig/section_groups/$name")
  if [ -n "$want" ] && [ -f "$dst" ] && [ "$(sha_file "$dst")" != "$want" ] && [ -z "${CRYSTAL_RESTORE_ALL_INIS:-}" ]; then
    mkdir -p "$INI_SAVE_DIR/pre_install" || fail "Could not create $INI_SAVE_DIR/pre_install."
    cp -p "$src" "$INI_SAVE_DIR/pre_install/$name" || fail "Could not save the pre-install $name."
    INI_KEPT="$INI_KEPT $name"
    printf 'Kept %s: it was edited after install. Pre-install copy saved for a manual merge.\n' "$name"
    return 0
  fi
  if [ -f "$dst" ]; then
    mkdir -p "$INI_SAVE_DIR" || fail "Could not create $INI_SAVE_DIR."
    cp -p "$dst" "$INI_SAVE_DIR/$name" || fail "Could not preserve current $name."
    INI_SAVED=1
  fi
  cp "$src" "$dst.crystal-uninstall.$$" || fail "Could not stage $name restore."
  mv -f "$dst.crystal-uninstall.$$" "$dst" || fail "Could not restore $name."
  printf 'Restored %s from recovery backup (%s).\n' "$name" "$(basename "$src")"
  CHANGED=1
}
restore_ini Handheld.ini "$HANDHELD_INI" "$RECOVERY/Handheld.ini.before_cm114" "$HANDHELD_INI_BACKUP"
restore_ini Console.ini "$CONSOLE_INI" "$RECOVERY/Console.ini.before_cm114" "$CONSOLE_INI_BACKUP" "$CONSOLE_INI_X42_BACKUP"
restore_ini Ports.ini "$PORTS_INI" "$RECOVERY/Ports.ini.before_cm114"

# 6. Invalidate global cache so stock ConsoleMode rebuilds cleanly
if [ -f "$GLOBAL_CACHE" ]; then
  rm -f "$GLOBAL_CACHE" || fail "Could not invalidate global cache."
  printf 'Invalidated global_cache.json (stock ConsoleMode will rebuild on next boot).\n'
  CHANGED=1
fi

# 7. Remove the CRysTal USB cache (<usb>/CRysTal/cache). USB "Crystal Fantasy
# Backups" archives are user data and are left alone.
[ -n "$USB_ROOTS" ] || USB_ROOTS=$(for u in /media/usb /media/usb[0-9]*; do [ -d "$u" ] && printf '%s\n' "$u"; done)
for u in $USB_ROOTS; do
  [ -d "$u/CRysTal" ] || continue
  if [ -d "$u/CRysTal/cache" ]; then
    rm -rf "$u/CRysTal/cache" 2>/dev/null || printf 'Warning: could not remove %s/CRysTal/cache.\n' "$u"
    printf 'Removed CRysTal USB cache (%s/CRysTal/cache).\n' "$u"
    CHANGED=1
  fi
  rm -f "$u/CRysTal/.crystal_cache_write_test"* "$u/.crystal_cache_write_test"* 2>/dev/null || true
  rmdir "$u/CRysTal" 2>/dev/null || true
done

# 8. Handle CRysTal files and user data
if [ -d "$OWN" ]; then
  case "$MODE" in
    purge)
      rm -rf "$OWN" || fail "Could not remove CRysTal directory."
      printf 'Purged all CRysTal files and user data (%s).\n' "$OWN"
      CHANGED=1
      ;;
    keep_data)
      # Remove everything except the state directory
      for e in "$OWN"/* "$OWN"/.[!.]* "$OWN"/..?*; do
        [ -e "$e" ] || continue
        [ "$e" = "$STATE" ] && continue
        rm -rf "$e" 2>/dev/null || true
      done
      printf 'Removed CRysTal runtime. Preserved user data in %s.\n' "$STATE"
      CHANGED=1
      ;;
    safe|*)
      has_user_data=0
      if [ -d "$STATE" ]; then
        for f in playtime.journal playtime.names playtime.rankings.tsv status.state status.history active_profile profiles.names; do
          [ -s "$STATE/$f" ] && has_user_data=1
        done
        for p in 1 2 3 4; do
          if [ -d "$STATE/profiles/$p" ]; then
            for f in playtime.journal playtime.names playtime.rankings.tsv status.state status.history; do
              [ -s "$STATE/profiles/$p/$f" ] && has_user_data=1
            done
          fi
        done
      fi

      if [ "$has_user_data" -eq 1 ]; then
        mkdir -p "$BACKUP_DIR/user_data/CRysTal_state" || fail "Could not create backup directory."
        cp -a "$STATE/." "$BACKUP_DIR/user_data/CRysTal_state/" 2>/dev/null || cp -r "$STATE"/* "$BACKUP_DIR/user_data/CRysTal_state/" || fail "Could not archive CRysTal user state."
        [ ! -d "$RECOVERY" ] || cp -r "$RECOVERY" "$BACKUP_DIR/" 2>/dev/null || true
        printf 'Automatic safety backup created before CRysTal uninstall.\nCan be restored automatically by Install_CRysTal_Fantasy if reinstalled in the future.\n' > "$BACKUP_DIR/README.txt"
        BACKUP_MADE=1
      fi

      rm -rf "$OWN" || fail "Could not remove CRysTal directory."
      printf 'Removed CRysTal runtime directory (%s).\n' "$OWN"
      CHANGED=1
      ;;
  esac
fi

[ "$CHANGED" -eq 0 ] || sync

printf '\nUninstallation complete.\n'
printf 'Stock ConsoleMode 1.1.4.2 frontend restored.\n'
if [ "$BACKUP_MADE" -eq 1 ]; then
  printf 'CRysTal playtime history and profile data safely preserved to:\n'
  printf '  %s\n' "$BACKUP_DIR"
fi
if [ "$INI_SAVED" -eq 1 ]; then
  printf 'Section INIs as they were before this uninstall (including any later edits) saved to:\n'
  printf '  %s\n' "$INI_SAVE_DIR"
fi
if [ -n "$INI_KEPT" ]; then
  printf 'Kept because they were edited after install (CRysTal entries may remain):%s\n' "$INI_KEPT"
  printf 'Their pre-install copies are in:\n  %s\n' "$INI_SAVE_DIR/pre_install"
  printf 'Merge by hand, or rerun with CRYSTAL_RESTORE_ALL_INIS=1 to restore them.\n'
fi
printf 'Please reboot MiSTer before playing.\n\n'
exit 0
