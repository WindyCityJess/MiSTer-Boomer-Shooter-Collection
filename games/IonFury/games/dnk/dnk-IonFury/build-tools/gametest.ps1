# One test cycle of a Duke-engine game on the SS1 (NAM, WW2GI, PLATOONL):
# deploy a binary (optional), load the game's menu entry, start a new game
# from the main menu, play a while, take screenshots, report.
# usage: gametest.ps1 -Set NAM [-Binary <local eduke32>] [-PlaySeconds 40] [-Tag nam1] [-Resolution 320x240]
param([Parameter(Mandatory)][string]$Set, [string]$Binary, [int]$PlaySeconds = 40, [string]$Tag = '', [string]$Resolution = '', [switch]$NoKeys, [switch]$Attached)
$__r = $PSScriptRoot; while ($__r -and -not (Test-Path (Join-Path $__r 'tools\env.ps1'))) { $__r = Split-Path $__r -Parent }; if (-not $__r) { $__r = $env:EDUKE32 }; . (Join-Path $__r 'tools\env.ps1')   # EDUKE32, SS1_HOST, SCRATCH
$ErrorActionPreference = 'Stop'
$sp = $env:SCRATCH
$env:SSH_ASKPASS = "$env:USERPROFILE\.ssh\ss1_askpass.cmd"; $env:SSH_ASKPASS_REQUIRE = 'force'; $env:DISPLAY = 'x'
$ssh = 'C:\Windows\System32\OpenSSH\ssh.exe'; $scp = 'C:\Windows\System32\OpenSSH\scp.exe'; $h = "root@$env:SS1_HOST"
$games = @{
    NAM      = @{ dir = 'EDuke32_NAM';   mgl = 'dnk-NAM.mgl';                    log = 'nam' }
    WW2GI    = @{ dir = 'EDuke32_WW2GI'; mgl = 'dnk-WWII GI.mgl';                log = 'ww2gi' }
    PLATOONL = @{ dir = 'EDuke32_WW2GI'; mgl = 'dnk-WWII GI Platoon Leader.mgl'; log = 'platoonl' }
    ZOMBIECRISIS = @{ dir = 'EDuke32_ZOMBIECRISIS'; mgl = 'dnk-Zombie Crisis.mgl'; log = 'zombiecrisis' }
    DUKEPLUS = @{ dir = 'EDuke32_DUKEPLUS'; mgl = 'dnk-DN3D DukePlus.mgl'; log = 'dukeplus' }
    AWOL = @{ dir = 'EDuke32_AWOL'; mgl = 'dnk-AWOL.mgl'; log = 'awol' }
    TEKWAR = @{ dir = 'jfSW_TEKWAR'; mgl = 'dnk-TekWar.mgl'; log = 'tekwar'; prog = 'jftekwar' }
    WHAVEN = @{ dir = 'jfSW_WHAVEN'; mgl = 'dnk-Witchaven.mgl'; log = 'whaven'; prog = 'jfwhaven' }
    WHAVEN2 = @{ dir = 'jfSW_WHAVEN2'; mgl = 'dnk-Witchaven2.mgl'; log = 'whaven2'; prog = 'jfwhaven2' }
    CORR8 = @{ dir = 'jfSW_CORR8'; mgl = 'dnk-Corridor 8.mgl'; log = 'corr8'; prog = 'jfcorr8' }
    FURY = @{ dir = 'EDuke32_FURY'; mgl = 'dnk-Ion Fury.mgl'; log = 'fury'; prog = 'fury'; env = 'fury_env.sh' }
    CORR7 = @{ dir = 'ECWolf_CORR7'; mgl = 'dnk-Corridor 7.mgl'; log = 'ec7wolf'; prog = 'ec7wolf'; core = 'ECWolf'; env = 'unused_env.sh' }
}
$g = $games[$Set]; if (-not $g) { throw "unknown set $Set" }
if (-not $g.prog) { $g.prog = 'eduke32' }
if (-not $g.env) { $g.env = 'eduke32_env.sh' }
if (-not $g.core) { $g.core = if ($g.dir -like 'jfSW*') { 'jfSW' } else { 'EDuke32' } }
$GD = "/media/fat/games/dnk/$($g.dir)"; $L = "/tmp/$($g.log).log"
if (-not $Tag) { $Tag = $g.log }
if (-not $Attached) {
# never take the SS1 away from Jess: only a MENU or one of these ports may be replaced
$core = (& $ssh $h "cat /tmp/CORENAME").Trim()
if ($core -ne 'MENU' -and $core -notlike 'jfSW_*' -and $core -notlike 'EDuke32_*' -and $core -notlike 'ECWolf_*' -and $core -ne 'EDuke32' -and $core -ne 'jfSW') { throw "the SS1 is running $core (not ours): not loading $Set" }
if ($Binary) { & $scp -q $Binary "${h}:$GD/eduke32.new"; if ($LASTEXITCODE) { throw 'upload failed' } }
$envLine = 'export MISTER_HYBRID_MAXTICS=auto MISTER_HYBRID_RUMBLELOG=1'
if ($Resolution) { $envLine += " MISTER_HYBRID_RESOLUTION=$Resolution" }
& $ssh $h @"
for p in fury eduke32 jftekwar jfwhaven jfwhaven2 jfcorr8 ec7wolf; do if pidof `$p >/dev/null; then echo 'load_core /media/fat/menu.rbf' > /dev/MiSTer_cmd; for i in 1 2 3 4 5 6 7 8 9 10; do pidof `$p >/dev/null || break; sleep 1; done; fi; done
for i in 1 2 3 4 5 6 7 8 9 10; do [ "`$(cat /tmp/CORENAME)" = MENU ] && break; sleep 1; done
cd $GD
[ -f eduke32.new ] && mv -f eduke32.new $($g.prog) && chmod +x $($g.prog)
printf '%s\n' '$envLine' > $($g.env)
md5sum $($g.prog) | cut -c1-12
sleep 6
for try in 1 2 3; do
  echo 'load_core /media/fat/_Other/$($g.mgl)' > /dev/MiSTer_cmd
  for i in `$(seq 1 15); do sleep 1; [ "`$(cat /tmp/CORENAME)" != MENU ] && break; done
  [ "`$(cat /tmp/CORENAME)" != MENU ] && break
  echo "launch `$try ignored, retrying"; sleep 5
done
cat /tmp/CORENAME; echo
"@
}
"launched $(Get-Date -Format T); waiting for the game"
& $ssh $h "for i in `$(seq 1 90); do grep -q 'mister: the screen' $L 2>/dev/null && break; pidof $($g.prog) >/dev/null || [ `$i -lt 20 ] || break; sleep 1; done; sleep 8; pidof $($g.prog) || echo 'NOT RUNNING'; grep -n -i 'error\|warning\|fail\|mister:' $L | head -20; echo ---; tail -n 5 $L"
$shots = @()
function Shot($name) {
    $f = & $ssh $h "echo screenshot > /dev/MiSTer_cmd; sleep 3; ls -t /media/fat/screenshots/$($g.core) | head -1"
    & $scp -q "root@$($env:SS1_HOST):/media/fat/screenshots/$($g.core)/$f" "$sp\diag\${Tag}_$name.png"
    $script:shots += "$sp\diag\${Tag}_$name.png"
}
Shot 'a_menu'
if (-not $NoKeys) {
    & "$sp\sendkeys.ps1" KEY_ENTER wait:2000 KEY_ENTER wait:2000 KEY_ENTER wait:2000 KEY_ENTER -Gap 300 | Out-Null
    "keys sent $(Get-Date -Format T); waiting for the level"
    & $ssh $h "for i in `$(seq 1 90); do grep -q -E 'E[0-9]+L[0-9]+:|Entering:' $L && break; sleep 1; done; grep -E 'E[0-9]+L[0-9]+:|Entering:|Cache|tics' $L | tail -4"
    Start-Sleep 12
    Shot 'b_level'
    "playing $PlaySeconds s"
    & "$sp\sendkeys.ps1" "hold:KEY_W:3000" wait:500 "hold:KEY_D:1500" wait:300 "hold:KEY_W:3000" -Gap 200 | Out-Null
    Start-Sleep ([Math]::Max(1, $PlaySeconds - 12))
    Shot 'c_play'
}
& $ssh $h "P=`$(pidof $($g.prog)) && grep VmRSS /proc/`$P/status || echo 'NOT RUNNING'; free -m | sed -n 2p; grep -c '' $L; grep -i -n 'crash\|signal\|backtrace\|error' $L | head; tail -n 6 $L"
Add-Type -AssemblyName System.Drawing
foreach ($f in $shots) {
    $img = [System.Drawing.Image]::FromFile($f)
    $bmp = New-Object System.Drawing.Bitmap([int]$img.Width, [int]$img.Height, [System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
    $gr = [System.Drawing.Graphics]::FromImage($bmp); $gr.DrawImage($img, 0, 0, [int]$img.Width, [int]$img.Height); $gr.Dispose()
    $out = $f -replace '\.png$', '_rgb.png'; $bmp.Save($out, [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose(); $img.Dispose(); "$out $($bmp.Width)x$($bmp.Height)"
}
