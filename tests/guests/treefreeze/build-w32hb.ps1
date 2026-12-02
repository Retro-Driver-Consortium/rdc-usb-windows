param(
    [string]$Msvc6 = $env:RDCU_MSVC6,
    [switch]$TestPump,
    [string]$OutputDir = (Join-Path $PSScriptRoot "../.rig2-host/helper-build-$([guid]::NewGuid().ToString('N'))")
)
$ErrorActionPreference = 'Stop'
if (!$Msvc6) {
    $setting = Get-Content -LiteralPath 'E:/rdc-usb-scratch/postsplit/build-env.txt' |
        Where-Object { $_ -like 'RDCU_MSVC6=*' } | Select-Object -First 1
    $Msvc6 = $setting -replace '^RDCU_MSVC6=', ''
}
$kit = (Resolve-Path -LiteralPath $Msvc6).Path
$vc = Join-Path $kit 'VC98'
$env:PATH = "$vc/Bin;$kit/Common/MSDev98/Bin;$env:PATH"
$env:INCLUDE = "$vc/Include"
$env:LIB = "$vc/Lib"
# Require a new directory so compiler outputs cannot overwrite reference files.
$output = New-Item -ItemType Directory -Path $OutputDir
$source = Join-Path $PSScriptRoot 'w32hb.c'
Push-Location -LiteralPath $output.FullName
try {
    & "$vc/Bin/cl.exe" /nologo /W3 /WX /O1 /MT /Fow32hb.obj /FeE0HELP.EXE $source user32.lib /link /subsystem:windows,4.0 /incremental:no
    if ($LASTEXITCODE) { throw 'E0HELP build failed' }
    if ($TestPump) {
        $pump = Join-Path $PSScriptRoot '../test-helper-pump.c'
        & "$vc/Bin/cl.exe" /nologo /W3 /WX /O1 /MT $pump user32.lib /link /subsystem:console,4.0 /incremental:no
        if ($LASTEXITCODE) { throw 'E0HELP pump test build failed' }
        & ./test-helper-pump.exe
        if ($LASTEXITCODE) { throw 'E0HELP pump test failed' }
    }
    $exe = Get-FileHash -LiteralPath E0HELP.EXE
    Write-Output "E0HELP BUILD: $($exe.Path) SHA-256 $($exe.Hash) (MSVC 6.0 /W3 /WX, 0 warnings)"
} finally {
    Pop-Location
}
