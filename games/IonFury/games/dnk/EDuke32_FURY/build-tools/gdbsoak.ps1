# Run a fury binary under gdb on the SS1 (the core loaded without the launcher's
# game: /tmp/fury_nolaunch), start a level, move around until it dies or the
# time is up, and fetch gdb's backtraces. The binary is copied next to the
# game as fury.gdb; the installed fury is not touched.
# usage: gdbsoak.ps1 -Binary <path> [-Minutes 3] [-Env 'A=1 B=2']
param([string]$Binary, [int]$Minutes = 3, [string]$Env = 'MISTER_HYBRID_MAXTICS=2')
$__r = $PSScriptRoot; while ($__r -and -not (Test-Path (Join-Path $__r 'tools\env.ps1'))) { $__r = Split-Path $__r -Parent }; if (-not $__r) { $__r = $env:EDUKE32 }; . (Join-Path $__r 'tools\env.ps1')   # EDUKE32, SS1_HOST, SCRATCH
$ErrorActionPreference = 'Continue'
$sp = $env:SCRATCH
$env:SSH_ASKPASS = "$env:USERPROFILE\.ssh\ss1_askpass.cmd"; $env:SSH_ASKPASS_REQUIRE = 'force'; $env:DISPLAY = 'x'
$ssh = 'C:\Windows\System32\OpenSSH\ssh.exe'; $scp = 'C:\Windows\System32\OpenSSH\scp.exe'; $h = "root@$env:SS1_HOST"
$G = '/media/fat/games/dnk/EDuke32_FURY'

& $scp -q $Binary "${h}:$G/fury.gdb"
& $ssh $h @"
chmod +x $G/fury.gdb; rm -f /tmp/gdb.txt /tmp/fury_trace.bin; touch /tmp/fury_nolaunch
if pidof fury >/dev/null; then echo 'load_core /media/fat/menu.rbf' > /dev/MiSTer_cmd; for i in 1 2 3 4 5 6 7 8 9 10; do pidof fury >/dev/null || break; sleep 1; done; fi
for i in 1 2 3 4 5 6 7 8 9 10; do [ "`$(cat /tmp/CORENAME)" = MENU ] && break; sleep 1; done
sleep 4
echo 'load_core /media/fat/_Other/dnk-Ion Fury.mgl' > /dev/MiSTer_cmd
sleep 8; [ "`$(cat /tmp/CORENAME)" = MENU ] && { echo 'load_core /media/fat/_Other/dnk-Ion Fury.mgl' > /dev/MiSTer_cmd; sleep 8; }
cat /tmp/CORENAME; echo
cd $G
export MISTER_HYBRID_CORE=EDuke32 MISTER_HYBRID_SET=EDuke32_FURY MISTER_HYBRID_JN='R,B,A,L,Y,X,Select,Start' HOME=$G XDG_CONFIG_HOME=$G/config XDG_DATA_HOME=$G/config $Env
setsid nohup nice -n -20 taskset 0x03 gdb -q -batch -ex 'set pagination off' -ex 'handle SIGPROF nostop noprint pass' -ex 'handle SIGUSR1 SIGUSR2 nostop noprint pass' -ex run -ex 'echo \n=== CRASH ===\n' -ex 'info threads' -ex 'thread apply all bt 20' -ex 'info registers' -ex 'x/8i \$pc' --args ./fury.gdb -usecwd -nosetup > /tmp/gdb.txt 2>&1 < /dev/null &
sleep 2; pidof fury.gdb || echo 'not started'
"@
"started under gdb $(Get-Date -Format T); waiting for the menu"
& $ssh $h 'for i in $(seq 1 150); do grep -q "300 frames" /tmp/gdb.txt 2>/dev/null && break; sleep 1; done; sleep 3; grep -c "" /tmp/gdb.txt'
& "$sp\sendkeys.ps1" KEY_ENTER wait:2000 KEY_ENTER wait:2000 KEY_ENTER wait:2000 KEY_ENTER -Gap 300
& $ssh $h 'for i in $(seq 1 240); do grep -q "Entering:" /tmp/gdb.txt && break; sleep 1; done; grep "Entering:" /tmp/gdb.txt | head -1'
"in level $(Get-Date -Format T); moving for $Minutes minutes"
Start-Sleep -Seconds 10
$end = (Get-Date).AddMinutes($Minutes); $round = 0
while ((Get-Date) -lt $end) {
    $round++
    & "$sp\sendkeys.ps1" hold:KEY_W:2500 wait:200 hold:KEY_RIGHT:900 wait:200 hold:KEY_W:2000 wait:200 hold:KEY_LEFTCTRL:400 wait:300 hold:KEY_LEFT:1800 wait:200 KEY_E wait:300 hold:KEY_W:1500 wait:200 hold:KEY_SPACE:300 -Gap 150 2>&1 | Out-Null
    $alive = & $ssh $h 'echo screenshot > /dev/MiSTer_cmd; pidof fury.gdb >/dev/null && echo alive || echo dead'
    if ($alive -ne 'alive') { "game died at round $round, $(Get-Date -Format T)"; break }
}
"done $(Get-Date -Format T)"
& $ssh $h 'sleep 3; echo === gdb; grep -n "CRASH\|signal\|Thread \|^#\|pc \|lr \|sp \|=>" /tmp/gdb.txt | head -120; echo === trace; od -An -tu4 -w16 /tmp/fury_trace.bin 2>/dev/null | head -4; echo === cleanup; p=$(pidof fury.gdb); [ -n "$p" ] && kill -9 $p; p=$(pidof gdb); [ -n "$p" ] && kill -9 $p; rm -f /tmp/fury_nolaunch; echo "load_core /media/fat/menu.rbf" > /dev/MiSTer_cmd; echo done'
