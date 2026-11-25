# HUD test on the SS1: start a level at a given resolution, step through the
# screen sizes with the game's keys (- shrinks, = enlarges) and take a
# screenshot of each. usage: hudtest.ps1 -Binary <path> -Resolution 640x200
param([string]$Binary, [string]$Resolution = '640x200', [string]$Tag = 'hud')
$sp = 'C:\Users\Jess\AppData\Local\Temp\claude\d3c88340bd34ded3\877f9e48-85c9-4030-aad6-fabad4d7e72d\scratchpad'
$env:SSH_ASKPASS = "$env:USERPROFILE\.ssh\ss1_askpass.cmd"; $env:SSH_ASKPASS_REQUIRE = 'force'; $env:DISPLAY = 'x'
$ssh = 'C:\Windows\System32\OpenSSH\ssh.exe'; $scp = 'C:\Windows\System32\OpenSSH\scp.exe'; $h = 'root@192.168.1.111'
& "$sp\cycle.ps1" -Binary $Binary -PlaySeconds 8 -Env "MISTER_HYBRID_MAXTICS=auto MISTER_HYBRID_RESOLUTION=$Resolution" 2>&1 | Select-Object -Last 1
$shots = @()
function Shot($name) {
    $f = & $ssh $h 'echo screenshot > /dev/MiSTer_cmd; sleep 2; ls -t /media/fat/screenshots/EDuke32 | head -1'
    & $scp -q "root@192.168.1.111:/media/fat/screenshots/EDuke32/$f" "$sp\diag\${Tag}_$name.png"
    $script:shots += "$sp\diag\${Tag}_$name.png"
}
Shot 'a_start'
& "$sp\sendkeys.ps1" KEY_MINUS -Gap 200 | Out-Null; Start-Sleep 3; Shot 'b_minus1'
& "$sp\sendkeys.ps1" KEY_MINUS -Gap 200 | Out-Null; Start-Sleep 3; Shot 'c_minus2'
& "$sp\sendkeys.ps1" KEY_EQUAL wait:500 KEY_EQUAL wait:500 KEY_EQUAL -Gap 200 | Out-Null; Start-Sleep 3; Shot 'd_plus3'
& $ssh $h 'grep -n "mister: the screen\|screen_size\|Entering" /tmp/fury.log | tail -6'
Add-Type -AssemblyName System.Drawing
foreach ($f in $shots) {
    $img = [System.Drawing.Image]::FromFile($f)
    $bmp = New-Object System.Drawing.Bitmap($img.Width, $img.Height, [System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp); $g.DrawImage($img, 0, 0, $img.Width, $img.Height); $g.Dispose()
    $out = $f -replace '\.png$', '_rgb.png'; $bmp.Save($out, [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose(); $img.Dispose(); $out
}
