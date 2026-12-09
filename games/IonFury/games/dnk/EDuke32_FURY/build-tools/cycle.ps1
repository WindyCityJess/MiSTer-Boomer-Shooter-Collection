# One test cycle on the SS1: deploy a fury binary (optional), restart Ion Fury,
# start a new game from the menu, let it play, collect the profile lines.
# usage: cycle.ps1 [-Binary <local path>] [-PlaySeconds 60] [-Env 'MISTER_HYBRID_MAXTICS=2']
param([string]$Binary, [int]$PlaySeconds = 60, [string]$Env = '', [switch]$Shots)
$__r = $PSScriptRoot; while ($__r -and -not (Test-Path (Join-Path $__r 'tools\env.ps1'))) { $__r = Split-Path $__r -Parent }; if (-not $__r) { $__r = $env:EDUKE32 }; . (Join-Path $__r 'tools\env.ps1')   # EDUKE32, SS1_HOST, SCRATCH
$ErrorActionPreference = 'Stop'
$sp = $env:SCRATCH
$env:SSH_ASKPASS = "$env:USERPROFILE\.ssh\ss1_askpass.cmd"; $env:SSH_ASKPASS_REQUIRE = 'force'; $env:DISPLAY = 'x'
$ssh = 'C:\Windows\System32\OpenSSH\ssh.exe'; $scp = 'C:\Windows\System32\OpenSSH\scp.exe'; $h = "root@$env:SS1_HOST"
$G = '/media/fat/games/dnk/EDuke32_FURY'

if ($Binary) { & $scp -q $Binary "${h}:$G/fury.new"; if ($LASTEXITCODE) { throw 'upload failed' } }
# environment for the game: an export line the launch script sources (removed when empty)
$envLine = if ($Env) { "export $Env" } else { '' }
& $ssh $h @"
if pidof fury >/dev/null; then echo 'load_core /media/fat/menu.rbf' > /dev/MiSTer_cmd; for i in 1 2 3 4 5 6 7 8 9 10; do pidof fury >/dev/null || break; sleep 1; done; fi
for i in 1 2 3 4 5 6 7 8 9 10; do [ "`$(cat /tmp/CORENAME)" = MENU ] && break; sleep 1; done
cd $G
[ -f fury.new ] && mv -f fury.new fury && chmod +x fury
grep -q 'fury_env.sh' danik_hybrid_launch.sh || sed -i 's|^export MISTER_HYBRID_JN=|[ -f "\$GAMEDIR/fury_env.sh" ] \&\& . "\$GAMEDIR/fury_env.sh"\nexport MISTER_HYBRID_JN=|' danik_hybrid_launch.sh
printf '%s\n' '$envLine' > fury_env.sh
sleep 5
echo 'load_core /media/fat/_Other/dnk-Ion Fury.mgl' > /dev/MiSTer_cmd
sleep 8; [ "`$(cat /tmp/CORENAME)" = MENU ] && { echo 'retrying the launch'; echo 'load_core /media/fat/_Other/dnk-Ion Fury.mgl' > /dev/MiSTer_cmd; }
"@
"restarted $(Get-Date -Format T); waiting for the menu"
# wait for the main menu (the profiler's 300-frame lines start there)
& $ssh $h 'for i in $(seq 1 120); do grep -q "300 frames" /tmp/fury.log 2>/dev/null && break; sleep 1; done; sleep 3; grep -c "" /tmp/fury.log'
& "$sp\sendkeys.ps1" KEY_ENTER wait:2000 KEY_ENTER wait:2000 KEY_ENTER wait:2000 KEY_ENTER -Gap 300
"keys sent $(Get-Date -Format T); waiting for the level"
if ($Shots) { & $ssh $h 'sleep 15; echo screenshot > /dev/MiSTer_cmd; sleep 15; echo screenshot > /dev/MiSTer_cmd; sleep 2; ls -t /media/fat/screenshots/EDuke32 | head -2' }
& $ssh $h 'for i in $(seq 1 240); do grep -q "Entering:" /tmp/fury.log && break; sleep 1; done; grep "Entering:\|Cache time\|MAXTICS\|at most" /tmp/fury.log'
"in level $(Get-Date -Format T); playing $PlaySeconds s"
& $ssh $h "sleep $PlaySeconds; echo screenshot > /dev/MiSTer_cmd; P=`$(pidof fury); grep VmRSS /proc/`$P/status; free -m | sed -n 2p; awk '/Entering:/{on=1} on && /mister profile/' /tmp/fury.log > /tmp/fury_prof_level.txt; wc -l < /tmp/fury_prof_level.txt; tail -n 12 /tmp/fury_prof_level.txt"
