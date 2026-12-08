# The Pinedra backend checked on the PC (PINEDRA.md "Checking on the PC"): mister/pndtest.cpp built twice,
# with gfx_pinedra.cpp on Windows' own OpenGL (MSVC Build Tools, opengl32) and with the software rasterizer
# gfx_soft.cpp in WSL (the reference), both run, and their frames compared cell by cell.
# Needs: Visual Studio 2022 Build Tools (C++), WSL with g++, the turok-port tree in WSL and the GL extension
# headers (glext.h, KHR/khrplatform.h; ~/pinedra/glinc). Pinedra port, 2026-12-07.
#   pwsh tools/pndtest_pc.ps1 [-Out <dir>] [-Tree <WSL path of turok-port>] [-GlInc <WSL path>]
param(
    [string]$Out = (Join-Path $env:TEMP 'turok_pndtest'),
    [string]$Tree = '~/ionfury/third/turok-port',
    [string]$GlInc = '~/pinedra/glinc'
)
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$mister = (Resolve-Path (Join-Path $here '..\mister')).Path
New-Item -ItemType Directory -Force $Out | Out-Null
$wslOut = (wsl -e wslpath -a ($Out -replace '\\', '/')).Trim()
$wslMister = (wsl -e wslpath -a ($mister -replace '\\', '/')).Trim()

# the sources from the WSL tree (gfx_cc, the API header, gfx_soft) and the GL extension headers, into $Out/src
$src = Join-Path $Out 'src'
New-Item -ItemType Directory -Force (Join-Path $src 'GL'), (Join-Path $src 'KHR') | Out-Null
$wslSrc = (wsl -e wslpath -a ($src -replace '\\', '/')).Trim()
wsl -e bash -lc "cp $Tree/port/fast3d/gfx_cc.cpp $Tree/port/fast3d/gfx_cc.h $Tree/port/fast3d/gfx_rendering_api.h '$wslSrc/' && cp $GlInc/GL/glext.h '$wslSrc/GL/' && cp $GlInc/KHR/khrplatform.h '$wslSrc/KHR/'"
if ($LASTEXITCODE) { throw 'could not copy the sources from WSL' }

# 1. the reference: the software rasterizer, in WSL
wsl -e bash -lc "T=$Tree; cd '$wslOut' && g++ -std=gnu++20 -O2 -DGFX_USE_MISTER -DPLATFORM_PORT=1 -D_LANGUAGE_C=1 -DF3DEX_GBI -DN_MICRO -DNDEBUG -I`$T/lib/ultralib/include -I`$T/port/fast3d -I`$T/port/fast3d/shaders -I`$T/port/include -w '$wslMister/pndtest.cpp' `$T/port/fast3d/gfx_soft.cpp `$T/port/fast3d/gfx_cc.cpp -lpthread -lm -o pndtest_soft && TUROK_SOFT_LOG=0 ./pndtest_soft soft 2> soft.log"
if ($LASTEXITCODE) { throw 'the software reference failed (soft.log)' }

# 2. the Pinedra backend on the PC's GL driver, built with MSVC
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
$cmd = "`"$vcvars`" >nul && cd /d `"$Out`" && cl /nologo /std:c++20 /O2 /EHsc /W3 /wd4244 /wd4305 /wd4996 /I`"$src`" /I`"$mister`" " +
       "`"$mister\pndtest.cpp`" `"$mister\gfx_pinedra.cpp`" `"$src\gfx_cc.cpp`" /Fe:pndtest_pnd.exe opengl32.lib user32.lib gdi32.lib > build_pnd.log 2>&1"
cmd /c $cmd
if ($LASTEXITCODE) { Get-Content (Join-Path $Out 'build_pnd.log'); throw 'the MSVC build failed' }
Push-Location $Out
try {
    $env:TUROK_PND_LOG = '1'
    & .\pndtest_pnd.exe pnd 2> pnd.log
    if ($LASTEXITCODE) { Get-Content pnd.log; throw 'pndtest_pnd failed' }
} finally { Pop-Location }

# 3. the comparison
python (Join-Path $here 'pndtest_compare.py') $Out (Join-Path $Out 'pnd.log')
Write-Host "frames, diffs and logs in $Out (pnd.log: one [pnd] line per combiner plan)"
