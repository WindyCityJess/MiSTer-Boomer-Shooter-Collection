# Soak test on the SS1: deploy a binary, start a level, move around for a while
# (forward, turns, fire, use), then collect stats and crash lines and put the
# stable build back.
# usage: soak.ps1 -Binary <path> -Minutes 8 [-Env '...'] [-Restore <stable fury path>]
param([string]$Binary, [int]$Minutes = 8, [string]$Env = 'MISTER_HYBRID_MAXTICS=2', [string]$Restore = '')
$__r = $PSScriptRoot; while ($__r -and -not (Test-Path (Join-Path $__r 'tools\env.ps1'))) { $__r = Split-Path $__r -Parent }; if (-not $__r) { $__r = $env:EDUKE32 }; . (Join-Path $__r 'tools\env.ps1')   # EDUKE32, SS1_HOST, SCRATCH
$ErrorActionPreference = 'Continue'
$sp = $env:SCRATCH
$env:SSH_ASKPASS = "$env:USERPROFILE\.ssh\ss1_askpass.cmd"; $env:SSH_ASKPASS_REQUIRE = 'force'; $env:DISPLAY = 'x'
$ssh = 'C:\Windows\System32\OpenSSH\ssh.exe'; $scp = 'C:\Windows\System32\OpenSSH\scp.exe'; $h = "root@$env:SS1_HOST"

& "$sp\cycle.ps1" -Binary $Binary -PlaySeconds 15 -Env $Env 2>&1 | Select-Object -Last 2
"moving for $Minutes minutes from $(Get-Date -Format T)"
$end = (Get-Date).AddMinutes($Minutes); $round = 0
while ((Get-Date) -lt $end) {
    $round++
    & "$sp\sendkeys.ps1" hold:KEY_W:2500 wait:200 hold:KEY_RIGHT:900 wait:200 hold:KEY_W:2000 wait:200 hold:KEY_LEFTCTRL:400 wait:300 hold:KEY_LEFT:1800 wait:200 KEY_E wait:300 hold:KEY_W:1500 wait:200 hold:KEY_SPACE:300 -Gap 150 2>&1 | Out-Null
    if ($round % 6 -eq 0) { & $ssh $h 'echo screenshot > /dev/MiSTer_cmd' }
    $alive = & $ssh $h 'pidof fury >/dev/null && echo alive || echo dead'
    if ($alive -ne 'alive') { "game died at round $round, $(Get-Date -Format T)"; break }
}
"done moving $(Get-Date -Format T)"
& $scp -q "$sp\levelstats.sh" "${h}:/tmp/levelstats.sh"
& $ssh $h 'sh /tmp/levelstats.sh; echo === events; grep -n "signal\|backtrace\|^  0x\|corrupted\|sectorborder\|numscans\|Caught\|malloc\|Entering\|exit code" /tmp/fury.log /media/fat/logs/dnk/EDuke32_FURY/fury.log 2>/dev/null | head -30; echo === trace; od -An -tu4 -w16 /tmp/fury_trace.bin 2>/dev/null | head -4; echo === state; pidof fury || echo "fury not running"; free -m | sed -n 2p; cp /tmp/eduke32_prof.bin /tmp/prof_soak.bin 2>/dev/null; ls -t /media/fat/screenshots/EDuke32 | head -3'
if ($Restore) {
    & $scp -q $Restore "${h}:/media/fat/games/dnk/EDuke32_FURY/fury.good"
    & $ssh $h 'cd /media/fat/games/dnk/EDuke32_FURY && mv -f fury.good fury && chmod +x fury && md5sum fury | cut -c1-12; printf "export MISTER_HYBRID_MAXTICS=2\n" > fury_env.sh'
    "stable build restored"
}
