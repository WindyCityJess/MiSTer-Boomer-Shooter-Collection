# auto_build_sdk.ps1: the daily job (scheduled task "Gunman SDK Auto Build") that rebuilds Gunman Chronicles' game
# libraries when hammermaps' Gunman Chronicles SDK (branch gunman) has a new commit. It pulls the SDK clone in WSL
# (~/gunman/halflife-updated-gunman), runs build_gamelibs.sh, copies the two libraries to
# games/dnk/Xash3D/rewolf/ and commits them with pinedra/SDK_BUILT.txt (those paths alone: other sessions' work in
# the same repository is left as it is), adds the BINARIES.md row, pushes when main is not behind origin, and
# installs them on the SS1 when it is free and at the menu (deploy_ss1.sh --libs-only).
# Log: %LOCALAPPDATA%\GunmanSdkBuild\build.log; a failed build (a patch of patch_arm.py no longer fits the SDK)
# leaves FAILED-<commit>.txt beside it and is not tried again until that file is deleted.
# WindyCityJess, 2026-12-19. Written with the assistance of AI.
param([switch]$Test)
$ErrorActionPreference = 'Stop'
$Repo = 'C:\Users\Jess\Desktop\MiSTer_Collection'
$Game = 'games/GunmanChronicles'
$Lib = "$Game/games/dnk/Xash3D/rewolf"
$Built = Join-Path $Repo "$Game\pinedra\SDK_BUILT.txt"
$Dir = Join-Path $env:LOCALAPPDATA 'GunmanSdkBuild'
New-Item -ItemType Directory -Force $Dir | Out-Null
$Log = Join-Path $Dir 'build.log'
function Log($m) { "$(Get-Date -Format 'yyyy-MM-dd HH:mm:ss') $m" | Add-Content -Path $Log -Encoding utf8 }
$Me = @('-c', 'user.name=WindyCityJess', '-c', 'user.email=4925666+WindyCityJess@users.noreply.github.com')
function RepoGit { & git.exe -C $Repo @args 2>&1; if ($LASTEXITCODE) { throw "git $($args -join ' ') failed" } }
$Bash = 'C:\Program Files\Git\bin\bash.exe'

try {
    # our three reports upstream (2026-12-19): a change of state or a new comment is logged, so a fix there can be
    # weighed against patch_arm.py's (FIXED: when one is closed, its patch may no longer be needed)
    $issuesFile = Join-Path $Dir 'issues.txt'
    $was = @{}
    if (Test-Path $issuesFile) { Get-Content $issuesFile | ForEach-Object { $p = $_ -split "`t"; if ($p.Count -ge 3) { $was[$p[0]] = "$($p[1])`t$($p[2])" } } }
    $now = @()
    foreach ($n in 1, 2, 3) {
        $j = gh issue view $n -R hammermaps/halflife-updated-gunman --json state,comments,title 2>$null | ConvertFrom-Json
        if (-not $j) { continue }
        $cur = "$($j.state)`t$($j.comments.Count)"
        if ($was.ContainsKey("$n") -and $was["$n"] -ne $cur) {
            Log "upstream issue #${n} ($($j.title)): $($was["$n"] -replace "`t", ' comments ') -> $($cur -replace "`t", ' comments ')$(if ($j.state -eq 'CLOSED') { ' FIXED? check patch_arm.py' })"
        }
        $now += "$n`t$cur"
    }
    if ($now) { $now | Set-Content -Path $issuesFile -Encoding utf8 }

    $head = (git ls-remote https://github.com/hammermaps/halflife-updated-gunman.git refs/heads/gunman 2>$null) -split '\s+' | Select-Object -First 1
    if (-not $head) { Log 'SDK head not read (offline?)'; exit 0 }
    $have = if (Test-Path $Built) { ((Get-Content $Built -Raw) -split '\s+')[0] } else { '' }
    if (-not $Test -and $head -eq $have) { Log "SDK $($head.Substring(0, 9)): up to date"; exit 0 }
    $fail = Join-Path $Dir "FAILED-$($head.Substring(0, 9)).txt"
    if (Test-Path $fail) { Log "SDK $($head.Substring(0, 9)): failed before ($fail), not tried again"; exit 1 }

    Log "SDK $($head.Substring(0, 9)): pulling and building (built before: $($have.Substring(0, [Math]::Min(9, $have.Length))))"
    $out = & wsl -d Ubuntu -- bash -c 'git -C ~/gunman/halflife-updated-gunman pull -q --ff-only origin gunman && bash /mnt/c/Users/Jess/Desktop/MiSTer_Collection/games/GunmanChronicles/pinedra/build_gamelibs.sh' 2>&1
    $out | Select-Object -Last 30 | Add-Content -Path $Log -Encoding utf8
    $wout = '\\wsl.localhost\Ubuntu\home\jess\gunman-pinedra\out'
    if ($LASTEXITCODE -or -not (Test-Path "$wout\rewolf\cl_dlls\client_armv7hf.so")) {
        $out | Set-Content -Path $fail -Encoding utf8
        Log "SDK $($head.Substring(0, 9)): build FAILED (patch_arm.py to adjust by hand: PINEDRA.md)"
        exit 1
    }
    $commit = Get-Content "$wout\SDK_COMMIT.txt" -Raw
    if ($Test) { Log "test: built $commit; nothing committed or installed"; exit 0 }
    if ((RepoGit branch --show-current) -ne 'main') { Log 'built, not committed (the repository is not on main)'; exit 1 }
    Copy-Item "$wout\rewolf\cl_dlls\client_armv7hf.so" (Join-Path $Repo "$Lib\cl_dlls\client_armv7hf.so") -Force
    Copy-Item "$wout\rewolf\dlls\gunman_armv7hf.so" (Join-Path $Repo "$Lib\dlls\gunman_armv7hf.so") -Force
    Set-Content -Path $Built -Value $commit.Trim() -Encoding utf8
    $paths = @("$Lib/cl_dlls/client_armv7hf.so", "$Lib/dlls/gunman_armv7hf.so", "$Game/pinedra/SDK_BUILT.txt")
    RepoGit add -f -- @paths | Out-Null
    RepoGit @Me commit -q -m "Gunman Chronicles (Pinedra): game libraries rebuilt from the Gunman Chronicles SDK $($head.Substring(0, 9)) (auto_build_sdk.ps1)" -- @paths | Out-Null
    & python (Join-Path $Repo 'shared\Hybrid_MiSTer\pinedra\collection_launcher\binaries_line.py') $paths[0] $paths[1] | Out-Null
    if ($LASTEXITCODE) { throw 'binaries_line.py failed' }
    RepoGit add -- BINARIES.md | Out-Null
    RepoGit @Me commit -q -m "BINARIES.md: Gunman Chronicles' libraries from SDK $($head.Substring(0, 9))" -- BINARIES.md | Out-Null
    Log "committed $(RepoGit log --oneline -1)"

    RepoGit fetch -q origin | Out-Null
    $behind = [int](RepoGit rev-list --count HEAD..origin/main)
    $ahead = [int](RepoGit rev-list --count origin/main..HEAD)
    if ($ahead -gt 0) {
        if ($behind -gt 0) { Log "main is $behind behind origin: $ahead commit(s) not pushed" }
        else { RepoGit push -q origin main | Out-Null; Log "pushed $ahead commit(s)" }
    }

    # the SS1, only when it is free (ss1_busy.sh exit 1) and at the menu: install_on_ss1.sh refuses otherwise
    $env:SSH_ASKPASS = "$env:USERPROFILE\.ssh\ss1_askpass.cmd"; $env:SSH_ASKPASS_REQUIRE = 'force'; $env:DISPLAY = 'x'
    $ssh = 'C:\Windows\System32\OpenSSH\ssh.exe'; $scp = 'C:\Windows\System32\OpenSSH\scp.exe'
    & $scp -q (Join-Path $Repo 'shared\Hybrid_MiSTer\pinedra\tests\ss1_busy.sh') 'root@192.168.1.111:/tmp/ss1_busy.sh' 2>$null
    if ($LASTEXITCODE) { Log 'SS1 not reachable: not installed'; exit 0 }
    & $ssh -o ConnectTimeout=20 root@192.168.1.111 'PAD_SECONDS=20 sh /tmp/ss1_busy.sh gunman' 2>$null | Out-Null
    if ($LASTEXITCODE -ne 1) { Log 'SS1 in use: not installed (deploy_ss1.sh --libs-only by hand)'; exit 0 }
    $d = & $Bash (Join-Path $Repo "$Game\pinedra\deploy_ss1.sh") --libs-only 2>&1
    Log "SS1: $($d | Select-Object -Last 1)"
} catch {
    Log "ERROR $_"
    exit 1
}
