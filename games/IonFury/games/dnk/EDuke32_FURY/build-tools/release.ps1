# Build the release binary (PGO), export the full source patch, update the
# staging folder, deploy to the SS1 and restart the game.
# usage: release.ps1 [-MaxTics auto|2] [-NoRestart]
param([string]$MaxTics = 'auto', [switch]$NoRestart, [string]$PostExit = '')
$__r = $PSScriptRoot; while ($__r -and -not (Test-Path (Join-Path $__r 'tools\env.ps1'))) { $__r = Split-Path $__r -Parent }; if (-not $__r) { $__r = $env:EDUKE32 }; . (Join-Path $__r 'tools\env.ps1')   # EDUKE32, SS1_HOST, SCRATCH
$ErrorActionPreference = 'Stop'
$sp = $env:SCRATCH
$st = Join-Path $env:EDUKE32 'games\IonFury\games\dnk\EDuke32_FURY'
$env:SSH_ASKPASS = "$env:USERPROFILE\.ssh\ss1_askpass.cmd"; $env:SSH_ASKPASS_REQUIRE = 'force'; $env:DISPLAY = 'x'
$ssh = 'C:\Windows\System32\OpenSSH\ssh.exe'; $scp = 'C:\Windows\System32\OpenSSH\scp.exe'; $h = "root@$env:SS1_HOST"
$G = '/media/fat/games/dnk/EDuke32_FURY'

@'
cd ~/ionfury/EDuke32_MiSTer
SP=$SCRATCH
bash $SP/wsl_pgo.sh use release 2>&1 | grep -i "error\|fury.use" | tail -4
cp build/fury-pgo/fury.use-release $SP/fury.release && echo "release copied"
cd eduke32 && git diff > $SP/ionfury-mister.patch && git diff --stat | tail -1
cd .. && git diff > $SP/mister-outer.patch 2>/dev/null; wc -l $SP/mister-outer.patch
'@ -replace "`r", '' | Set-Content -NoNewline -Encoding ascii "$sp\q_release.sh"
wsl -d Ubuntu -- bash "$SCRATCH/q_release.sh"
if (-not (Test-Path "$sp\fury.release")) { throw 'no release binary' }

# staging
Copy-Item -Force "$st\fury" "$st\fury.prev"
Copy-Item -Force "$sp\fury.release" "$st\fury"
Copy-Item -Force "$sp\ionfury-mister.patch" "$st\ionfury-mister.patch"
"export MISTER_HYBRID_MAXTICS=$MaxTics`n" | Set-Content -NoNewline -Encoding ascii "$st\fury_env.sh"
foreach ($f in 'wsl_pgo.sh','gdbsoak.ps1','soak.ps1','release.ps1','patch_rpc.py','patch_trace.py','patch_rtfixes2.py','cycle.ps1') { Copy-Item -Force "$sp\$f" "$st\build-tools\$f" }
"staging fury md5 " + (Get-FileHash -Algorithm MD5 "$st\fury").Hash.ToLower().Substring(0, 12)

# SS1
& $scp -q "$st\fury" "${h}:$G/fury.new"
& $scp -q "$st\fury_env.sh" "${h}:$G/fury_env.sh"
& $scp -q "$st\ionfury-mister.patch" "${h}:$G/ionfury-mister.patch"
if ($NoRestart) {
    & $ssh $h "cd $G && mv -f fury.new fury && chmod +x fury && md5sum fury | cut -c1-12; cat fury_env.sh"
} else {
    & $ssh $h @"
if pidof fury >/dev/null; then echo 'load_core /media/fat/menu.rbf' > /dev/MiSTer_cmd; for i in 1 2 3 4 5 6 7 8 9 10; do pidof fury >/dev/null || break; sleep 1; done; fi
for i in 1 2 3 4 5 6 7 8 9 10; do [ "`$(cat /tmp/CORENAME)" = MENU ] && break; sleep 1; done
cd $G && mv -f fury.new fury && chmod +x fury && md5sum fury | cut -c1-12; cat fury_env.sh
$PostExit
sleep 4; echo 'load_core /media/fat/_Other/dnk-Ion Fury.mgl' > /dev/MiSTer_cmd
sleep 8; [ "`$(cat /tmp/CORENAME)" = MENU ] && { echo 'load_core /media/fat/_Other/dnk-Ion Fury.mgl' > /dev/MiSTer_cmd; sleep 8; }
sleep 20; pidof fury && grep -m3 "3D view\|tics a frame\|paced" /tmp/fury.log
"@
}
