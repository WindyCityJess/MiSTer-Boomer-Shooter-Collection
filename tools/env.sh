# The repository's shared settings for the build and deploy scripts (bash: Git Bash or WSL). Sourced, not run.
#   EDUKE32   the repository root (found from this file)
#   SS1_HOST  the MiSTer to deploy to (address or host name)
#   SCRATCH   a folder for build output, logs and screenshots
#   WINHOME   the Windows user folder (as WSL or Git Bash sees it)
# Machine-specific values go in local.env at the repository root (git-ignored), e.g.
#   SS1_HOST=192.0.2.10
#   SCRATCH=/mnt/c/Users/me/Temp/eduke32
EDUKE32="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
export EDUKE32
if [ -f "$EDUKE32/local.env" ]; then
    set -a; . <(tr -d '\r' < "$EDUKE32/local.env"); set +a
fi
: "${SS1_HOST:=mister.local}"
: "${WINHOME:=${EDUKE32%/Desktop/*}}"
: "${SCRATCH:=${TMPDIR:-/tmp}/eduke32}"
mkdir -p "$SCRATCH" 2>/dev/null
export SS1_HOST WINHOME SCRATCH
# wsl.exe started from here gets the same values, paths translated
export WSLENV="EDUKE32/p:SCRATCH/p:WINHOME/p:SS1_HOST${WSLENV:+:$WSLENV}"
