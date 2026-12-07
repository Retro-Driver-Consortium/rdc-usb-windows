# check-98me.ps1 - check the Windows 98 SE and ME function-driver offers in
# a staged package (design records 0002 section 9.11 and 0137).
# Scan direct files in USBDRV\<kind>\98-me and USBDRV\test\<offer>\98-me,
# including the separately staged Realtek storage offer, and the UAS set in
# 98-me\ (rdcuas.inf, rdcuas.sys, rdcuasio.inf, rdcuasio.pdr), which Setup
# stages into the same shared offer folder (design record 0072, section
# 2.4). Setup skips README files and copies the rest of the basic
# top-level 98-me family separately.
# Setup refuses repeated basenames regardless of case or file contents.
# Require i386 (0x014C) for every PE image and $Chicago$ or $Windows 95$ in
# each INF's [Version] Signature. The package legitimately shares some
# i386 images and 9x INFs with NT. Path and pinned-byte checks in packaging
# cover the source inventory. Archive checks verify the staged bytes.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\check-98me.ps1
#       -Root <package root> [-RequireOffers]

[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Root,
    [switch]$RequireOffers
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0

function Test-9xSignature([string]$Path) {
    $version = $false
    $signatures = @(
        foreach ($line in [IO.File]::ReadAllLines($Path)) {
            if ($line -match '^\s*\[') {
                $version = $line -match '^\s*\[Version\]\s*(?:;.*)?$'
            } elseif ($version -and $line -match '^\s*Signature\s*=\s*([^;]*?)[ \t]*(?:;.*)?$') {
                $Matches[1]
            }
        }
    )
    return $signatures.Count -eq 1 -and
        $signatures[0] -in @('$Chicago$', '"$Chicago$"', '$Windows 95$', '"$Windows 95$"')
}

function Get-PeMachine([string]$Path) {
    $bytes = [IO.File]::ReadAllBytes($Path)
    if ($bytes.Length -lt 64 -or $bytes[0] -ne 0x4D -or $bytes[1] -ne 0x5A) { return }
    # PE/COFF, "MS-DOS Stub", "Signature (Image Only)" and "COFF File Header".
    $pe = [long][BitConverter]::ToUInt32($bytes, 0x3C)
    if ($pe -gt $bytes.Length - 4 -or [BitConverter]::ToUInt32($bytes, $pe) -ne 0x4550) { return }
    if ($pe -gt $bytes.Length - 6) { throw "truncated PE machine field: $Path" }
    return [BitConverter]::ToUInt16($bytes, $pe + 4)
}

$pkg = Get-Item -LiteralPath $Root
if (-not $pkg.PSIsContainer) { throw "the package root is not a directory: $Root" }
$offers = Join-Path $pkg.FullName "USBDRV"
$names = @{}
$files = 0
$images = 0
$infs = 0
$failed = $false
$candidates = @()
if (Test-Path -LiteralPath $offers -PathType Container) {
    foreach ($file in (Get-ChildItem -LiteralPath $offers -File -Recurse -Force | Sort-Object FullName)) {
        $rel = $file.FullName.Substring($offers.Length + 1)
        if ($rel -notmatch '^(?:test\\[^\\]+|(?!test\\)[^\\]+)\\98-me\\[^\\]+$' -or
            $file.Name -match '^README(?:\.|$)') { continue }
        $candidates += @{ File = $file; Rel = "USBDRV\$rel" }
    }
}
foreach ($name in @("rdcuas.inf", "rdcuas.sys", "rdcuasio.inf", "rdcuasio.pdr")) {
    $path = Join-Path $pkg.FullName "98-me\$name"
    if (Test-Path -LiteralPath $path -PathType Leaf) {
        $candidates += @{ File = (Get-Item -LiteralPath $path -Force); Rel = "98-me\$name" }
    }
}
if ($candidates.Count -gt 0) {
    foreach ($candidate in $candidates) {
        $file = $candidate.File
        $rel = $candidate.Rel
        $files++
        if ($names.ContainsKey($file.Name)) {
            Write-Host "ERROR: 98-ME offer duplicate basename: $rel and $($names[$file.Name])"
            $failed = $true
        } else {
            $names[$file.Name] = $rel
        }
        $machine = Get-PeMachine $file.FullName
        if ($null -ne $machine) {
            $images++
            if ($machine -ne 0x014C) {
                Write-Host ("ERROR: {0}: PE machine 0x{1:X4}, expected i386 (0x014C)" -f $rel, $machine)
                $failed = $true
            }
        }
        if ($file.Extension -ieq ".inf") {
            $infs++
            if (-not (Test-9xSignature $file.FullName)) {
                Write-Host "ERROR: ${rel}: expected a 9x Signature in [Version]"
                $failed = $true
            }
        }
    }
}
if ($RequireOffers -and $files -eq 0) {
    Write-Host "ERROR: no 98-ME offer files found under $offers"
    exit 1
}
if ($failed) { exit 1 }
Write-Host "OK: 98-ME offers: $files file(s), $images PE image(s), $infs INF(s)"
exit 0
