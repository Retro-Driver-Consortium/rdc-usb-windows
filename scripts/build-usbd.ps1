# build-usbd.ps1 - the build of src\wdm\usbd: rdcuusbd.sys, this project's
# usbd.sys for Windows NT 3.1 to 4.0 and Windows 95 without the OSR 2.1 USB
# supplement (design record 0024; roadmap task 25.3, question 498).
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build-usbd.ps1
#       [-Root <tree>] [-Src <folder>] [-Out <folder>] [-Msvc <dir>]
#       [-Ddk <dir>] [-W2kDdk <dir>] [-W98Ddk <dir>] [-Wdk <dir>]
#
# The image, out\usbd\x86\rdcuusbd.sys: MSVC 6.0 and the NT 4.0 DDK, as
# the retired NT shim was (that kit has no USB header; rdcu_usbd.h stands in),
# linked at 0x200 alignment and marked 3.10, since NT 3.1 refuses the kit's
# defaults. One flavour: nothing in it differs by flavour, and it lies outside
# a flavour's folder, so every run of the import check reads it.
#
# Checks, each stopping the build:
#   - rdcu_usbd.h against the USB headers of the Windows 98 SE DDK, the
#     Windows 2000 DDK and WDK 7.1 (rdcu_usbd_kit.c, compiled and thrown
#     away), and against the 2000 DDK's in its OSR 2.1 form (OSR21_COMPAT,
#     usbdi.h of that kit spells it in a comment only, so it is defined here);
#   - the image: section and file alignment, subsystem and its version,
#     relocations, no section both writable and not the discardable ones the
#     linker makes, the export directory's name, exactly the sixteen names of
#     the record's sections 3.1 and 3.4, each export's address the routine's (from the
#     map), and its argument bytes those of each kit's x86 usbd.lib;
#   - the version resource: file version's major number 0 (question 685), and
#     the three strings the installer is to know the file by.
# The imports are check-imports.ps1's (scripts\imports\rdcuusbd.sys-x86.allow).
#
# -Src and -Out build another copy of the folder elsewhere, for the mutation
# run (tests\usbd\mutants.py).
#
# Kits: -Msvc, else RDCU_MSVC6, else tools\MSVC600; -Ddk, else RDCU_NT4DDK,
# else tools\nt4ddk; -W2kDdk, else RDCU_W2KDDK, else tools\ntddk; -W98Ddk,
# else RDCU_W98DDK, else tools\win98ddk-extracted; -Wdk, else RDCU_WDK71, else
# tools\WinDDK71. A missing kit fails the build.
#
# Exit 0 when the image linked and every check passed; 1 otherwise.

[CmdletBinding()]
param(
    [string]$Root = "",
    [string]$Src = "",
    [string]$Out = "",
    [string]$Msvc = "",
    [string]$Ddk = "",
    [string]$W2kDdk = "",
    [string]$W98Ddk = "",
    [string]$Wdk = ""
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path
if ($Src -eq "") { $Src = Join-Path $Root "src\wdm\usbd" }
if ($Out -eq "") { $Out = Join-Path $Root "out\usbd" }
if ($Msvc -eq "") { $Msvc = if ($env:RDCU_MSVC6) { $env:RDCU_MSVC6 } else { Join-Path $Root "tools\MSVC600" } }
if ($Ddk -eq "") { $Ddk = if ($env:RDCU_NT4DDK) { $env:RDCU_NT4DDK } else { Join-Path $Root "tools\nt4ddk" } }
if ($W2kDdk -eq "") { $W2kDdk = if ($env:RDCU_W2KDDK) { $env:RDCU_W2KDDK } else { Join-Path $Root "tools\ntddk" } }
if ($W98Ddk -eq "") { $W98Ddk = if ($env:RDCU_W98DDK) { $env:RDCU_W98DDK } else { Join-Path $Root "tools\win98ddk-extracted" } }
if ($Wdk -eq "") { $Wdk = if ($env:RDCU_WDK71) { $env:RDCU_WDK71 } else { Join-Path $Root "tools\WinDDK71" } }

$w98 = Join-Path $W98Ddk "all"
$w98Lib = Join-Path $w98 "LIBS_DDK\LIB_I386_FREE_USBD.LIB"
$need = @(
    @((Join-Path $Msvc "VC98\BIN\CL.EXE"), "MSVC 6.0 (-Msvc or RDCU_MSVC6)"),
    @((Join-Path $Ddk "lib\i386\free\ntoskrnl.lib"), "the NT 4.0 DDK (-Ddk or RDCU_NT4DDK)"),
    @((Join-Path $W2kDdk "libfre\i386\usbd.lib"), "the Windows 2000 DDK (-W2kDdk or RDCU_W2KDDK)"),
    @($w98Lib, "the Windows 98 SE DDK, extracted (-W98Ddk or RDCU_W98DDK)"),
    @((Join-Path $Wdk "lib\wxp\i386\usbd.lib"), "WDK 7.1 (-Wdk or RDCU_WDK71)")
)
foreach ($n in $need) { if (-not (Test-Path -LiteralPath $n[0])) { Write-Err "no $($n[0]): $($n[1])"; exit 1 } }
$Msvc = (Resolve-Path -LiteralPath $Msvc).Path
$Ddk = (Resolve-Path -LiteralPath $Ddk).Path
$W2kDdk = (Resolve-Path -LiteralPath $W2kDdk).Path
$Wdk = (Resolve-Path -LiteralPath $Wdk).Path
$Src = (Resolve-Path -LiteralPath $Src).Path

$dest = Join-Path $Out "x86"
$image = Join-Path $dest "rdcuusbd.sys"
if (-not (Start-BuildOutput $dest "rdcuusbd" @("rdcuusbd.sys"))) { exit 1 }

$failed = 0
function Fail { param([string]$Why) Write-Err $Why; $script:failed = 1 }

$stage = Join-Path $Out "stage"
if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
[void](New-Item -ItemType Directory -Path $stage -Force)
$stage = (Resolve-Path -LiteralPath $stage).Path
foreach ($f in Get-ChildItem -LiteralPath $Src -File) {
    if ($f.Extension -in @(".c", ".h", ".rc", ".def")) { Copy-Item -LiteralPath $f.FullName -Destination $stage }
}
Copy-Item -LiteralPath (Join-Path $Root "src\include\rdcu_version.h") -Destination $stage

. (Join-Path $PSScriptRoot "release-command.ps1")

function Invoke-Stage {
    # Command lines run one after another in the stage with MSVC 6.0's tools
    # and nothing inherited; $true when every one succeeded.
    param([string]$Name, [string[]]$Commands)
    $lines = @(
        "@echo off",
        "set ""PATH=$Msvc\VC98\BIN;$Msvc\Common\MSDev98\Bin;%SystemRoot%\system32""",
        "set ""INCLUDE=""", "set ""LIB=""", "set ""CL=""", "set ""_CL_=""", "set ""LINK=""",
        "cd /d ""$stage""")
    $level = if ($Name -eq "kit2000osr21") { 2 } else { 3 }
    foreach ($c in $Commands) {
        $lines += @(Get-ReleaseCommandCheck ($lines.Count + 2) $level)
        $lines += "$c >> $Name.log 2>&1 || exit /b 1"
    }
    $cmdFile = Join-Path $stage "$Name.cmd"
    [System.IO.File]::WriteAllText($cmdFile, (($lines -join "`r`n") + "`r`n"), [System.Text.Encoding]::ASCII)
    if ($env:RDCU_RELEASE_BUILD -eq "1") { & cmd /c "`"$cmdFile`"" | Out-Host }
    else { & cmd /c "`"$cmdFile`"" | Out-Null }
    if ($LASTEXITCODE -eq 0) { return $true }
    $log = Join-Path $stage "$Name.log"
    if (Test-Path -LiteralPath $log) { Get-Content -LiteralPath $log | Select-Object -First 15 | ForEach-Object { Write-Host $_ } }
    return $false
}

function Test-HeaderLog([string]$Name) {
    & (Join-Path $PSScriptRoot "check-build-warnings.ps1") -Log (Join-Path $stage "$Name.log")
    if ($LASTEXITCODE -ne 0) { Fail "rdcu_usbd.h ${Name}: the build must be warning-free (above)"; return $false }
    return $true
}

# ---- rdcu_usbd.h against each kit ------------------------------------------

Write-Step "src\wdm\usbd: rdcu_usbd.h against the kits' USB headers"
$k98 = Join-Path $stage "kit98"
[void](New-Item -ItemType Directory -Path $k98)
foreach ($n in @("USB100.H", "USBDI.H", "USBDLIB.H", "USBIOCTL.H")) {
    Copy-Item -LiteralPath (Join-Path $w98 "INCS_DDK\INC_WIN98_$n") -Destination (Join-Path $k98 $n.ToLowerInvariant())
}
$base = "cl -nologo -c -Gz -Zp8 -D_X86_=1 -DWIN32_LEAN_AND_MEAN"
$vc = """-I$Msvc\VC98\INCLUDE"""
# USBD_DEFAULT_MAXIMUM_TRANSFER_SIZE is PAGE_SIZE in the 98 and 2000 kits alone
# (WDK 7.1 gives another value), so it is asserted there.
$kits = @(
    @("kit98", "$base -W3 -DRU_KIT_HAS_MAX_TRANSFER ""-I$k98"" $vc"),
    @("kit2000", "$base -W3 -DRU_KIT_HAS_MAX_TRANSFER ""-I$W2kDdk\inc"" ""-I$W2kDdk\inc\ddk\wdm"" $vc"),
    @("kit2000osr21", "$base -W2 -DOSR21_COMPAT ""-I$W2kDdk\inc"" ""-I$W2kDdk\inc\ddk\wdm"" $vc")
)
foreach ($k in $kits) {
    if (-not (Invoke-Stage $k[0] @("$($k[1]) -Fo$($k[0]).obj rdcu_usbd_kit.c"))) {
        Fail "rdcu_usbd.h against $($k[0])'s headers: does not compile"
    } elseif (Test-HeaderLog $k[0]) {
        Write-Ok "rdcu_usbd.h is as $($k[0])'s headers, 0 warnings"
    }
}
# WDK 7.1's headers need its own compiler; both of its targets.
foreach ($t in @(@("kit71x86", "$Wdk\bin\x86\x86", "-D_X86_=1"), @("kit71amd64", "$Wdk\bin\x86\amd64", "-D_AMD64_=1"))) {
    $lines = @(
        "@echo off", "set ""PATH=$($t[1]);$Wdk\bin\x86;%SystemRoot%\system32""", "set ""INCLUDE=""", "set ""LIB=""", "set ""CL=""",
        "cd /d ""$stage""")
    $lines += @(Get-ReleaseCommandCheck ($lines.Count + 2))
    $lines += @(
        "cl -nologo -c -W3 -Zp8 $($t[2]) -D_WIN32_WINNT=0x0601 -DNTDDI_VERSION=0x06010000 -DWIN32_LEAN_AND_MEAN ""-I$Wdk\inc\api"" ""-I$Wdk\inc\ddk"" ""-I$Wdk\inc\crt"" -Fo$($t[0]).obj rdcu_usbd_kit.c > $($t[0]).log 2>&1")
    $cmdFile = Join-Path $stage "$($t[0]).cmd"
    [System.IO.File]::WriteAllText($cmdFile, (($lines -join "`r`n") + "`r`n"), [System.Text.Encoding]::ASCII)
    if ($env:RDCU_RELEASE_BUILD -eq "1") { & cmd /c "`"$cmdFile`"" | Out-Host }
    else { & cmd /c "`"$cmdFile`"" | Out-Null }
    if ($LASTEXITCODE -eq 0) {
        if (Test-HeaderLog $t[0]) { Write-Ok "rdcu_usbd.h is as WDK 7.1's headers ($($t[0])), 0 warnings" }
    } else {
        Get-Content -LiteralPath (Join-Path $stage "$($t[0]).log") | Select-Object -First 15 | ForEach-Object { Write-Host $_ }
        Fail "rdcu_usbd.h against WDK 7.1's headers ($($t[0])): does not compile"
    }
}

if ($failed) { exit 1 }

# ---- the image ---------------------------------------------------------------

function Clear-StagedImages {
    foreach ($name in @("usbd.sys", "rdcuusbd.sys")) {
        $path = Join-Path $stage $name
        if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path -Force }
    }
}

Write-Step "src\wdm\usbd: rdcuusbd.sys, x86"
$cl = "cl -nologo -c -W3 -WX -Gz -Gy -Zp8 -O1 -Gs99999 -GX- -Zl -D_X86_=1 -Di386=1 -DSTD_CALL -DCONDITION_HANDLING=1 -DNT_UP=1 -DNT_INST=0 -DWIN32=100 -D_NT1X_=100 -DWINNT=1 -D_WIN32_WINNT=0x0400 -D_IDWBUILD ""-I$Ddk\inc"" ""-I$Msvc\VC98\INCLUDE"""
# lib reads the .def alone: given the object it takes the decorated and the
# undecorated name of one routine for one export.
# The staged link name matches the export file. Publication uses rdcuusbd.sys.
# The Windows 2000 DDK's ntoskrnl.lib, after the NT 4.0 DDK's, gives the one
# name that kit lacks, IoOpenDeviceRegistryKey, which rdc-winwdm's hosts
# answer (design record 0024, section 6); the import list holds the rest.
$built = Invoke-Stage "image" @(
    "$cl -Fordcu_usbd.obj rdcu_usbd.c",
    "$cl -Fordcu_usbd_drv.obj rdcu_usbd_drv.c",
    "rc -l 409 ""-i$Msvc\VC98\INCLUDE"" -fordcu_usbd.res rdcu_usbd.rc",
    "lib -nologo -machine:ix86 -def:rdcu_usbd.def -out:rdcu_usbd.lib",
    "link -nologo -machine:ix86 -driver -nodefaultlib -release -incremental:no -opt:ref -align:0x200 -subsystem:native,3.10 -osversion:4.00 -base:0x10000 -entry:DriverEntry@8 -map:rdcu_usbd.map -out:usbd.sys rdcu_usbd.exp rdcu_usbd.obj rdcu_usbd_drv.obj rdcu_usbd.res ""$Ddk\lib\i386\free\ntoskrnl.lib"" ""$W2kDdk\libfre\i386\ntoskrnl.lib"""
)
$made = Join-Path $stage "usbd.sys"
if (-not $built -or -not (Test-Path -LiteralPath $made)) {
    Clear-StagedImages
    Fail "rdcuusbd.sys: the build failed (see $stage)"
    exit 1
}

& (Join-Path $PSScriptRoot "check-build-warnings.ps1") -Log (Join-Path $stage "image.log") -IncludeLinker
if ($LASTEXITCODE -ne 0) {
    Clear-StagedImages
    Fail "rdcuusbd.sys: the build must be warning-free (above)"
    exit 1
}

# ---- the checks of the image ---------------------------------------------------

$b = [System.IO.File]::ReadAllBytes($made)
function U16 { param([int]$o) return [BitConverter]::ToUInt16($b, $o) }
function U32 { param([int]$o) return [int64][BitConverter]::ToUInt32($b, $o) }
$pe = [int](U32 0x3C)
$opt = $pe + 24
if ((U32 $pe) -ne 0x4550 -or (U16 ($pe + 4)) -ne 0x14C -or (U16 $opt) -ne 0x10B) { Fail "not an x86 PE image" }
$nsec = U16 ($pe + 6)
$sect = $opt + (U16 ($pe + 20))
function Off {
    # The file offset of an RVA; -1 when no section holds it.
    param([int64]$Rva)
    for ($i = 0; $i -lt $nsec; $i++) {
        $s = $sect + 40 * $i
        $va = U32 ($s + 12)
        if ($Rva -ge $va -and $Rva -lt $va + (U32 ($s + 16))) { return [int]($Rva - $va + (U32 ($s + 20))) }
    }
    return -1
}
function Str { param([int]$o) $e = $o; while ($b[$e] -ne 0) { $e++ }; return [System.Text.Encoding]::ASCII.GetString($b, $o, $e - $o) }
function Want { param([string]$What, $Got, $Value) if ($Got -ne $Value) { Fail "rdcuusbd.sys: $What is $Got, not $Value" } }

Want "the section alignment" (U32 ($opt + 32)) 0x200
Want "the file alignment" (U32 ($opt + 36)) 0x200
Want "the subsystem" (U16 ($opt + 68)) 1
Want "the subsystem's major version" (U16 ($opt + 48)) 3
Want "the subsystem's minor version" (U16 ($opt + 50)) 10
Want "the image base" (U32 ($opt + 28)) 0x10000
if (((U16 ($pe + 22)) -band 1) -ne 0) { Fail "rdcuusbd.sys: its relocations are stripped" }
if (((U16 ($pe + 22)) -band 0x2000) -ne 0) { Fail "rdcuusbd.sys: it is marked a DLL, which no driver of the kit's is" }
if ((U32 ($opt + 96 + 40)) -eq 0 -or (U32 ($opt + 96 + 44)) -le 8) { Fail "rdcuusbd.sys: no base relocations" }
for ($i = 0; $i -lt $nsec; $i++) {
    $s = $sect + 40 * $i
    $name = [System.Text.Encoding]::ASCII.GetString($b, $s, 8).TrimEnd([char]0)
    $ch = U32 ($s + 36)
    if ($name -notin @(".text", ".rdata", ".edata", "INIT", ".rsrc", ".reloc", "PAGE")) { Fail "rdcuusbd.sys: section $name is not one expected (the image has no writable data)" }
    if ($name -eq "PAGE") { Fail "rdcuusbd.sys: a paged section" }
    if ($name -in @(".text", ".rdata", ".edata") -and ($ch -band 0x80000000L) -ne 0) { Fail "rdcuusbd.sys: section $name is writable" }
}

# the map's public symbols: name to RVA
$sym = @{}
foreach ($l in [System.IO.File]::ReadAllLines((Join-Path $stage "rdcu_usbd.map"))) {
    if ($l -match "^\s+[0-9a-fA-F]{4}:[0-9a-fA-F]{8}\s+(\S+)\s+([0-9a-fA-F]{8})\s") { $sym[$Matches[1]] = [Convert]::ToInt64($Matches[2], 16) - 0x10000 }
}
# The record's section 3.1: the routines, their argument bytes, and whether
# the decorated name is exported too.
$routines = @(
    @("USBD_CalculateUsbBandwidth", 12, $false), @("USBD_CreateConfigurationRequest", 8, $false),
    @("USBD_CreateConfigurationRequestEx", 8, $true), @("USBD_Debug_LogEntry", 16, $false),
    @("USBD_GetInterfaceLength", 8, $false), @("USBD_GetUSBDIVersion", 4, $false),
    @("USBD_ParseConfigurationDescriptor", 12, $false), @("USBD_ParseConfigurationDescriptorEx", 28, $true),
    @("USBD_ParseDescriptors", 16, $true),
    @("USBD_QueryBusTime", 8, $false), @("USBD_GetRegistryKeyValue", 20, $false),
    @("USBD_GetPdoRegistryParameter", 20, $false), @("USBD_ValidateConfigurationDescriptor", 20, $false))
$want = @{}
foreach ($r in $routines) {
    $d = "_$($r[0])@$($r[1])"
    if (-not $sym.ContainsKey($d)) { Fail "rdcuusbd.sys: the map has no $d"; continue }
    $want[$r[0]] = $sym[$d]
    if ($r[2]) { $want[$d] = $sym[$d] }
}
$ed = Off (U32 ($opt + 96))
$got = @{}
if ($ed -lt 0) { Fail "rdcuusbd.sys: no export directory" }
else {
    Want "the export directory's name" (Str (Off (U32 ($ed + 12)))) "USBD.SYS"
    $nn = [int](U32 ($ed + 24))
    $af = Off (U32 ($ed + 28)); $an = Off (U32 ($ed + 32)); $ao = Off (U32 ($ed + 36))
    for ($i = 0; $i -lt $nn; $i++) {
        $got[(Str (Off (U32 ($an + 4 * $i))))] = U32 ($af + 4 * (U16 ($ao + 2 * $i)))
    }
    if ((U32 ($ed + 20)) -ne $nn) { Fail "rdcuusbd.sys: an export without a name" }
}
foreach ($n in @($want.Keys | Sort-Object)) {
    if (-not ($got.Keys -ccontains $n)) { Fail "rdcuusbd.sys: $n is not exported" }
    elseif ($got[$n] -ne $want[$n]) { Fail "rdcuusbd.sys: $n is exported at another routine's address" }
}
foreach ($n in @($got.Keys | Sort-Object)) { if (-not ($want.Keys -ccontains $n)) { Fail "rdcuusbd.sys: $n is exported and is not one of the record's names" } }

# Each routine's argument bytes in each kit's x86 library, by the symbol a
# client links: __imp__NAME@N, and no other N. USBD_Debug_LogEntry is in no
# library after XP's; a library that lacks a routine is passed over for it,
# and each routine must be in one at least.
$libs = @($w98Lib, (Join-Path $W2kDdk "libfre\i386\usbd.lib"), (Join-Path $Wdk "lib\wxp\i386\usbd.lib"), (Join-Path $Wdk "lib\win7\i386\usbd.lib"))
$text = @()
foreach ($l in $libs) { $text += [System.Text.Encoding]::GetEncoding(28591).GetString([System.IO.File]::ReadAllBytes($l)) }
foreach ($r in $routines) {
    $seen = 0
    for ($i = 0; $i -lt $libs.Count; $i++) {
        foreach ($m in [regex]::Matches($text[$i], "__imp__$($r[0])@(\d+)")) {
            $seen++
            if ([int]$m.Groups[1].Value -ne $r[1]) { Fail "$($libs[$i]): $($r[0]) takes $($m.Groups[1].Value) argument bytes, not $($r[1])" }
        }
    }
    if ($seen -eq 0) { Fail "no kit's library has $($r[0])" }
}

# the version resource
$vi = [System.Diagnostics.FileVersionInfo]::GetVersionInfo($made)
Want "the file version's major number" $vi.FileMajorPart 0
Want "CompanyName" $vi.CompanyName "Retro Driver Consortium"
Want "InternalName" $vi.InternalName "rdcuusbd"
Want "OriginalFilename" $vi.OriginalFilename "usbd.sys"

Clear-StagedImages
if ($failed) { exit 1 }
[System.IO.File]::WriteAllBytes($image, $b)
if (-not (Complete-BuildOutput $dest "rdcuusbd")) { exit 1 }
Write-Ok "rdcuusbd.sys: $image, $($b.Length) bytes, $($got.Count) names exported, 0 warnings"
exit 0
