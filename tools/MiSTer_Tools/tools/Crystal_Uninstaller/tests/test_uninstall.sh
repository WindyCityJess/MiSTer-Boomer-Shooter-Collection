#!/bin/sh
# Install-then-uninstall test for CRysTal Fantasy 1.00, run against a fake MiSTer tree.
# Runs on a PC (Git Bash / Linux). Does not exercise BusyBox killall, /proc or test -ot.
#
# usage: tests/test_uninstall.sh <case> <uninstaller> [uninstaller args...]
#        tests/test_uninstall.sh --all [uninstaller]     (default: Uninstall_CRysTal_Fantasy_1.00.sh)
#
# Env toggles for a single case:
#   CONSOLE_TWEAK=1  make the Console.ini merge change the file (creates .before_cm114)
#   LEGACY_SS4=1     pre-install gameStyle=SS4 plus a legacy Apps/CRysTal_Fantasy folder
#   USER_EDIT=1      edit a ROM path in Console.ini after install
#   JAGUAR_OLD=1     pre-install [JAGUAR CD] romDirs = /media/fat/games/JaguarCD/ (installer rewrites it)
# Installer: $CRYSTAL_INSTALLER (default Install_CRysTal_Fantasy_1.00_fixed.sh).
# Work dir: $CRYSTAL_TEST_DIR (default ${TMPDIR:-/tmp}/crystal_tests). Never inside this folder.
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(dirname "$HERE")
INST=${CRYSTAL_INSTALLER:-"$ROOT/Install_CRysTal_Fantasy_1.00_fixed.sh"}
W="${CRYSTAL_TEST_DIR:-${TMPDIR:-/tmp}/crystal_tests}"
P="$W/payload_extract/payload"
MARK='__CRYSTAL_FANTASY_100_CM1142_PAYLOAD_BELOW__'

extract_payload(){
  [ -f "$P/SHA256SUMS.txt" ] && return 0
  mkdir -p "$W/payload_extract" || exit 1
  line=$(LC_ALL=C grep -an "^$MARK\$" "$INST" | head -n1 | cut -d: -f1)
  [ -n "$line" ] || { echo "payload marker not found in $INST" >&2; exit 1; }
  tail -n "+$((line+1))" "$INST" | tar -xzf - -C "$W/payload_extract" --no-same-owner || exit 1
}

run_case(){
  name=$1; un=$2; shift 2
  extract_payload
  T="$W/t_$name"; rm -rf "$T"; mkdir -p "$T/tmp"
  F="$T/fat"; CM="$F/ConsoleMode"; SG="$CM/themeconfig/section_groups"
  mkdir -p "$SG" "$CM/caches" "$T/usb0"
  cp "$P/recovery/ConsoleMode_arm.stock_1.1.4.2" "$CM/ConsoleMode_arm"
  printf '[APPLICATION]\ngameStyle=SS2\nvolume=7\n' > "$CM/config.ini"
  cp "$P"/baseline/themeconfig/section_groups/*.ini "$SG/"
  # User-modified INIs: drop NGP from Handheld and add Super Game Boy; drop Virtual Boy from Console
  awk '/^\[NEO GEO POCKET/{s=1;next} /^\[/{s=0} !s' "$SG/Handheld.ini" | sed 's/^\(consoleList *=.*\)$/\1,SUPER GAMEBOY/' > "$SG/h" &&
    printf '\n[SUPER GAMEBOY]\nromExts = .gb\n' >> "$SG/h" && mv "$SG/h" "$SG/Handheld.ini"
  awk '/^\[VIRTUAL BOY\]/{s=1;next} /^\[/{s=0} !s' "$SG/Console.ini" | sed 's/, *VIRTUAL BOY//' > "$SG/c" && mv "$SG/c" "$SG/Console.ini"
  echo '{"x":1}' > "$CM/caches/global_cache.json"
  if [ -n "${CONSOLE_TWEAK:-}" ]; then
    awk '/^\[3DO\]/{s=1} s && /^romExts/{print "romExts = .chd"; s=0; next} {print}' "$SG/Console.ini" > "$SG/c" && mv "$SG/c" "$SG/Console.ini"
  fi
  if [ -n "${LEGACY_SS4:-}" ]; then
    sed -i 's/gameStyle=SS2/gameStyle=SS4/' "$CM/config.ini"; mkdir -p "$F/Apps/CRysTal_Fantasy"
  fi
  if [ -n "${JAGUAR_OLD:-}" ]; then
    awk '/^\[/{j=(toupper($0)=="[JAGUAR CD]")} j && /^[[:space:]]*romDirs/{print "romDirs = /media/fat/games/JaguarCD/"; next} {print}' "$SG/Console.ini" > "$SG/c" && mv "$SG/c" "$SG/Console.ini"
  fi
  cp -a "$CM" "$T/pre_install_CM"

  CRYSTAL_FAT_ROOT="$F" TMPDIR="$T/tmp" sh "$INST" > "$T/install.log" 2>&1; echo "install exit=$?"
  echo "recovery: $(ls "$CM/CRysTal/recovery" | tr '\n' ' ')"
  cp "$CM/CRysTal/recovery/install_manifest.txt" "$T/" 2>/dev/null || true

  # Simulate use: playtime, menu logos, USB cache, optional user edit
  printf 'sys\trom\tt\t100\t1\n' > "$CM/CRysTal/state/playtime.journal"
  mkdir -p "$CM/CRysTal/menu_logos" "$T/usb0/CRysTal/cache"
  touch "$CM/CRysTal/menu_logos/a.png" "$T/usb0/CRysTal/cache/x.bin"
  [ -z "${USER_EDIT:-}" ] || sed -i 's#/media/fat/games/Jaguar/#/media/fat/games/MyJaguar/#' "$SG/Console.ini"

  CRYSTAL_FAT_ROOT="$F" CRYSTAL_USB_ROOTS="$T/usb0" sh "$un" "$@" > "$T/uninstall.log" 2>&1; echo "uninstall exit=$?"
  sed -n '/Uninstalling/,$p' "$T/uninstall.log"
  echo "== diff vs pre-install (excluding caches) =="
  # BusyBox diff (MiSTer) has no -x, so filter its output instead
  if diff -x a /dev/null /dev/null >/dev/null 2>&1; then
    diff -r -q "$T/pre_install_CM" "$CM" -x caches -x CRysTal
  else
    diff -r -q "$T/pre_install_CM" "$CM" | grep -E -v '/(caches|CRysTal)(/| |:|$)|: (caches|CRysTal)(/|$)'
  fi
  for f in Console.ini Handheld.ini Ports.ini; do
    cmp -s "$T/pre_install_CM/themeconfig/section_groups/$f" "$SG/$f" && echo "$f: identical to pre-install" || echo "$f: DIFFERS"
  done
  cmp -s "$T/pre_install_CM/ConsoleMode_arm" "$CM/ConsoleMode_arm" && echo "ConsoleMode_arm: stock" || echo "ConsoleMode_arm: NOT STOCK"
  echo "config.ini:"; sed 's/^/  /' "$CM/config.ini"
  echo "CRysTal dir:"; find "$CM/CRysTal" 2>/dev/null | sed "s#^$CM/##"
  echo "usb:"; find "$T/usb0" | sed "s#^$T/##"
  echo "Reset_Backups:"; find "$F/ConsoleMode_Reset_Backups" -maxdepth 2 2>/dev/null | sed "s#^$F/##"
}

# Only the final file listing, so the uninstaller's log lines can't match
listing(){ printf '%s\n' "$1" | sed -n '/^CRysTal dir:/,$p'; }
check(){ # check <label> <output> <grep-pattern> [absent]
  if [ "${4:-}" = absent ]; then
    printf '%s\n' "$2" | grep -q -- "$3" && r=FAIL || r=PASS
  else
    printf '%s\n' "$2" | grep -q -- "$3" && r=PASS || r=FAIL
  fi
  printf '%-4s %s\n' "$r" "$1"; [ "$r" = PASS ] || FAILS=$((FAILS+1))
}

if [ "${1:-}" = --all ]; then
  un=${2:-"$ROOT/Uninstall_CRysTal_Fantasy_1.00.sh"}
  FAILS=0
  echo "Testing $un"; echo "(full logs under $W)"
  o=$(run_case default "$un")
  check "default: INIs restored"             "$o" 'DIFFERS' absent
  check "default: stock frontend restored"   "$o" 'ConsoleMode_arm: stock'
  check "default: gameStyle restored"        "$o" 'gameStyle=SS2'
  check "default: CRysTal dir removed"       "$(listing "$o")" 'state/' absent
  check "default: USB cache removed"         "$(listing "$o")" 'usb0/CRysTal' absent
  check "default: user data archived"        "$o" 'user_data'
  o=$(CONSOLE_TWEAK=1 run_case merge "$un")
  check "merge: Console.ini restored"        "$o" 'Console.ini: identical'
  # With the install manifest, an INI edited after install is kept and its pre-install copy saved
  o=$(USER_EDIT=1 run_case edit "$un")
  check "edit: pre-uninstall INIs saved"     "$o" 'section_groups_before_uninstall'
  grep -q MyJaguar "$W"/t_edit/fat/ConsoleMode/themeconfig/section_groups/Console.ini 2>/dev/null && o=found || o=missing
  check "edit: edited Console.ini kept"      "$o" found
  cmp -s "$W"/t_edit/pre_install_CM/themeconfig/section_groups/Console.ini "$W"/t_edit/fat/ConsoleMode_Reset_Backups/*/section_groups_before_uninstall/pre_install/Console.ini 2>/dev/null && o=found || o=missing
  check "edit: pre-install copy saved"       "$o" found
  o=$(export CRYSTAL_RESTORE_ALL_INIS=1; USER_EDIT=1 run_case editall "$un")
  check "edit-all: Console.ini restored"     "$o" 'Console.ini: identical'
  grep -q MyJaguar "$W"/t_editall/fat/ConsoleMode_Reset_Backups/*/section_groups_before_uninstall/Console.ini 2>/dev/null && o=found || o=missing
  check "edit-all: saved copy keeps edit"    "$o" found
  o=$(run_case keep "$un" --keep-data)
  check "keep-data: state kept"              "$o" 'CRysTal/state/playtime.journal'
  check "keep-data: menu_logos removed"      "$(listing "$o")" 'menu_logos' absent
  o=$(run_case purge "$un" --purge)
  check "purge: CRysTal dir removed"         "$(listing "$o")" 'CRysTal/' absent
  o=$(LEGACY_SS4=1 run_case ss4 "$un")
  check "legacy SS4: gameStyle not forced"   "$o" 'gameStyle=SS4' absent
  o=$(JAGUAR_OLD=1 run_case jaguar "$un")
  check "jaguar: Console.ini restored"       "$o" 'Console.ini: identical'
  [ -f "$W/t_jaguar/install_manifest.txt" ] && o=$(cat "$W/t_jaguar/install_manifest.txt") || o=''
  check "manifest: written by installer"     "$o" '^hash [0-9a-f]* themeconfig/section_groups/Console.ini$'
  echo; [ "$FAILS" -eq 0 ] && echo "ALL PASSED" || echo "$FAILS FAILED"
  exit "$FAILS"
fi

[ $# -ge 2 ] || { sed -n '2,13p' "$0" | sed 's/^# \{0,1\}//'; exit 1; }
run_case "$@"
