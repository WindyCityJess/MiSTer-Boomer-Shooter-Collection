<#
.SYNOPSIS
  Compare the programs, cores and logos this repository stores with the ones on the SS1, and copy the SS1's over
  the repository's where they differ (WindyCityJess, written with AI assistance, 2026-12-08).
.DESCRIPTION
  Every tracked ELF program, .rbf core, .mhl logo and .pk3 (the engines' own data) under games/<game>/games/dnk/, games/<game>/_Other/dnk/ and
  shared/<x>/_Other/dnk/ is matched with /media/fat/games/dnk/... or /media/fat/_Other/dnk/... on the SS1.
  -Check only lists (exit code 1 when something differs). -Skip takes regular expressions of repository paths to
  leave alone (another session's builds under test). Copies are md5-checked; nothing is staged or committed.
.EXAMPLE
  pwsh tools/sync_ss1_binaries.ps1 -Check
  pwsh tools/sync_ss1_binaries.ps1 -Skip '/eduke32$','jfSW_UT/'
#>
param([switch]$Check, [string[]]$Skip = @())
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'env.ps1')   # EDUKE32, SS1_HOST (local.env)
$repo = $env:EDUKE32
$askpass = "$env:USERPROFILE\.ssh\ss1_askpass.cmd"   # ssh's password helper, if this PC has one
if (-not $env:SSH_ASKPASS -and (Test-Path $askpass)) {
    $env:SSH_ASKPASS = $askpass; $env:SSH_ASKPASS_REQUIRE = 'force'; $env:DISPLAY = 'x'
}
$h = if ($env:SS1_HOST -match '@') { $env:SS1_HOST } else { "root@$($env:SS1_HOST)" }
# repository folder names that differ from the SS1's
$rename = @{}   # Ion Fury's set folder is EDuke32_FURY in the repo too since 2026-12-09

Push-Location $repo
try {
    $files = git ls-files 'games/*/games/dnk/*' 'games/*/_Other/dnk/*' 'shared/*/_Other/dnk/*' | Where-Object {
        $p = $_
        if ($Skip | Where-Object { $p -match $_ }) { return $false }
        if ($p -match '\.(rbf|mhl|pk3)$') { return $true }
        $b = [byte[]]::new(4)
        $fs = [IO.File]::OpenRead((Join-Path $repo $p)); try { [void]$fs.Read($b, 0, 4) } finally { $fs.Dispose() }
        [Text.Encoding]::ASCII.GetString($b, 1, 3) -eq 'ELF' -and $b[0] -eq 0x7f
    }
    $rows = foreach ($p in $files) {
        $s = '/media/fat/' + ($p -replace '^(games|shared)/[^/]+/', '')
        foreach ($k in $rename.Keys) { $s = $s.Replace($k, $rename[$k]) }
        [pscustomobject]@{ repo = $p; ss1 = $s }
    }
    $ss1 = @{}
    # md5sum in batches: one ssh call per 60 files
    for ($i = 0; $i -lt $rows.Count; $i += 60) {
        $q = ($rows[$i..([Math]::Min($i + 59, $rows.Count - 1))] | ForEach-Object { "'" + $_.ss1 + "'" }) -join ' '
        ssh $h "md5sum $q 2>/dev/null; true" | ForEach-Object { $m, $f = $_ -split '\s+', 2; $ss1[$f] = $m }
    }
    $differ = 0
    foreach ($r in $rows) {
        $lm = (Get-FileHash $r.repo -Algorithm MD5).Hash.ToLower()
        $sm = $ss1[$r.ss1]
        if (-not $sm) { "not on the SS1  $($r.repo)"; continue }
        if ($sm -eq $lm) { continue }
        $differ++
        "{0} repo {1} SS1 {2}  {3}" -f $(if ($Check) { 'DIFFERS' } else { 'COPY   ' }), $lm.Substring(0, 8), $sm.Substring(0, 8), $r.repo
        if (-not $Check) {
            scp -q "${h}:$($r.ss1)" $r.repo
            if ((Get-FileHash $r.repo -Algorithm MD5).Hash.ToLower() -ne $sm) { "  copy failed: $($r.repo)" }
        }
    }
    "$($rows.Count) files compared, $differ differ"
    if ($Check -and $differ) { exit 1 }
} finally { Pop-Location }
