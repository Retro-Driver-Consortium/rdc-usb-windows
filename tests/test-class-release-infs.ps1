# SPDX-License-Identifier: GPL-2.0-or-later
[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$WorkDir)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
$repo = Split-Path -Parent $PSScriptRoot
. (Join-Path $repo "scripts\driverver.ps1")
$files = Get-ClassReleaseFiles $script:ClassReleasePin
$manifest = Get-ClassReleaseInfHashes $files
if ($manifest.Count -ne 32) { throw "Expected 32 pinned release INF references, found $($manifest.Count)" }

$root = Join-Path (Resolve-Path -LiteralPath $WorkDir).Path ([guid]::NewGuid().ToString())
New-Item -ItemType Directory -Path $root | Out-Null
try {
    $rel = "USBDRV/gamepad/nt-x64/rdcupadx.inf"
    $inf = Join-Path $root $rel
    New-Item -ItemType Directory -Path (Split-Path $inf) | Out-Null
    $expected = "[Version]`r`nDriverVer=11/30/2026,0.1.1.0`r`n"
    [IO.File]::WriteAllText($inf, $expected, [Text.Encoding]::ASCII)
    $hashes = @{ $rel = (Get-FileHash -LiteralPath $inf).Hash }
    [IO.File]::WriteAllText((Join-Path $root "windows.inf"), "DriverVer=12/01/2026,0.1.3.0", [Text.Encoding]::ASCII)
    function Check-Result([string]$Name, [string]$Fault = "") {
        $errors = @(Test-DriverVerDates -Dir @($root) -Date "12/01/2026" -ClassInfHashes $hashes)
        if ($Fault -eq "") {
            if ($errors.Count -ne 0) { throw "$Name failed: $errors" }
        } elseif ($errors.Count -ne 1 -or $errors[0] -notlike "*$Fault*") {
            throw "$Name failed: $errors"
        }
        Write-Host "PASS $Name"
    }
    Check-Result "Different owner dates pass"
    foreach ($change in @(
        @{ Name = "FD date"; Old = "11/30/2026"; New = "11/29/2026" },
        @{ Name = "FD version"; Old = "0.1.1.0"; New = "0.1.0.0" },
        @{ Name = "FD comment"; Old = "[Version]"; New = "; comment`r`n[Version]" },
        @{ Name = "FD directive"; Old = "DriverVer"; New = ";DriverVer" }
    )) {
        [IO.File]::WriteAllText($inf, $expected.Replace($change.Old, $change.New), [Text.Encoding]::ASCII)
        Check-Result "Altered $($change.Name) fails" "differ from the pinned function-driver release"
    }
    Remove-Item -LiteralPath $inf
    Check-Result "Absent FD INF fails" "missing pinned function-driver release INF"
    [IO.File]::WriteAllText($inf, $expected, [Text.Encoding]::ASCII)
    $extra = Join-Path (Split-Path $inf) "unknown.inf"
    [IO.File]::WriteAllText($extra, $expected, [Text.Encoding]::ASCII)
    Check-Result "Unrecognized offered INF fails" "no pinned function-driver release INF"
    $sysRel = "USBDRV/gamepad/nt-x64/rdcupad.sys"
    $sys = Join-Path $root $sysRel
    [IO.File]::WriteAllBytes($sys, [byte[]]@(0, 128, 255))
    $release = @{ $sysRel = @{ Hash = (Get-FileHash -LiteralPath $sys).Hash } }
    if (@(Test-ClassReleaseFiles $root $release).Count -ne 0) { throw "Exact binary copy failed" }
    Write-Host "PASS Exact binary copy passes"
    [IO.File]::WriteAllBytes($sys, [byte[]]@(0, 129, 255))
    if (@(Test-ClassReleaseFiles $root $release) -notlike "*bytes differ*") { throw "Altered binary passed" }
    Write-Host "PASS Altered binary fails"
    Remove-Item -LiteralPath $sys
    if (@(Test-ClassReleaseFiles $root $release) -notlike "*missing pinned*") { throw "Absent binary passed" }
    Write-Host "PASS Absent binary fails"
    Remove-Item -LiteralPath $inf, $extra
    $alias = Join-Path $root "98-me\rdcumsio.inf"
    New-Item -ItemType Directory -Path (Split-Path $alias) | Out-Null
    [IO.File]::WriteAllText($alias, $expected, [Text.Encoding]::ASCII)
    $hashes = @{ "98-me/rdcumsio.inf" = (Get-FileHash -LiteralPath $alias).Hash }
    Check-Result "The 98-me rdcumsio.inf fulfils its pinned INF reference"
    Write-Host "11 fixture cases passed"
} finally {
    # Files are isolated under the explicitly supplied scratch directory.
    $resolved = (Resolve-Path -LiteralPath $root).Path
    if ((Split-Path $resolved) -eq (Resolve-Path -LiteralPath $WorkDir).Path) {
        Remove-Item -LiteralPath $resolved -Recurse
    }
}
