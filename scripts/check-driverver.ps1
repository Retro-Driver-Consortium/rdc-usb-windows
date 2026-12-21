# check-driverver.ps1 - the DriverVer check: every Windows-owned INF carries
# the same date, and none carries the placeholder token (scripts\driverver.ps1
# states the rule).
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\check-driverver.ps1
#       [-Root <tree>] [-Path <folder> ...] [-Date <MM/dd/yyyy>] [-Release] [-Source]
#
# What is read: every .inf and .inx under each -Path (relative to -Root;
# default out\pkg, the packages), recursively. The default package scan
# requires the recorded class pin to match the release inventory before checking
# the pinned function-driver INFs by release hash. An INF with no DriverVer line
# carries no date and is not counted. It fails when a staged INF still holds
# @DRIVERVER_DATE@, when a DriverVer line is not a date written MM/dd/yyyy or
# there is more than one, when the INFs carry different dates, when -Date is
# given and an INF carries another. -Release requires an explicit cut date
# from -Date or RDCU_DRIVERVER_DATE.
#
# -Source reads the tracked form instead (default -Path src): every DriverVer
# line is DriverVer=@DRIVERVER_DATE@,<version>.
#
# Exit 0 when the INFs are right, 1 otherwise. Its last line on success says
# how many INFs it read and the one date.
#
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

[CmdletBinding()]
param(
    [string]$Root = "",
    [string[]]$Path = @(),
    [string]$Date = "",
    [switch]$Release,
    [switch]$Source
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
. (Join-Path $PSScriptRoot "driverver.ps1")
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path
if ($Source -and ($Date -ne "" -or $Release)) { Write-Err "-Source reads the tracked form: -Date and -Release do not go with it"; exit 2 }
if ($Release) {
    $serialInf = Join-Path $Root "src\wdm\class\rdcuserw.inf"
    if ((Test-Path -LiteralPath $serialInf -PathType Leaf) -and
        (Select-String -LiteralPath $serialInf -SimpleMatch "RDCU_SERIAL_PORTS_PLACEHOLDER" -Quiet)) {
        Write-Err "serial/95: rdcuserw.inf still has the Ports placeholder"
        exit 1
    }
}
if ($Release -and $Date -eq "") {
    if ([string]::IsNullOrEmpty($env:RDCU_DRIVERVER_DATE)) {
        Write-Err "-Release requires -Date or RDCU_DRIVERVER_DATE (MM/dd/yyyy)"
        exit 2
    }
    $Date = $env:RDCU_DRIVERVER_DATE
    if (-not (Test-DriverVerDate $Date)) { Write-Err "RDCU_DRIVERVER_DATE is not a date written MM/dd/yyyy"; exit 2 }
}
if ($Date -ne "" -and -not (Test-DriverVerDate $Date)) { Write-Err "-Date '$Date' is not a date written MM/dd/yyyy"; exit 2 }
if ($Path.Count -eq 0) { $Path = @($(if ($Source) { "src" } else { "out\pkg" })) }

$dirs = @()
foreach ($p in $Path) {
    $full = if ([System.IO.Path]::IsPathRooted($p)) { $p } else { Join-Path $Root $p }
    if (-not (Test-Path -LiteralPath $full -PathType Container)) { Write-Err "DriverVer check: $full is not a folder"; exit 1 }
    $dirs += (Resolve-Path -LiteralPath $full).Path
}
$classInfHashes = @{}
$pinFile = Join-Path $Root "src\wdm\class.commit"
if (-not $Source -and -not $PSBoundParameters.ContainsKey("Path") -and
    (Test-Path -LiteralPath $pinFile -PathType Leaf)) {
    try {
        $pin = Get-ClassCommit $Root
        Assert-ClassReleasePin $pin
    } catch {
        Write-Err "$_"
        exit 1
    }
    $classReleaseFiles = Get-ClassReleaseFiles $pin
    if ($classReleaseFiles.Count -gt 0 -and -not (Get-PackageUasPart $Root)) {
        Remove-ClassReleaseUas $classReleaseFiles
    }
    $classInfHashes = Get-ClassReleaseInfHashes $classReleaseFiles
    if ($classInfHashes.Count -gt 0) {
        $packageRoot = $dirs[0]
        $dirs = @(Get-ChildItem -LiteralPath $packageRoot -Directory | ForEach-Object FullName)
        if ($dirs.Count -eq 0) {
            Write-Err "DriverVer check: no package flavour directories under $packageRoot"
            exit 1
        }
    }
}
$errs = @(Test-DriverVerDates -Dir $dirs -Date $Date -Source:$Source -ClassInfHashes $classInfHashes)
if ($errs.Count -gt 0) {
    foreach ($e in $errs) { Write-Err $e }
    Write-Err "DriverVer check: $($errs.Count) fault(s)"
    exit 1
}
if ($Source) { Write-Ok "DriverVer check: $($script:DriverVerCounted) tracked INF(s) with DriverVer=$($script:DriverVerToken)" }
else {
    $one = $script:DriverVerDates
    $owner = if ($classInfHashes.Count -gt 0) { "Windows-owned " } else { "" }
    Write-Ok ("DriverVer check: {0} staged {1}INF(s), one date{2}" -f $script:DriverVerCounted, $owner, $(if ($one.Count -eq 1) { " " + $one[0] } else { " (none carries one)" }))
    if ($classInfHashes.Count -gt 0) {
        Write-Ok "DriverVer check: $($script:DriverVerPinnedCounted) pinned function-driver INF(s) matched across $($dirs.Count) package flavour(s)"
    }
}
exit 0
