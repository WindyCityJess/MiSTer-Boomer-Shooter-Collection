# The repository's shared settings for the PowerShell scripts. Dot-source it: . tools\env.ps1
#   $env:EDUKE32   the repository root (found from this file)
#   $env:SS1_HOST  the MiSTer to deploy to (address or host name)
#   $env:SCRATCH   a folder for build output, logs and screenshots
# Machine-specific values go in local.env at the repository root (git-ignored), one KEY=value per line.
$env:EDUKE32 = Split-Path $PSScriptRoot -Parent
$__local = Join-Path $env:EDUKE32 'local.env'
if (Test-Path $__local) {
    foreach ($__l in Get-Content $__local) {
        if ($__l -match '^\s*([A-Za-z_][A-Za-z0-9_]*)\s*=\s*(.*?)\s*$' -and $__l -notmatch '^\s*#') {
            Set-Item -Path "env:$($Matches[1])" -Value ($Matches[2].Trim('"'))
        }
    }
}
if (-not $env:SS1_HOST) { $env:SS1_HOST = 'mister.local' }
if (-not $env:SCRATCH -or $env:SCRATCH -like '/*') { $env:SCRATCH = Join-Path $env:TEMP 'eduke32' }
New-Item -ItemType Directory -Force -Path $env:SCRATCH | Out-Null
# wsl.exe started from here gets the same values, paths translated
$env:WSLENV = 'EDUKE32/p:SCRATCH/p:SS1_HOST' + $(if ($env:WSLENV) { ':' + $env:WSLENV } else { '' })
