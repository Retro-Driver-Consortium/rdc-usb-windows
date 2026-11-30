# Build and run the FDSNAP host self-test with MSVC 6.0.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Msvc6,
    [Parameter(Mandatory = $true)][string]$Out
)

$ErrorActionPreference = 'Stop'
$vc = (Resolve-Path -LiteralPath $Msvc6).Path
$compiler = Join-Path $vc 'VC98\BIN\CL.EXE'
if (!(Test-Path -LiteralPath $compiler -PathType Leaf)) {
    throw "MSVC 6.0 compiler missing: $compiler"
}
$outDir = (New-Item -ItemType Directory -Force -Path $Out).FullName
$imageName = 'fdsnap-selftest.exe'
$image = Join-Path $outDir $imageName
$root = Join-Path $PSScriptRoot '..'
$test = Join-Path $root 'tests\guests\fdset\selftest_fdsnap.c'
$core = Join-Path $root 'src\installer\rdcu_inst_core.c'
$saved = @{}
foreach ($name in 'INCLUDE', 'LIB', 'PATH', 'TEMP', 'TMP') {
    $saved[$name] = [Environment]::GetEnvironmentVariable($name)
}
try {
    $env:PATH = "$vc\VC98\BIN;$vc\Common\MSDev98\Bin;$env:PATH"
    $env:INCLUDE = "$vc\VC98\INCLUDE"
    $env:LIB = "$vc\VC98\LIB"
    # Keep the trailing backslash out of a quoted native argument.
    Push-Location -LiteralPath $outDir
    try {
        $env:TEMP = $env:TMP = '.'
        & $compiler /nologo /W3 /Gy /MT '/Fo.\' "/Fe$imageName" $test $core advapi32.lib user32.lib /link /opt:ref
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
        # Relative TEMP and TMP must still resolve to the output directory.
        & $image
        exit $LASTEXITCODE
    } finally {
        Pop-Location
    }
} finally {
    foreach ($name in $saved.Keys) {
        [Environment]::SetEnvironmentVariable($name, $saved[$name])
    }
}
