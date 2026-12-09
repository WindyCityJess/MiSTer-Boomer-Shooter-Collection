# Send keyboard presses to the SS1 through MiSTer Companion's WebSocket (/remote/v1).
# usage: sendkeys.ps1 KEY_ENTER KEY_DOWN ... [-Gap ms]   ("wait:1500" pauses)
[CmdletBinding(PositionalBinding = $false)]
param([Parameter(ValueFromRemainingArguments = $true)][string[]]$Keys, [int]$Gap = 400)
$__r = $PSScriptRoot; while ($__r -and -not (Test-Path (Join-Path $__r 'tools\env.ps1'))) { $__r = Split-Path $__r -Parent }; if (-not $__r) { $__r = $env:EDUKE32 }; . (Join-Path $__r 'tools\env.ps1')   # EDUKE32, SS1_HOST, SCRATCH
$ws = [System.Net.WebSockets.ClientWebSocket]::new()
$ct = [Threading.CancellationToken]::None
$ws.ConnectAsync([Uri]"ws://$($env:SS1_HOST):9191/remote/v1", $ct).Wait(5000) | Out-Null
if ($ws.State -ne 'Open') { throw "WebSocket not open: $($ws.State)" }
function Send([string]$json) {
    $b = [Text.Encoding]::UTF8.GetBytes($json)
    $ws.SendAsync([ArraySegment[byte]]::new($b), 'Text', $true, $ct).Wait()
}
foreach ($k in $Keys) {
    if ($k -like 'wait:*') { Start-Sleep -Milliseconds ([int]$k.Substring(5)); continue }
    if ($k -like 'hold:*') {   # hold:KEY_W:3000 keeps a key down
        $p = $k.Split(':')
        Send "{`"type`":`"keyboard`",`"key`":`"$($p[1])`",`"action`":`"down`"}"
        Start-Sleep -Milliseconds ([int]$p[2])
        Send "{`"type`":`"keyboard`",`"key`":`"$($p[1])`",`"action`":`"up`"}"
        "held $($p[1])"; continue
    }
    Send "{`"type`":`"keyboard`",`"key`":`"$k`",`"action`":`"down`"}"
    Start-Sleep -Milliseconds 120
    Send "{`"type`":`"keyboard`",`"key`":`"$k`",`"action`":`"up`"}"
    "sent $k"
    Start-Sleep -Milliseconds $Gap
}
try { $ws.CloseAsync('NormalClosure', 'done', $ct).Wait(2000) | Out-Null } catch {}
