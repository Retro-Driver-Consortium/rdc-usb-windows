# make-nt-setup-disk.ps1 - the driver disk of Windows NT 3.1 to 4.0's
# text-mode Setup under rdc-winwdm (design record 0068, section 3.2; roadmap
# task 19.5; questions 1689, 1697 and 1761), made on the user's machine from
# this project's package and the user's own copy of rdc-winwdm's release:
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\make-nt-setup-disk.ps1
#       -Package <build-ntboot.ps1 output> -Winwdm <rdc-winwdm release folder>
#       -Out <folder> [-Image <file>] [-CdI386 <the user's NT CD I386 folder>]
#
# With -BootFamily NT4|NT35|NT31|NT4X|NT35X|NT31X, -Package is the ready BOOT Setup folder
# and supplies the pinned host and root catalog. Omit -Winwdm. -Out names
# a new local folder. The standalone mode takes the three provider files
# from -Package and finds WDMHOST.SYS in -Winwdm and its subfolders.
#
# Refused, naming what is missing: a package folder without the three
# files; no WDMHOST.SYS, or two that differ; a WDMHOST.SYS that does not
# carry rdc-winwdm's provider device name, \Device\WdmHostImages, in UTF-16
# (one built before rdc-winwdm's design record 0035 would host nothing at a
# first start: record 0068, section 3.2).
#
# -CdI386 optionally takes DISK.SYS from the user's own NT CD I386 folder,
# refusing anything other than an x86 native PE driver image. It is copied
# unchanged as RDCUDISK.SYS for the separate Setup-only disk class instance
# (record 0068, question 1933). No Microsoft file is tracked or included in
# downloads. Without it, text-mode Setup onto USB needs that copy added.
#
# -Out gets the disk's files at its root: txtsetup.oem, rdcuboot.tag,
# rdcuboot.sys, WDMHOST.SYS and, with -CdI386, RDCUDISK.SYS. An existing
# folder loses only these names first, including any stale RDCUDISK.SYS.
# Copied to a medium Setup reads as its driver disk, the folder is the disk.
#
# -Image also writes a 1.44 MB floppy image of the folder, with
# scripts\make-f6-floppy.ps1, where the files fit one; where they do
# not, the image is not made, the total is said, and the script fails. The
# disk need not fit a floppy (the maintainers' decision, question 1761):
# without -Image only the folder is made, whatever its size.
#
# Exit 0 when the folder (and the image, with -Image) is written; 1 otherwise.

[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Package,
    [string]$Winwdm = "",
    [Parameter(Mandatory = $true)][string]$Out,
    [string]$Image = "",
    [string]$CdI386 = "",
    [ValidateSet("NT4", "NT35", "NT31", "NT4X", "NT35X", "NT31X")][string]$BootFamily = "",
    [string]$Root = ""
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
if ($Root -eq "") { $Root = Split-Path -Parent $PSScriptRoot }

function Fail([string]$Message) { Write-Host "ERROR: $Message"; exit 1 }

if (-not (Test-Path -LiteralPath $Package -PathType Container)) { Fail "no package folder at $Package" }
$Package = (Resolve-Path -LiteralPath $Package).Path
$ours = @("txtsetup.oem", "rdcuboot.tag", "rdcuboot.sys")
if ($BootFamily -ne "") {
    if ($Winwdm -ne "") { Fail "BOOT has its pinned WDMHOST.SYS; omit -Winwdm" }
    $python = if ($env:RDCU_PYTHON) { $env:RDCU_PYTHON } else { "python" }
    & $python -I (Join-Path $PSScriptRoot "boot-package.py") media --root $Root --boot $Package --family $BootFamily
    if ($LASTEXITCODE -ne 0) { Fail "BOOT $BootFamily media inventory failed" }
    $ours = @("TXTSETUP.OEM", "RDCUBOOT.TAG", "RDCUBOOT.SYS", "RDCUBOOT.CAT")
    $hostFile = Join-Path $Package "WDMHOST.SYS"
} else {
    foreach ($n in $ours) {
        if (-not (Test-Path -LiteralPath (Join-Path $Package $n) -PathType Leaf)) {
            Fail "$Package holds no ${n}: give the output folder of scripts\build-ntboot.ps1, or select a ready BOOT folder with -BootFamily"
        }
    }
    if ($Winwdm -eq "" -or -not (Test-Path -LiteralPath $Winwdm -PathType Container)) { Fail "give the rdc-winwdm release folder with -Winwdm" }
    $Winwdm = (Resolve-Path -LiteralPath $Winwdm).Path

    # WDMHOST.SYS in the release, one by its bytes.
    $hosts = @(Get-ChildItem -LiteralPath $Winwdm -Recurse -File | Where-Object { $_.Name -ieq "WDMHOST.SYS" })
    if ($hosts.Count -eq 0) { Fail "no WDMHOST.SYS in $Winwdm or its sub folders: give the folder of rdc-winwdm's release" }
    $hashes = @($hosts | ForEach-Object { (Get-FileHash -Algorithm SHA256 -LiteralPath $_.FullName).Hash } | Sort-Object -Unique)
    if ($hashes.Count -gt 1) {
        Fail "$Winwdm holds $($hosts.Count) WDMHOST.SYS that differ ($(($hosts | ForEach-Object { $_.FullName }) -join ', ')): give the folder of one release"
    }
    $hostFile = $hosts[0].FullName
    $bytes = [System.IO.File]::ReadAllBytes($hostFile)
    $mark = [System.Text.Encoding]::Unicode.GetBytes("\Device\WdmHostImages")
    $found = $false
    for ($i = 0; $i -le $bytes.Length - $mark.Length -and -not $found; $i++) {
        if ($bytes[$i] -ne $mark[0]) { continue }
        $k = 1
        while ($k -lt $mark.Length -and $bytes[$i + $k] -eq $mark[$k]) { $k++ }
        if ($k -eq $mark.Length) { $found = $true }
    }
    if (-not $found) {
        Fail "$hostFile does not carry rdc-winwdm's provider device name (\Device\WdmHostImages): it is a WDMHOST.SYS without the additions for a system's start (rdc-winwdm's design record 0035), which would host nothing at the first start. Use a release of rdc-winwdm that has them."
    }
}

# Match RdcubDriverImage's file checks (PE/COFF headers and raw sections).
function Test-DriverImage([byte[]]$Data) {
    $size = $Data.Length
    if ($size -lt 64 -or $Data[0] -ne 77 -or $Data[1] -ne 90) { return $false }
    $pe = [long][BitConverter]::ToUInt32($Data, 60)
    if ($pe + 24 -gt $size -or [BitConverter]::ToUInt32($Data, $pe) -ne 0x4550) { return $false }
    if ([BitConverter]::ToUInt16($Data, $pe + 4) -ne 0x14c) { return $false }
    $sects = [BitConverter]::ToUInt16($Data, $pe + 6)
    $optSize = [BitConverter]::ToUInt16($Data, $pe + 20)
    $opt = $pe + 24
    if ($sects -eq 0 -or $optSize -lt 96 -or $opt + $optSize -gt $size) { return $false }
    if ([BitConverter]::ToUInt16($Data, $opt) -ne 0x10b -or [BitConverter]::ToUInt16($Data, $opt + 68) -ne 1) { return $false }
    $sec = $opt + $optSize
    if ($sec + $sects * 40 -gt $size) { return $false }
    for ($i = 0; $i -lt $sects; $i++) {
        $raw = [long][BitConverter]::ToUInt32($Data, $sec + $i * 40 + 20)
        $rawSize = [long][BitConverter]::ToUInt32($Data, $sec + $i * 40 + 16)
        if ($rawSize -ne 0 -and $raw + $rawSize -gt $size) { return $false }
    }
    return $true
}
$diskFile = ""
if ($CdI386 -ne "") {
    $diskFile = Join-Path $CdI386 "DISK.SYS"
    if (-not (Test-Path -LiteralPath $diskFile -PathType Leaf)) { Fail "no DISK.SYS in $CdI386 (the user's Windows NT CD I386 folder)" }
    $diskFile = (Resolve-Path -LiteralPath $diskFile).Path
    if (-not (Test-DriverImage ([System.IO.File]::ReadAllBytes($diskFile)))) { Fail "$diskFile is not an x86 native PE driver image" }
}

# The folder, refused before anything in it changes where it is the
# folder of a source (it would be emptied of the files it is made from).
# $Out is made absolute against PowerShell's own location, as every later
# use of it is, before the comparison.
$Out = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Out)
if ($BootFamily -ne "") {
    if ((Test-Path -LiteralPath $Out) -or
        $Out.StartsWith($Package.TrimEnd('\') + '\', [StringComparison]::OrdinalIgnoreCase)) {
        Fail "local BOOT media require a new output folder outside the source: $Out"
    }
}
$outFull = $Out.TrimEnd('\')
$sourceDirs = @($Package, (Split-Path -Parent $hostFile))
if ($diskFile -ne "") { $sourceDirs += (Split-Path -Parent $diskFile) }
foreach ($srcDir in $sourceDirs) {
    if ([string]::Equals($outFull, $srcDir.TrimEnd('\'), [System.StringComparison]::OrdinalIgnoreCase)) {
        Fail "-Out $Out is the folder of a file the disk is made from ($srcDir): give another folder"
    }
}
if (-not (Test-Path -LiteralPath $Out)) { [void](New-Item -ItemType Directory -Path $Out) }
foreach ($n in $ours + @("WDMHOST.SYS", "RDCUDISK.SYS")) {
    $p = Join-Path $Out $n
    if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Force }
}
foreach ($n in $ours) { Copy-Item -LiteralPath (Join-Path $Package $n) -Destination (Join-Path $Out $n) }
Copy-Item -LiteralPath $hostFile -Destination (Join-Path $Out "WDMHOST.SYS")
$diskNames = $ours + @("WDMHOST.SYS")
if ($diskFile -ne "") {
    Copy-Item -LiteralPath $diskFile -Destination (Join-Path $Out "RDCUDISK.SYS")
    $diskNames += "RDCUDISK.SYS"
}
if ($BootFamily -ne "") {
    $mode = @()
    if ($diskFile -ne "") { $mode += "--local" }
    & $python -I (Join-Path $PSScriptRoot "boot-package.py") media --root $Root --boot $Out --family $BootFamily @mode
    if ($LASTEXITCODE -ne 0) { Fail "local BOOT $BootFamily verification failed" }
    if ($diskFile -ne "" -and
        (Get-FileHash -LiteralPath $diskFile).Hash -ne (Get-FileHash -LiteralPath (Join-Path $Out "RDCUDISK.SYS")).Hash) {
        Fail "RDCUDISK.SYS differs from the CD input"
    }
}
$total = 0
foreach ($n in $diskNames) {
    $f = Get-Item -LiteralPath (Join-Path $Out $n)
    $total += $f.Length
    Write-Host ("  {0,-13} {1,9} bytes  {2}" -f $f.Name, $f.Length, (Get-FileHash -Algorithm SHA256 -LiteralPath $f.FullName).Hash.ToLowerInvariant())
}
Write-Host "OK: the NT 3.1 to 4.0 Setup disk in $Out, $total bytes, WDMHOST.SYS from $hostFile"

if ($Image -ne "") {
    # A 1.44 MB FAT12 floppy: 2,847 clusters of 512 bytes for files
    # (make-f6-floppy.ps1's layout), each file a whole number of them.
    $clusters = 0
    foreach ($n in $diskNames) { $clusters += [Math]::Ceiling((Get-Item -LiteralPath (Join-Path $Out $n)).Length / 512) }
    if ($clusters -gt 2847) {
        Fail "the disk files, $total bytes, need $clusters sectors of a 1.44 MB floppy's 2,847: no floppy image is made; the folder $Out is the disk, for a medium that holds it"
    }
    $powershell = (Get-Process -Id $PID).Path
    $mode = @()
    if ($BootFamily -ne "") {
        $mode += @("-BootFamily", $BootFamily, "-Root", $Root)
        if ($diskFile -ne "") { $mode += "-BootLocal" }
    } else {
        $mode += "-LegacyNtDisk"
    }
    & $powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "make-f6-floppy.ps1") -Package $Out -Out $Image @mode
    if ($LASTEXITCODE -ne 0) { Fail "the floppy image was not written (make-f6-floppy.ps1)" }
    Write-Host "OK: the floppy image $Image"
}
exit 0
