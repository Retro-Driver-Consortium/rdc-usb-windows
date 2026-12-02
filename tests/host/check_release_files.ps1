# Inspect release version fixtures without running any of the executables.
[CmdletBinding()]
param([Parameter(Mandatory = $true)][string]$WorkDir)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
$repo = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot "../..")).Path
$check = Join-Path $repo "scripts/check-version.ps1"
$shell = (Get-Process -Id $PID).Path
$fixture = Join-Path (Resolve-Path -LiteralPath $WorkDir).Path ("release-files-" + [guid]::NewGuid().ToString("N"))
. (Join-Path $repo "scripts/driverver.ps1")
$version = "1.2.3.4"
$parts = $version.Split(".")
$header = for ($i = 0; $i -lt $script:WindowsVersionParts.Count; $i++) {
    "#define RDCU_VERSION_$($script:WindowsVersionParts[$i]) $($parts[$i])"
}

function Write-FixtureText([string]$Path, [string[]]$Lines) {
    [IO.File]::WriteAllLines($Path, $Lines, [Text.Encoding]::ASCII)
}

function Assert-ReleaseCheck([string]$Name, [int]$Code, [string]$Message, [string[]]$Options = @()) {
    $result = & $shell -NoProfile -ExecutionPolicy Bypass -File $check -Root $fixture -ReleaseFiles @Options | Out-String
    if ($LASTEXITCODE -ne $Code -or -not $result.Contains($Message)) {
        throw "$Name failed (exit $LASTEXITCODE): $result"
    }
    Write-Host "PASS: $Name"
}

$folder = Join-Path $fixture "releases/$version"
$setup = Join-Path $folder "SETUP.EXE"
$console = Join-Path $folder "tools/rdcuinst/RDCUINST.EXE"
$readme = Join-Path $folder "readme.txt"
$good = @(
    "RDC USB for Windows  $version",
    "Released 2026-11-30.",
    " 1. WHAT IS NEW IN $version",
    "RDC USB for Windows $version. The download is listed below.",
    "rdc-usb-windows-$version.zip",
    ('In Add/Remove Programs, remove "RDC USB 3 drivers ' + $version + '".'),
    ('For CM only, remove "RDC USB Thunderbolt 3 / USB4 connection manager ' + $version + '".')
)
$stale = if ($version -eq "9.9.9.9") { "8.8.8.8" } else { "9.9.9.9" }
New-Item -ItemType Directory -Path (Join-Path $fixture "src/include"), (Join-Path $fixture "docs/using") | Out-Null
Write-FixtureText (Join-Path $fixture "src/include/rdcu_version.h") $header
Write-FixtureText (Join-Path $fixture "docs/using/release-notes.md") @("Release date: 2026-11-30")
Assert-ReleaseCheck "missing release directory" 0 "SKIP:"
New-Item -ItemType Directory -Path $folder | Out-Null
Write-FixtureText (Join-Path $folder "README.md") @("Release placeholder")
Assert-ReleaseCheck "placeholder release directory" 0 "SKIP:"
Write-FixtureText (Join-Path $folder ".gitkeep") @()
Assert-ReleaseCheck "README.md and .gitkeep placeholders" 0 "SKIP:"
New-Item -ItemType Directory -Path (Split-Path -Parent $console) | Out-Null
Assert-ReleaseCheck "missing release readme" 1 "readme.txt: missing release readme"
Write-FixtureText $readme $good
Assert-ReleaseCheck "partial payload" 1 "SETUP.EXE: missing release executable"

foreach ($case in @(
    @{ Name = "wrong readme date"; Line = 1; Text = "Released 2026-11-29."; Message = "readme.txt:2:" },
    @{ Name = "missing release heading"; Line = 2; Text = ""; Message = "readme.txt: missing release heading" },
    @{ Name = "retired download label alone"; Line = 4; Text = "rdc-usb-windows-$version-external.zip"; Message = "readme.txt: missing download label" }
)) {
    $lines = $good.Clone()
    $lines[$case.Line] = $case.Text
    Write-FixtureText $readme $lines
    Assert-ReleaseCheck $case.Name 1 $case.Message
}
foreach ($i in 0, 2, 3, 4, 5, 6) {
    $lines = $good.Clone()
    $lines[$i] = $lines[$i].Replace($version, $stale)
    Write-FixtureText $readme $lines
    Assert-ReleaseCheck "stale release version on line $($i + 1)" 1 "readme.txt:$($i + 1):"
}
Write-FixtureText $readme $good

$image = Join-Path $fixture "version-resource.dll"
# The compiler writes version resources into a disposable assembly. It is never run.
Add-Type -OutputAssembly $image -TypeDefinition @"
using System.Reflection;
[assembly: AssemblyVersion("$version")]
[assembly: AssemblyFileVersion("$version")]
[assembly: AssemblyInformationalVersion("$version")]
public class ReleaseVersionResource {}
"@
Copy-Item -LiteralPath $image -Destination $setup
Copy-Item -LiteralPath $image -Destination $console
Assert-ReleaseCheck "matching readme and both resources" 0 "release files: $version, 2026-11-30"
Assert-ReleaseCheck "matching requested release version" 0 "release files: $version" @("-ExpectedVersion", $version)
Assert-ReleaseCheck "older snapshot cannot satisfy newer release version" 1 "expected release version $stale, found $version" @("-ExpectedVersion", $stale)

$cutReadme = Join-Path $fixture "cut-readme.txt"
$cutOptions = @("-DownloadReadme", $cutReadme, "-DownloadRoot", $folder, "-ReleaseDate", ($good[1] -replace '^Released |\.$'))
$retiredLabel = "rdc-usb-windows-$version-external.zip"
Write-FixtureText $cutReadme ($good + "rdc-usb-windows-$stale-external.zip")
Assert-ReleaseCheck "cut readme may name a previous external download" 0 "release files: $version" $cutOptions
$readmeOnly = @("-ReadmeOnly", "-DownloadReadme", $cutReadme, "-ReleaseDate", ($good[1] -replace '^Released |\.$'))
Assert-ReleaseCheck "cut readme can be checked before images exist" 0 "release readme: $version" $readmeOnly
Write-FixtureText $cutReadme ($good + $retiredLabel.ToUpperInvariant())
Assert-ReleaseCheck "cut readme refuses its retired download alongside the base label" 1 "release readme names $retiredLabel" $cutOptions
Assert-ReleaseCheck "preflight refuses a retired download label" 1 "release readme names $retiredLabel" $readmeOnly
Write-FixtureText $readme ($good + $retiredLabel)
Assert-ReleaseCheck "tracked readme may name its historical external download" 0 "release files: $version"
Write-FixtureText $readme $good

$wrongImage = Join-Path (Split-Path -Parent $shell) "../notepad.exe"
if (-not (Test-Path -LiteralPath $wrongImage -PathType Leaf)) {
    $wrongImage = Join-Path ([Environment]::SystemDirectory) "cmd.exe"
}
foreach ($path in @($setup, $console)) {
    $name = Split-Path -Leaf $path
    Copy-Item -LiteralPath $wrongImage -Destination $path -Force
    Assert-ReleaseCheck "wrong $name resource" 1 "${name}: expected file and product version resource $version"
    Copy-Item -LiteralPath $image -Destination $path -Force
}
Write-FixtureText $console @("No version resource")
Assert-ReleaseCheck "missing RDCUINST.EXE resource" 1 "RDCUINST.EXE: expected file and product version resource $version"
