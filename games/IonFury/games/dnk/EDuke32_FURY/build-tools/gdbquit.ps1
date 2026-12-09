# Run NAM (the Duke-engine eduke32 with symbols) under gdb on the SS1, quit it
# from the main menu and fetch gdb's backtrace of the crash at exit.
# usage: gdbquit.ps1 -Binary <eduke32.debug>
param([string]$Binary)
$__r = $PSScriptRoot; while ($__r -and -not (Test-Path (Join-Path $__r 'tools\env.ps1'))) { $__r = Split-Path $__r -Parent }; if (-not $__r) { $__r = $env:EDUKE32 }; . (Join-Path $__r 'tools\env.ps1')   # EDUKE32, SS1_HOST, SCRATCH
$ErrorActionPreference = 'Continue'
$sp = $env:SCRATCH
$env:SSH_ASKPASS = "$env:USERPROFILE\.ssh\ss1_askpass.cmd"; $env:SSH_ASKPASS_REQUIRE = 'force'; $env:DISPLAY = 'x'
$ssh = 'C:\Windows\System32\OpenSSH\ssh.exe'; $scp = 'C:\Windows\System32\OpenSSH\scp.exe'; $h = "root@$env:SS1_HOST"
$G = '/media/fat/games/dnk/EDuke32_NAM'

& $scp -q $Binary "${h}:$G/eduke32.gdb"
& $ssh $h @"
chmod +x $G/eduke32.gdb; rm -f /tmp/gdb.txt; touch /tmp/nam_nolaunch
for p in fury eduke32; do if pidof `$p >/dev/null; then echo 'load_core /media/fat/menu.rbf' > /dev/MiSTer_cmd; for i in 1 2 3 4 5 6 7 8 9 10; do pidof `$p >/dev/null || break; sleep 1; done; fi; done
for i in 1 2 3 4 5 6 7 8 9 10; do [ "`$(cat /tmp/CORENAME)" = MENU ] && break; sleep 1; done
sleep 5
for try in 1 2 3; do echo 'load_core /media/fat/_Other/dnk-NAM.mgl' > /dev/MiSTer_cmd; for i in `$(seq 1 15); do sleep 1; [ "`$(cat /tmp/CORENAME)" != MENU ] && break; done; [ "`$(cat /tmp/CORENAME)" != MENU ] && break; sleep 5; done
cat /tmp/CORENAME; echo
cd $G
export MISTER_HYBRID_CORE=EDuke32 MISTER_HYBRID_SET=EDuke32_NAM MISTER_HYBRID_JN='R,B,A,L,Y,X,Select,Start' HOME=$G XDG_CONFIG_HOME=$G/config XDG_DATA_HOME=$G/config MISTER_HYBRID_MAXTICS=auto
setsid nohup nice -n -20 taskset 0x03 gdb -q -batch -ex 'set pagination off' -ex 'handle SIGPROF nostop noprint pass' -ex 'handle SIGUSR1 SIGUSR2 nostop noprint pass' -ex run -ex 'echo \n=== CRASH ===\n' -ex 'info threads' -ex 'thread apply all bt 25' -ex 'info registers' -ex 'x/6i \$pc' --args ./eduke32.gdb -usecwd -nosetup > /tmp/gdb.txt 2>&1 < /dev/null &
sleep 3; pidof eduke32.gdb || echo 'not started'
"@
"started under gdb $(Get-Date -Format T); waiting for the menu"
& $ssh $h 'for i in $(seq 1 120); do grep -q "mister: the screen" /tmp/gdb.txt 2>/dev/null && break; sleep 1; done; sleep 10; grep -c "" /tmp/gdb.txt'
"quitting $(Get-Date -Format T)"
& "$sp\sendkeys.ps1" KEY_UP wait:800 KEY_ENTER wait:1500 KEY_Y -Gap 300 | Out-Null
& $ssh $h 'for i in $(seq 1 40); do pidof eduke32.gdb >/dev/null || break; sleep 1; done; sleep 3; echo === gdb; grep -n "CRASH\|signal\|Thread \|^#\|=>" /tmp/gdb.txt | head -120; echo === cleanup; p=$(pidof eduke32.gdb); [ -n "$p" ] && kill -9 $p; p=$(pidof gdb); [ -n "$p" ] && kill -9 $p; rm -f /tmp/nam_nolaunch; echo "load_core /media/fat/menu.rbf" > /dev/MiSTer_cmd; echo done'
