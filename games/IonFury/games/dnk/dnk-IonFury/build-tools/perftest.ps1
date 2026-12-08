# One measured run of an EDuke32 set on the SS1 for the performance goal (PERF.md): the game is started
# straight into a level from the command line (no key presses: MISTER_HYBRID_ARGS, which the launcher
# passes on), the player stands at the start for -Seconds, screenshots carry the engine's fps counter
# (r_showfps 1, autoexec.cfg for this run only), the log's pacing lines ("300 frames to the core") and
# CON profile lines are kept. Env/autoexec/binary of the set are restored afterwards; the SS1 goes back
# to the menu. Only when the SS1 is at the MENU (approved by Jess 2026-11-24 for measurement).
# usage: perftest.ps1 -Set AWOL|EHIGHWAYS|DN3D [-Env 'export MISTER_HYBRID_RENDERTHREAD=0'] [-Binary <local eduke32>]
#        [-Seconds 45] [-Tag awol_rt0] [-Shots 4]
param([Parameter(Mandatory)][string]$Set, [string]$Env = '', [string]$Binary = '', [int]$Seconds = 45, [string]$Tag = '', [int]$Shots = 4)
$__r = $PSScriptRoot; while ($__r -and -not (Test-Path (Join-Path $__r 'tools\env.ps1'))) { $__r = Split-Path $__r -Parent }; if (-not $__r) { $__r = $env:EDUKE32 }; . (Join-Path $__r 'tools\env.ps1')   # EDUKE32, SS1_HOST, SCRATCH
$ErrorActionPreference = 'Stop'
$out = Join-Path $env:EDUKE32 'tools\MiSTer_Tools\tools\perf\perf-reports\runs'; New-Item -ItemType Directory -Force $out | Out-Null
$env:SSH_ASKPASS = "$env:USERPROFILE\.ssh\ss1_askpass.cmd"; $env:SSH_ASKPASS_REQUIRE = 'force'; $env:DISPLAY = 'x'
$ssh = 'C:\Windows\System32\OpenSSH\ssh.exe'; $scp = 'C:\Windows\System32\OpenSSH\scp.exe'; $h = "root@$env:SS1_HOST"
$games = @{
    AWOL      = @{ dir = 'EDuke32_AWOL';      mgl = 'dnk-AWOL.mgl';               log = 'awol';      args = '-v1 -l1 -s2' }
    EHIGHWAYS = @{ dir = 'EDuke32_EHIGHWAYS'; mgl = 'dnk-Electric Highways.mgl';  log = 'ehighways'; args = '-v2 -l11 -s2' }
    DN3D      = @{ dir = 'EDuke32';           mgl = 'dnk-Duke Nukem 3D.mgl';      log = 'eduke32';   args = '-v1 -l1 -s2' }
    NAM       = @{ dir = 'EDuke32_NAM';       mgl = 'dnk-NAM.mgl';                log = 'nam';       args = '-v1 -l1 -s2' }
    LIQUIDATOR = @{ dir = 'EDuke32_LIQUIDATOR'; mgl = 'dnk-Liquidator.mgl';      log = 'liquidator'; args = '-v1 -l1 -s2' }
    PAINTBRAWL = @{ dir = 'EDuke32_PAINTBRAWL'; mgl = 'dnk-Extreme Paintbrawl.mgl'; log = 'paintbrawl'; args = '-v1 -l1 -s2' }
    AGEOFEVIL = @{ dir = 'EDuke32_AGEOFEVIL'; mgl = 'dnk-Age of Evil.mgl';        log = 'ageofevil'; args = '-v1 -l1 -s2' }
    PLATOONL  = @{ dir = 'EDuke32_WW2GI';     mgl = 'dnk-WWII GI Platoon Leader.mgl'; log = 'platoonl'; args = '-v1 -l1 -s2' }
    WW2GI     = @{ dir = 'EDuke32_WW2GI';     mgl = 'dnk-WWII GI.mgl';            log = 'ww2gi';     args = '-v1 -l1 -s2' }
    FURY      = @{ dir = 'EDuke32_FURY';      mgl = 'dnk-Ion Fury.mgl';           log = 'fury';      args = '-v1 -l1 -s2'; prog = 'fury'; envfile = 'fury_env.sh' }
}
$g = $games[$Set]; if (-not $g) { throw "unknown set $Set" }
if (-not $Tag) { $Tag = $g.log }
if (-not $g.prog) { $g.prog = 'eduke32' }; if (-not $g.envfile) { $g.envfile = 'eduke32_env.sh' }
$GD = "/media/fat/games/dnk/$($g.dir)"; $L = "/tmp/$($g.log).log"; $P = $g.prog; $E = $g.envfile
$core = (& $ssh -o ConnectTimeout=5 $h 'cat /tmp/CORENAME').Trim()
if ($core -ne 'MENU') { throw "the SS1 is running ${core}: not starting a measurement" }
if ($Binary) { & $scp -q $Binary "${h}:$GD/$P.perftest"; if ($LASTEXITCODE) { throw 'upload failed' } }
$envB64 = [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($Env))
$prep = @"
set -e
cd $GD
# the launcher passes MISTER_HYBRID_ARGS (from eduke32_env.sh) to the engine: added once
grep -q 'MISTER_HYBRID_ARGS' danik_hybrid_launch.sh || sed -i 's|"`$GAMEDIR/$P" -usecwd -nosetup|"`$GAMEDIR/$P" `${MISTER_HYBRID_ARGS:-} -usecwd -nosetup|' danik_hybrid_launch.sh
echo "launcher passes args: `$(grep -c 'MISTER_HYBRID_ARGS' danik_hybrid_launch.sh || true)" 
cp -f $E /tmp/perftest_env.bak; cp -f autoexec.cfg /tmp/perftest_autoexec.bak 2>/dev/null || : > /tmp/perftest_autoexec.bak
[ -f $P.perftest ] && { cp -f $P /tmp/perftest_eduke32.bak; mv -f $P.perftest $P; chmod +x $P; }
echo "$envB64" | base64 -d >> eduke32_env.sh; printf '\nexport MISTER_HYBRID_ARGS="$($g.args)"\n' >> eduke32_env.sh
printf '\nr_showfps 1\n' >> autoexec.cfg
echo "engine `$(md5sum $P | cut -c1-8)"; grep -v '^#' $E | grep .
rm -f $L
sleep 2
for try in 1 2 3; do
  echo 'load_core /media/fat/_Other/$($g.mgl)' > /dev/MiSTer_cmd
  for i in `$(seq 1 15); do sleep 1; [ "`$(cat /tmp/CORENAME)" != MENU ] && break; done
  [ "`$(cat /tmp/CORENAME)" != MENU ] && break
  sleep 5
done
cat /tmp/CORENAME; echo
for i in `$(seq 1 120); do grep -q -E 'E[0-9]+L[0-9]+:|Entering:|error\(s\) in CON|Cache time' $L 2>/dev/null && break; sleep 1; done
grep -E 'E[0-9]+L[0-9]+:|Entering:|RENDERTHREAD|MAXTICS|Built |Found .* warning' $L | tail -6
"@
"prep + launch $(Get-Date -Format T)"
& $ssh $h $prep
$shotFiles = @()
$step = [Math]::Max(5, [int]($Seconds / $Shots))
for ($i = 1; $i -le $Shots; $i++) {
    Start-Sleep $step
    $f = (& $ssh $h "echo screenshot > /dev/MiSTer_cmd; sleep 4; f=`$(ls -t /media/fat/screenshots/EDuke32 | head -1); a=0; for i in 1 2 3 4 5 6; do b=`$(stat -c %s /media/fat/screenshots/EDuke32/`$f); [ `$b -gt 0 ] && [ `$b = `$a ] && break; a=`$b; sleep 1; done; echo `$f").Trim()
    if ($f) { & $scp -q "${h}:/media/fat/screenshots/EDuke32/$f" "$out\${Tag}_shot$i.png"; $shotFiles += "$out\${Tag}_shot$i.png" }
}
$done = @"
cd $GD
echo '--- pacing (300-frame lines)'; grep -c '300 frames to the core' $L; grep '300 frames to the core' $L | tail -6
echo '--- con profile'; grep 'mister con:' $L | tail -4 | cut -c1-400
echo '--- crash?'; grep -i 'mister crash\|Found .* error' $L | head -3
PID=`$(pidof $P) && grep VmRSS /proc/`$PID/status
echo 'load_core /media/fat/menu.rbf' > /dev/MiSTer_cmd
for i in `$(seq 1 20); do pidof $P >/dev/null || break; sleep 1; done
sleep 2
cp -f /tmp/perftest_env.bak $E; cp -f /tmp/perftest_autoexec.bak autoexec.cfg
[ -f /tmp/perftest_eduke32.bak ] && { mv -f /tmp/perftest_eduke32.bak $P; chmod +x $P; }
echo "restored: engine `$(md5sum $P | cut -c1-8); env lines `$(grep -c . $E); core `$(cat /tmp/CORENAME)"
"@
& $ssh $h $done
& $scp -q "${h}:/media/fat/logs/dnk/$($g.dir)/$($g.log).log" "$out\$Tag.log" 2>$null
"screenshots: $($shotFiles -join ', ')"
"log: $out\$Tag.log"
