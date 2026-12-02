param(
    [string]$Msvc6 = $env:RDCU_MSVC6,
    [switch]$TestPump,
    [switch]$BuildHash,
    [Parameter(Mandatory = $true)][string]$OutputDir
)
$ErrorActionPreference = 'Stop'
if (!$Msvc6) {
    throw 'Specify -Msvc6 or set RDCU_MSVC6 to the Visual C++ 6.0 folder.'
}
$kit = (Resolve-Path -LiteralPath $Msvc6).Path
$vc = Join-Path $kit 'VC98'
$env:PATH = "$vc/Bin;$kit/Common/MSDev98/Bin;$env:PATH"
$env:INCLUDE = "$vc/Include"
$env:LIB = "$vc/Lib"
# Require a new directory so compiler outputs cannot overwrite reference files.
$output = New-Item -ItemType Directory -Path $OutputDir
$source = Join-Path $PSScriptRoot 'guest/rig2/w32hb.c'
$hash = Join-Path $PSScriptRoot 'stress/guest/e0hash.c'
$core = Join-Path $PSScriptRoot '../../src/installer/rdcu_inst_core.c'
Push-Location -LiteralPath $output.FullName
try {
    & "$vc/Bin/cl.exe" /nologo /W3 /WX /O1 /MT /Fow32hb.obj /FeE0HELP.EXE $source user32.lib /link /subsystem:windows,4.0 /incremental:no
    if ($LASTEXITCODE) { throw 'E0HELP build failed' }
    if ($BuildHash) {
        & "$vc/Bin/cl.exe" /nologo /W3 /WX /O1 /Gy /MT /FeE0HASH.EXE $hash $core user32.lib advapi32.lib /link /subsystem:console,4.0 /incremental:no /opt:ref
        if ($LASTEXITCODE) { throw 'E0HASH build failed' }
        Get-FileHash -LiteralPath E0HELP.EXE,E0HASH.EXE
    }
    if ($TestPump) {
        $pump = Join-Path $PSScriptRoot 'test-helper-pump.c'
        & "$vc/Bin/cl.exe" /nologo /W3 /WX /O1 /MT $pump user32.lib /link /subsystem:console,4.0 /incremental:no
        if ($LASTEXITCODE) { throw 'E0HELP pump test build failed' }
        & ./test-helper-pump.exe
        if ($LASTEXITCODE) { throw 'E0HELP pump test failed' }
        & ./test-helper-pump.exe relay
        if ($LASTEXITCODE) { throw 'E0HELP relay test failed' }
    }
    $exe = Get-FileHash -LiteralPath E0HELP.EXE
    Write-Output "E0HELP BUILD: $($exe.Path) SHA-256 $($exe.Hash) (MSVC 6.0 /W3 /WX, 0 warnings)"
} finally {
    Pop-Location
}
