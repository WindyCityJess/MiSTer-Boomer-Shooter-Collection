# Pulls new diagnostic reports from the SS1 (games/dnk/diagnostics/*.zip, saved from the OSD's "Save
# Diagnostic Report") into the repository's tools\MiSTer_Tools\tools\perf\perf-reports\ and appends their frame-rate rows to PERF.md
# (perf_report.py). Read-only on the SS1; quiet when it is off. Run daily by \Jess\MiSTer Perf Pull.
$__r = $PSScriptRoot; while ($__r -and -not (Test-Path (Join-Path $__r 'tools\env.ps1'))) { $__r = Split-Path $__r -Parent }; if (-not $__r) { $__r = $env:EDUKE32 }; . (Join-Path $__r 'tools\env.ps1')   # EDUKE32, SS1_HOST, SCRATCH
$ErrorActionPreference = 'Stop'
$ssh = 'C:\Windows\System32\OpenSSH\ssh.exe'; $scp = 'C:\Windows\System32\OpenSSH\scp.exe'; $h = "root@$env:SS1_HOST"
$env:SSH_ASKPASS = "$env:USERPROFILE\.ssh\ss1_askpass.cmd"; $env:SSH_ASKPASS_REQUIRE = 'force'; $env:DISPLAY = 'x'
$root = $env:EDUKE32; $dir = Join-Path $root 'tools\MiSTer_Tools\tools\perf\perf-reports'; $perf = Join-Path $root 'tools\MiSTer_Tools\tools\perf\PERF.md'
$py = "$env:LOCALAPPDATA\Python\pythoncore-3.14-64\python.exe"
$tool = Join-Path $root 'games\IonFury\games\dnk\EDuke32_FURY\build-tools\perf_report.py'
$log = Join-Path $dir 'perf_pull.log'
New-Item -ItemType Directory -Force $dir | Out-Null
function Log($m) { "$(Get-Date -Format 'yyyy-MM-dd HH:mm') $m" | Add-Content $log }
$list = & $ssh -o ConnectTimeout=5 -o StrictHostKeyChecking=no $h 'ls /media/fat/games/dnk/diagnostics/*.zip 2>/dev/null' 2>$null
if (-not $list) { Log 'SS1 not reachable or no reports'; exit 0 }
$new = @()
foreach ($remote in ($list -split "`n")) {
    $remote = $remote.Trim(); if (-not $remote) { continue }
    $name = Split-Path $remote -Leaf; $local = Join-Path $dir $name
    if (Test-Path $local) { continue }
    & $scp -q -o StrictHostKeyChecking=no "${h}:$remote" $local 2>$null
    if (Test-Path $local) { $new += $local }
}
if ($new.Count -eq 0) { Log 'no new reports'; exit 0 }
$out = & $py -I $tool --perf $perf @new 2>&1
Log ("pulled " + $new.Count + ": " + (($new | ForEach-Object { Split-Path $_ -Leaf }) -join ', '))
Log ($out | Select-Object -Last 1)
