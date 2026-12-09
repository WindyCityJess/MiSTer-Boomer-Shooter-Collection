#!/bin/bash
. "$(d="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"; while [ "$d" != / ] && [ ! -f "$d/tools/env.sh" ]; do d="$(dirname "$d")"; done; echo "${d%/}")/tools/env.sh" 2>/dev/null || . "${EDUKE32:?set EDUKE32 to the repository root}/tools/env.sh"   # EDUKE32, SS1_HOST, SCRATCH, WINHOME
# Install the relinked game programs on the SS1 (rumble strength library, 2026-12-02): upload as .new,
# then rotate .prev -> .prev2, current -> .prev, .new -> current. A running program keeps its old inode,
# so this is safe while a set runs. Only the games that call rumble are installed.
export SSH_ASKPASS="$USERPROFILE/.ssh/ss1_askpass.cmd" SSH_ASKPASS_REQUIRE=force DISPLAY=x
SSH="/c/Windows/System32/OpenSSH/ssh.exe -o StrictHostKeyChecking=no -o ConnectTimeout=10"
SCP="/c/Windows/System32/OpenSSH/scp.exe -q -o StrictHostKeyChecking=no"
H=root@$SS1_HOST
S="${1:-/tmp/relinked}"  # the folder relink_games.sh filled
G=/media/fat/games/dnk

# <local file> <remote path>
PAIRS=(
  "jftekwar   $G/jfSW_TEKWAR/jftekwar"
  "jfwhaven   $G/jfSW_WHAVEN/jfwhaven"
  "jfwhaven2  $G/jfSW_WHAVEN2/jfwhaven2"
  "jfcorr8    $G/jfSW_CORR8/jfcorr8"
  "ec7wolf    $G/ECWolf_CORR7/ec7wolf"
  "crispy-doom $G/CrispyDoom/CrispyDoom"
  "crispy-heretic $G/CrispyDoom/CrispyHeretic.dpad"
  "crispy-hexen   $G/CrispyDoom/CrispyHexen.dpad"
  "crispy-strife  $G/CrispyDoom/CrispyStrife.dpad"
  "fury       $G/EDuke32_FURY/fury"
)
for set in EDuke32 EDuke32_AGEOFEVIL EDuke32_AWOL EDuke32_BORGNUKEM EDuke32_DUKEPLUS EDuke32_EHIGHWAYS EDuke32_LIQUIDATOR EDuke32_NAM EDuke32_PAINTBRAWL EDuke32_PLUNDER EDuke32_WW2GI EDuke32_ZOMBIECRISIS; do
  PAIRS+=("eduke32    $G/$set/eduke32")
done

ROTATE=""
for p in "${PAIRS[@]}"; do
  set -- $p; local_f="$S/$1"; remote="$2"
  [ -f "$local_f" ] || { echo "missing $local_f"; continue; }
  $SCP "$local_f" "$H:$remote.new" || { echo "upload failed: $remote"; continue; }
  ROTATE="$ROTATE T=$remote; if [ -f \$T ]; then [ -f \$T.prev ] && mv -f \$T.prev \$T.prev2; cp -p \$T \$T.prev; fi; mv -f \$T.new \$T; chmod +x \$T; echo \"\$(md5sum \$T | cut -c1-8) \$(stat -c %s \$T) \$T\";"
done
$SSH $H "$ROTATE"
