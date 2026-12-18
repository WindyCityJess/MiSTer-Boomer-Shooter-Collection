# auto_build.ps1: the daily job (scheduled task "Pinedra Launcher Auto Build") that keeps a launcher ready for Pinedra's
# newest release. When Pinedra Collection has a release tag (vYYYYMMDD[x]) newer than any in bin/, it runs
# rebase_launcher.sh in WSL pinedra-build, commits bin/<release>/ and the rebased patches/ (those paths alone: other
# sessions' work in the same repository is left as it is), adds the BINARIES.md row (binaries_line.py), and pushes
# when main is not behind origin. Every run also copies the newest bin/<release>/ to the kit on the SS1
# (/media/fat/pinedra/cores.d/collection_launcher, which Update All Check First runs) when it is not there yet.
# Log: %LOCALAPPDATA%\PinedraLauncherBuild\build.log; a failed build leaves FAILED-<release>.txt beside it.
# WindyCityJess, 2026-12-18.
# -Test REPO RELEASE: a trial in another checkout (a git worktree), building RELEASE even when bin/ has it, on any
# branch, without pushing or the SS1; its log goes to build-test.log.
param([string]$Test, [string]$TestRelease)
$ErrorActionPreference = 'Stop'
$Repo = if ($Test) { $Test } else { 'C:\Users\Jess\Desktop\MiSTer_Collection' }
$KitRel = 'shared/Hybrid_MiSTer/pinedra/collection_launcher'
$Kit = Join-Path $Repo $KitRel
$WslKit = '/mnt/' + $Repo.Substring(0, 1).ToLower() + ($Repo.Substring(2) -replace '\\', '/') + '/' + $KitRel
$Dir = Join-Path $env:LOCALAPPDATA 'PinedraLauncherBuild'
New-Item -ItemType Directory -Force $Dir | Out-Null
$Log = Join-Path $Dir $(if ($Test) { 'build-test.log' } else { 'build.log' })
function Log($m) { "$(Get-Date -Format 'yyyy-MM-dd HH:mm:ss') $m" | Add-Content -Path $Log -Encoding utf8 }
$Me = @('-c', 'user.name=WindyCityJess', '-c', 'user.email=4925666+WindyCityJess@users.noreply.github.com')

function RepoGit { & git.exe -C $Repo @args 2>&1; if ($LASTEXITCODE) { throw "git $($args -join ' ') failed" } }

try {
    # the newest release
    $tags = git ls-remote --tags https://github.com/pinedra-collection/collection.git 2>$null |
        ForEach-Object { if ($_ -match 'refs/tags/v(\d{8}[a-z]?)$') { $Matches[1] } } | Sort-Object -Unique
    if (-not $tags) { Log 'no release tags read (offline?)'; exit 0 }
    $rel = if ($TestRelease) { $TestRelease } else { @($tags)[-1] }
    $bin = Join-Path $Kit "bin\$rel\pinedra-config"

    if ($Test -or -not (Test-Path $bin)) {
        if (Test-Path (Join-Path $Dir "FAILED-$rel.txt")) { Log "release ${rel}: failed before (FAILED-$rel.txt), not tried again"; exit 1 }
        Log "release ${rel}: building"
        $out = & wsl -d pinedra-build -- bash "$WslKit/rebase_launcher.sh" $rel 2>&1
        $out | Select-Object -Last 40 | Add-Content -Path $Log -Encoding utf8
        if ($LASTEXITCODE -or -not (Test-Path $bin)) {
            $out | Set-Content -Path (Join-Path $Dir "FAILED-$rel.txt") -Encoding utf8
            Log "release ${rel}: build FAILED (a patch to fix by hand: README.md, After a Pinedra update)"
            exit 1
        }
        # commit those paths alone
        if (-not $Test -and (RepoGit branch --show-current) -ne 'main') { Log "release ${rel}: built, not committed (the repository is not on main)"; exit 1 }
        RepoGit add -A -- "$KitRel/bin/$rel" "$KitRel/patches" | Out-Null
        RepoGit update-index --chmod=+x -- "$KitRel/bin/$rel/pinedra-config" | Out-Null
        RepoGit @Me commit -q -m "Pinedra Collection launcher for Pinedra $rel (rebase_launcher.sh: the patches on v$rel)" -- "$KitRel/bin/$rel" "$KitRel/patches" | Out-Null
        & python "$Kit\binaries_line.py" "$KitRel/bin/$rel/pinedra-config" | Out-Null
        if ($LASTEXITCODE) { throw 'binaries_line.py failed' }
        RepoGit add -- BINARIES.md | Out-Null
        RepoGit @Me commit -q -m "BINARIES.md: the launcher for Pinedra $rel" -- BINARIES.md | Out-Null
        Log "release ${rel}: committed $(RepoGit log --oneline -1)"
    }

    if ($Test) { Log 'test: no push, no SS1'; exit 0 }
    # push what is not pushed, when main is not behind
    RepoGit fetch -q origin | Out-Null
    $behind = [int](RepoGit rev-list --count HEAD..origin/main)
    $ahead = [int](RepoGit rev-list --count origin/main..HEAD)
    if ($ahead -gt 0) {
        if ($behind -gt 0) { Log "main is $behind behind origin: $ahead commit(s) not pushed (pushed by the next run or by hand)" }
        else { RepoGit push -q origin main | Out-Null; Log "pushed $ahead commit(s)" }
    }

    # the SS1's kit
    $env:SSH_ASKPASS = "$env:USERPROFILE\.ssh\ss1_askpass.cmd"; $env:SSH_ASKPASS_REQUIRE = 'force'; $env:DISPLAY = 'x'
    $ssh = 'C:\Windows\System32\OpenSSH\ssh.exe'; $scp = 'C:\Windows\System32\OpenSSH\scp.exe'
    $k = '/media/fat/pinedra/cores.d/collection_launcher'
    $want = (Get-FileHash -Algorithm MD5 $bin).Hash.ToLower()
    $have = & $ssh -o ConnectTimeout=10 -o BatchMode=no root@192.168.1.111 "md5sum $k/bin/$rel/pinedra-config 2>/dev/null | cut -c1-32" 2>$null
    if ($LASTEXITCODE -eq 255) { Log "SS1 not reachable: its kit not checked"; exit 0 }
    if ("$have".Trim() -ne $want) {
        & $ssh -o ConnectTimeout=10 root@192.168.1.111 "mkdir -p $k/bin/$rel" | Out-Null
        & $scp -q $bin "root@192.168.1.111:$k/bin/$rel/pinedra-config" | Out-Null
        & $ssh -o ConnectTimeout=10 root@192.168.1.111 "chmod +x $k/bin/$rel/pinedra-config" | Out-Null
        Log "SS1 kit: bin/$rel copied"
    } else {
        Log "release ${rel}: ready (repository and SS1 kit)"
    }
} catch {
    Log "ERROR $_"
    exit 1
}
