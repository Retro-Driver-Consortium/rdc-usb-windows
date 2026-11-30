# make-f6-floppy.ps1 - the F6 floppy image for Windows 2000 and XP text-mode
# Setup and for the Recovery Console (roadmap task 8.3; design record 0012,
# section 4), made from a prepared Setup folder:
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\make-f6-floppy.ps1
#       -Package <prepared Setup folder> -Out <image>
#       [-CdI386 <the I386 folder of the user's own Windows 2000 or XP CD>]
#
# -BootFamily X86|X64|NT4|NT35|NT31|NT4X|NT35X|NT31X uses the explicit BOOT inventory and
# checks the catalog and written image. Full X86 with -CdI386 takes
# -LocalFolder, -Out, or both. -FullOem supplies the full X86 template
# outside the read-only ready folder. -BootTarget selects its CD version.
#
# The image is a 1.44 MB FAT12 floppy (2,880 sectors of 512 bytes, the
# geometry of a 3.5-inch high-density disk) holding in its root directory
# txtsetup.oem, every file it names on its disk d1 (the image, the helper
# where there is one, and the INF) and the catalog each of those INFs names
# by a CatalogFile line where the folder holds it (rdcuxhci.cat once
# scripts\sign-test.ps1 has signed the 64-bit folder). The folder's other
# files are not put on the floppy: Setup reads none of them, and the class
# drivers of rdc-usb-function-drivers beside them are installed after Setup
# (design record 0012, section 11.6; roadmap question 181); the test
# certificate, rdcutest.cer, which a machine adds to its stores once
# installed, no longer goes on the floppy. Text-mode Setup reads
# txtsetup.oem from the root of drive A: and finds its disk by the tag file
# the [Disks] line names (\rdcuxhci.sys), so the files sit at the root.
# Written by this script byte by byte, with no tool beside PowerShell; the
# volume label is RDCU_F6, every file's time is the earliest a FAT directory entry can
# hold, so the same package always makes the same image.
#
# -CdI386 also copies USBD.SY_, HIDCLASS.SY_, HIDPARSE.SY_ and USBSTOR.SY_
# from that folder to the image's root: the disk d2 of the 32-bit
# txtsetup.oem's option RDCUXW2K, which the package never carries (they
# are Microsoft's files: none is tracked in this repository or put in a
# package; src\wdm\txtsetup.oem says why the option needs them). The
# folder is the user's own media, only read. The 32-bit txtsetup.oem makes RDCUXW2K
# its default (roadmap question 128), so a package whose txtsetup.oem has a
# disk d2 needs -CdI386, and its floppy is not made without it; a package
# with no disk d2 (the 64-bit one) refuses -CdI386.
#
# The boot sector holds no loader: a computer started from this floppy is
# told to start from another disk (INT 18h).
#
# Exit 0 when the image is written; 1 otherwise. An image already at -Out is
# written over.

[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Package,
    [string]$Out = "",
    [string]$CdI386 = "",
    [ValidateSet("X86", "X64", "NT4", "NT35", "NT31", "NT4X", "NT35X", "NT31X")][string]$BootFamily = "",
    [switch]$BootLocal,
    [switch]$BootSigned,
    [string]$LocalFolder = "",
    [string]$FullOem = "",
    [ValidateSet("w2k", "xp", "w2003")][string]$BootTarget = "",
    [string]$Root = "",
    [string]$Wdk = ""
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
if ($Root -eq "") { $Root = Split-Path -Parent $PSScriptRoot }

function Fail([string]$Message) { Write-Host "ERROR: $Message"; exit 1 }

if (-not (Test-Path -LiteralPath $Package -PathType Container)) { Fail "no package folder at $Package" }
$Package = (Resolve-Path -LiteralPath $Package).Path
$python = if ($env:RDCU_PYTHON) { $env:RDCU_PYTHON } else { "python" }
$helper = Join-Path $PSScriptRoot "boot-package.py"
if ($Out -eq "" -and $LocalFolder -eq "") { Fail "give -Out or a local X86 -LocalFolder" }
if ($BootFamily -ne "") {
    foreach ($path in @($Out, $LocalFolder)) {
        if ($path -eq "") { continue }
        $full = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($path)
        if ($full.TrimEnd('\') -ieq $Package.TrimEnd('\') -or
            $full.StartsWith($Package.TrimEnd('\') + '\', [StringComparison]::OrdinalIgnoreCase)) {
            Fail "local output overlaps the BOOT source: $full"
        }
        foreach ($itemPath in @($full, (Split-Path -Parent $full))) {
            if ((Test-Path -LiteralPath $itemPath) -and
                ((Get-Item -LiteralPath $itemPath -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)) {
                Fail "local output has a reparse point: $itemPath"
            }
        }
    }
}
if ($BootSigned -and $BootFamily -ne "X64") { Fail "-BootSigned requires X64 media" }
if ($LocalFolder -ne "" -and ($CdI386 -eq "" -or $BootFamily -ne "X86")) { Fail "-LocalFolder requires an X86 BOOT folder and -CdI386" }
if ($BootFamily -ne "" -and $CdI386 -ne "") {
    if ($BootFamily -ne "X86" -or $BootLocal) { Fail "-CdI386 here assembles full X86 BOOT media" }
    Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
    $makecat = Get-Wdk71MakeCat -Root $Root -Wdk $Wdk
    if ($FullOem -eq "") { $FullOem = Join-Path $Root "src\wdm\txtsetup.oem" }
    $target = if ($LocalFolder -ne "") { $LocalFolder } else { $Out }
    $target = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($target)
    if ($LocalFolder -ne "" -and (Test-Path -LiteralPath $target)) { Fail "local folder already exists: $target" }
    $stage = Join-Path (Split-Path -Parent $target) ("f6-" + [Guid]::NewGuid().ToString("N"))
    try {
        $targetMode = @()
        if ($BootTarget -ne "") { $targetMode = @("--target", $BootTarget) }
        & $python -I $helper local-x86 --root $Root --package $Package --boot $stage --template $FullOem --cd $CdI386 --makecat $makecat @targetMode
        if ($LASTEXITCODE -ne 0) { Fail "full X86 BOOT assembly failed" }
        if ($Out -ne "") {
            & (Get-Process -Id $PID).Path -NoProfile -ExecutionPolicy Bypass -File $PSCommandPath `
                -Package $stage -Out $Out -BootFamily X86 -BootLocal -Root $Root
            if ($LASTEXITCODE -ne 0) { Fail "full X86 BOOT image failed" }
        }
        if ($LocalFolder -ne "") { [IO.Directory]::Move($stage, $target) }
    } finally {
        if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
    }
    exit 0
}

$files = New-Object System.Collections.Generic.List[object]
$bootMode = @()
if ($BootFamily -ne "") {
    if ($BootLocal) { $bootMode += "--local" }
    if ($BootSigned) { $bootMode += "--signed" }
    $lines = @(& $python -I $helper media --root $Root --boot $Package --family $BootFamily @bootMode)
    if ($LASTEXITCODE -ne 0) { Fail "BOOT $BootFamily media inventory failed" }
    foreach ($line in $lines) {
        if ($line.StartsWith("FILE ")) {
            $name = $line.Substring(5)
            $files.Add(@{ Name = $name; Path = (Join-Path $Package $name) })
        } else { Write-Host $line }
    }
} else {
    $oemPath = Join-Path $Package "txtsetup.oem"
    if (-not (Test-Path -LiteralPath $oemPath -PathType Leaf)) { Fail "$Package holds no txtsetup.oem: give a prepared Setup folder, or use -BootFamily with a BOOT Setup folder" }

    # The files: txtsetup.oem, the files it names on its disk d1 and the
    # catalogs their INFs name, in the order of their names; then disk d2's from
    # -CdI386.
    # A line without its comment: a semicolon outside a double-quoted string
    # starts one (the INF syntax rules, which txtsetup.oem follows), and with
    # -Hash a line whose first character is # is one, a rule of txtsetup.oem
    # alone. A field loses its surrounding quotes.
    function Remove-IniComment([string]$Line, [switch]$Hash) {
        $q = $false
        for ($i = 0; $i -lt $Line.Length; $i++) {
            $c = $Line[$i]
            if ($c -eq '"') { $q = -not $q }
            elseif ($c -eq ';' -and -not $q) { $Line = $Line.Substring(0, $i); break }
        }
        $t = $Line.Trim()
        if ($Hash -and $t.StartsWith("#")) { return "" }
        return $t
    }
    function Get-IniValue([string]$Field) {
        $f = $Field.Trim()
        if ($f.Length -ge 2 -and $f.StartsWith('"') -and $f.EndsWith('"')) { $f = $f.Substring(1, $f.Length - 2) }
        return $f.Trim()
    }
    $oemLines = [System.IO.File]::ReadAllLines($oemPath)
    $names = @("txtsetup.oem")
    $inFiles = $false
    foreach ($l in $oemLines) {
        $t = Remove-IniComment $l -Hash
        if ($t -match '^\[([^\]]+)\]$') { $inFiles = $Matches[1].Trim() -match '^Files\.'; continue }
        if (-not $inFiles -or $t -eq "" -or $t -notmatch "=") { continue }
        $parts = @((($t -split "=", 2)[1]) -split "," | ForEach-Object { Get-IniValue $_ })
        if ($parts.Count -ge 2 -and $parts[0] -eq "d1") { $names += $parts[1] }
    }
    # The tag file disk d1's [Disks] line names, where it is a file of its own
    # (NT 3.1 to 4.0's driver disk, scripts\make-nt-setup-disk.ps1: \rdcuboot.tag);
    # the F6 floppies' tag is the image itself, already named above.
    foreach ($l in $oemLines) {
        $t = Remove-IniComment $l -Hash
        if ($t -match '^d1\s*=(.*)$') {
            $parts = @($Matches[1] -split "," | ForEach-Object { Get-IniValue $_ })
            if ($parts.Count -ge 2 -and $parts[1] -match '^\\([^\\]+)$') { $names += $Matches[1] }
        }
    }
    foreach ($n in @($names)) {
        if (-not $n.EndsWith(".inf", [System.StringComparison]::OrdinalIgnoreCase)) { continue }
        $p = Join-Path $Package $n
        if (-not (Test-Path -LiteralPath $p -PathType Leaf)) { continue }
        foreach ($l in [System.IO.File]::ReadAllLines($p)) {
            $t = Remove-IniComment $l
            if ($t -match '^CatalogFile(\.[A-Za-z0-9_.]+)?\s*=(.*)$') {
                $cat = Get-IniValue $Matches[2]
                if ($cat -ne "" -and (Test-Path -LiteralPath (Join-Path $Package $cat) -PathType Leaf)) { $names += $cat }
            }
        }
    }
    # NT 3.x/4.0's optional Setup-only disk image is deliberately not an OEM
    # copy entry: only the floppy needs it (record 0068, question 1933).
    if ($names -contains "rdcuboot.tag" -and (Test-Path -LiteralPath (Join-Path $Package "RDCUDISK.SYS") -PathType Leaf)) {
        $names += "RDCUDISK.SYS"
    }
    $picked = @{}
    foreach ($n in $names) {
        $p = Join-Path $Package $n
        if (-not (Test-Path -LiteralPath $p -PathType Leaf)) { Fail "$oemPath names $n on its disk d1, which is not in $Package" }
        $f = Get-Item -LiteralPath $p
        $k = $f.Name.ToLowerInvariant()
        if ($picked.ContainsKey($k)) { continue }
        $picked[$k] = $f
    }
    foreach ($k in ($picked.Keys | Sort-Object)) { $files.Add(@{ Name = $picked[$k].Name; Path = $picked[$k].FullName }) }
    $hasD2 = @($oemLines | Where-Object { $_ -match '^\s*d2\s*=' }).Count -gt 0
    if ($hasD2 -and $CdI386 -eq "") { Fail "$oemPath has a disk d2, the four files of the Windows CD its default choice RDCUXW2K takes: give the I386 folder of the Windows 2000 or XP CD being installed as -CdI386" }
    if ($CdI386 -ne "") {
        if (-not $hasD2) { Fail "$oemPath has no disk d2: -CdI386 is for the 32-bit package's option RDCUXW2K alone" }
        foreach ($n in @("USBD.SY_", "HIDCLASS.SY_", "HIDPARSE.SY_", "USBSTOR.SY_")) {
            $p = Join-Path $CdI386 $n
            if (-not (Test-Path -LiteralPath $p -PathType Leaf)) { Fail "no $n in $CdI386 (the I386 folder of the Windows 2000 or XP CD being installed)" }
            $files.Add(@{ Name = $n; Path = (Resolve-Path -LiteralPath $p).Path })
        }
    }
}

# The geometry of a 1.44 MB disk and its FAT12 layout.
$bps = 512; $total = 2880; $reserved = 1; $nfats = 2; $fatSecs = 9; $rootEntries = 224
$rootSecs = $rootEntries * 32 / $bps
$rootStart = $reserved + $nfats * $fatSecs
$dataStart = $rootStart + $rootSecs
$clusters = $total - $dataStart
$img = New-Object byte[] ($total * $bps)

function Put16([int]$Off, [int]$V) { $img[$Off] = [byte]($V -band 0xFF); $img[$Off + 1] = [byte](($V -shr 8) -band 0xFF) }
function Put32([int]$Off, [long]$V) { for ($i = 0; $i -lt 4; $i++) { $img[$Off + $i] = [byte](($V -shr (8 * $i)) -band 0xFF) } }
function PutText([int]$Off, [string]$S, [int]$Len) {
    $b = [System.Text.Encoding]::ASCII.GetBytes($S.PadRight($Len).Substring(0, $Len))
    [Array]::Copy($b, 0, $img, $Off, $Len)
}

# The boot sector: a jump over the BPB, the BPB of a 1.44 MB disk, the
# extended BPB, and code that hands the start to the next boot device.
$img[0] = 0xEB; $img[1] = 0x3C; $img[2] = 0x90
PutText 3 "MSDOS5.0" 8
Put16 11 $bps; $img[13] = 1; Put16 14 $reserved; $img[16] = $nfats; Put16 17 $rootEntries
Put16 19 $total; $img[21] = 0xF0; Put16 22 $fatSecs; Put16 24 18; Put16 26 2; Put32 28 0; Put32 32 0
$img[36] = 0x00; $img[38] = 0x29; Put32 39 0x52444355
PutText 43 "RDCU_F6" 11
PutText 54 "FAT12" 8
$img[62] = 0xCD; $img[63] = 0x18; $img[64] = 0xEB; $img[65] = 0xFE
$img[510] = 0x55; $img[511] = 0xAA

$fat = New-Object byte[] ($fatSecs * $bps)
function SetFat([int]$N, [int]$V) {
    $o = [int][Math]::Floor($N * 3 / 2)
    if (($N % 2) -eq 0) {
        $fat[$o] = [byte]($V -band 0xFF)
        $fat[$o + 1] = [byte](($fat[$o + 1] -band 0xF0) -bor (($V -shr 8) -band 0x0F))
    } else {
        $fat[$o] = [byte](($fat[$o] -band 0x0F) -bor (($V -shl 4) -band 0xF0))
        $fat[$o + 1] = [byte](($V -shr 4) -band 0xFF)
    }
}
SetFat 0 0xFF0
SetFat 1 0xFFF

# The root directory: the volume label, then each file, its clusters in one
# run from cluster 2 up.
$rootOff = $rootStart * $bps
$entry = 0
PutText $rootOff "RDCU_F6" 11
$img[$rootOff + 11] = 0x08
Put16 ($rootOff + 24) 0x0021
$entry++
$next = 2
$seen = @{}
foreach ($f in $files) {
    $name = $f.Name.ToUpperInvariant()
    if ($name -notmatch '^([A-Z0-9_\-]{1,8})(?:\.([A-Z0-9_\-]{1,3}))?$') { Fail "$($f.Name): not an 8.3 name" }
    if ($seen.ContainsKey($name)) { Fail "${name}: two files of that name" }
    $seen[$name] = $true
    $base = $Matches[1]; $ext = if ($Matches.Count -gt 2 -and $Matches[2]) { $Matches[2] } else { "" }
    $n = [Math]::Ceiling((Get-Item -LiteralPath $f.Path).Length / $bps)
    if ($next + $n - 2 -gt $clusters) {
        $hint = if ($BootFamily -ne "") { ". Use the Setup folder-copy route for media larger than a floppy." } else { "" }
        Fail "the files do not fit on a 1.44 MB floppy ($name and after)$hint"
    }
    if ($entry -ge $rootEntries) { Fail "more files than a floppy's root directory holds" }
    $n = [int]$n
    $data = [System.IO.File]::ReadAllBytes($f.Path)
    if ([Math]::Ceiling($data.Length / $bps) -ne $n) { Fail "$name changed while building the image" }
    $e = $rootOff + 32 * $entry
    PutText $e $base 8
    PutText ($e + 8) $ext 3
    $img[$e + 11] = 0x20
    Put16 ($e + 22) 0
    Put16 ($e + 24) 0x0021
    Put16 ($e + 26) $(if ($n -gt 0) { $next } else { 0 })
    Put32 ($e + 28) $data.Length
    if ($n -gt 0) {
        [Array]::Copy($data, 0, $img, ($dataStart + $next - 2) * $bps, $data.Length)
        for ($c = 0; $c -lt $n; $c++) {
            $cl = $next + $c
            SetFat $cl $(if ($c -eq $n - 1) { 0xFFF } else { $cl + 1 })
        }
    }
    $next += $n
    $entry++
}
for ($k = 0; $k -lt $nfats; $k++) { [Array]::Copy($fat, 0, $img, ($reserved + $k * $fatSecs) * $bps, $fat.Length) }

$outFull = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Out)
if ($BootFamily -ne "") {
    $tmp = "$outFull.$([Guid]::NewGuid().ToString('N')).tmp"
    try {
        [System.IO.File]::WriteAllBytes($tmp, $img)
        $verifyMode = @()
        if ($BootLocal) { $verifyMode += "--local" }
        & $python -I $helper image --image $tmp --boot $Package --family $BootFamily @verifyMode
        if ($LASTEXITCODE -ne 0) { Fail "BOOT $BootFamily FAT12 verification failed" }
        if (Test-Path -LiteralPath $outFull -PathType Leaf) {
            [IO.File]::Replace($tmp, $outFull, [NullString]::Value, $true)
        } else { [IO.File]::Move($tmp, $outFull) }
    } finally {
        if (Test-Path -LiteralPath $tmp) { Remove-Item -LiteralPath $tmp -Force }
    }
} else {
    [System.IO.File]::WriteAllBytes($outFull, $img)
}
$used = ($next - 2) * $bps
Write-Host ("F6 floppy: {0}, {1} files, {2} of {3} bytes used, SHA-256 {4}" -f $outFull, $files.Count, $used, ($clusters * $bps),
    (Get-FileHash -Algorithm SHA256 -LiteralPath $outFull).Hash.ToLowerInvariant())
exit 0
