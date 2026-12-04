# build-msbv-own.ps1 - the standalone Own build of RDCUMSBV.VXD
# (design record 0085; rdc-usb-function-drivers record 0049, section 13).
# The class checkout supplies the probe and boot support, the storage
# unit core and slot layer, and the link definition. The probe is built
# with RDCUMS_OWN so its Device_Init calls the Own body after the scan.
# This tree supplies the body, its VMM host, adapter, binding and glue.
# The core checkout supplies the polled controllers and enumeration.
# The whole build does not run this standalone builder. BOOT can consume
# the pinned result and its OWN.JSON (record 0002, section 9.8).
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build-msbv-own.ps1
#       [-Msvc <MSVC 6.0 folder>] [-ClassDir <rdc-usb-function-drivers>]
#       [-CoreDir <rdc-usb-core>] [-Out <dir>]
#
# -ClassDir defaults to RDCU_FUNCTION_DIR, and -CoreDir to RDCU_CORE_ROOT,
# then each to the sibling checkout. They use src\wdm\class.commit and
# src\wdm\core.commit. An explicit directory can override its pin for a
# development build. The core contract must be 0.25 or later.
# -Msvc defaults to RDCU_MSVC6, else tools\MSVC600 or tools\msvc6.
# -Out defaults to out\msbv-own. The output checks require an LE VxD with
# no imported modules, module name RDCUMSBV and one export _RDCUMSBV_DDB.
#
# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

[CmdletBinding()]
param(
    [string]$Msvc = "",
    [string]$ClassDir = "",
    [string]$CoreDir = "",
    [string]$Out = ""
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
$Root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot "..")).Path
if (-not $env:RDCU_MSVC6) { foreach ($kitName in @("MSVC600", "msvc6")) { $kitDir = Join-Path $Root "tools\$kitName"; if (Test-Path -LiteralPath (Join-Path $kitDir "VC98\BIN\CL.EXE")) { $env:RDCU_MSVC6 = $kitDir; break } } }
if ($Msvc -eq "") { $Msvc = $env:RDCU_MSVC6 }
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
$explicitClass = $ClassDir -ne ""
$explicitCore = $CoreDir -ne ""
if (-not $ClassDir) { $ClassDir = $env:RDCU_FUNCTION_DIR }
if (-not $ClassDir) { $ClassDir = Join-Path $Root "..\rdc-usb-function-drivers" }
$CoreDir = Resolve-CoreRoot $Root $CoreDir
if ($Out -eq "") { $Out = Join-Path $Root "out\msbv-own" }
$Name = "RDCUMSBV"

function Fail([string]$m) { Write-Host "build-msbv-own.ps1: $m"; exit 1 }

function Check-OwnNameTables([byte[]]$b, [int]$le, [string]$Name) {
    # Match the two bounded LE name tables the boot converter accepts.
    $resident = [BitConverter]::ToUInt32($b, $le + 0x58)
    $entry = [BitConverter]::ToUInt32($b, $le + 0x5c)
    $nonresident = [BitConverter]::ToUInt32($b, $le + 0x88)
    $nonresidentEnd = [long]$nonresident + [BitConverter]::ToUInt32($b, $le + 0x8c)
    if ($resident -lt 0x90 -or $resident -ge $entry -or
        [long]$le + $entry -gt $b.Length -or $nonresidentEnd -gt $b.Length) {
        throw "${Name}.VXD: invalid LE name table bounds"
    }
    $tables = @(
        @{ Start = $le + $resident; End = $le + $entry; Names = @($Name) },
        @{ Start = $nonresident; End = $nonresidentEnd; Names = @("", "_${Name}_DDB") }
    )
    foreach ($table in $tables) {
        $at = $table.Start
        for ($ordinal = 0; $ordinal -lt $table.Names.Count; ++$ordinal) {
            if ($at -ge $table.End) { throw "${Name}.VXD: truncated LE name table" }
            $length = $b[$at]
            $expected = $table.Names[$ordinal]
            if (!$length -or $at + $length + 3 -gt $table.End -or
                [BitConverter]::ToUInt16($b, $at + $length + 1) -ne $ordinal -or
                ($expected -and [Text.Encoding]::ASCII.GetString($b, $at + 1, $length) -cne $expected)) {
                throw "${Name}.VXD: unexpected LE name or ordinal"
            }
            $at += $length + 3
        }
        if ($at -ge $table.End -or $b[$at]) { throw "${Name}.VXD: missing LE name terminator" }
    }
}

function Check-Checkout([string]$Repo, [string]$PinFile, [string]$Option, [bool]$Explicit, [string[]]$Paths) {
    # Read plain strings so ConvertTo-Json sees no file metadata.
    $pin = @([IO.File]::ReadAllLines((Join-Path $Root $PinFile)) | Where-Object { $_ -notmatch '^\s*(#|$)' })
    if ($pin.Count -ne 1 -or $pin[0] -notmatch '^[0-9a-f]{40}$') { Fail "invalid pin in $PinFile" }
    $head = & git -C $Repo rev-parse HEAD
    if ($LASTEXITCODE -ne 0 -or -not $head) { Fail "no Git checkout at $Repo ($Option)" }
    $pinned = $true
    if ($head -ne $pin[0]) {
        & git -C $Repo diff --quiet $pin[0] HEAD -- @Paths
        if ($LASTEXITCODE -ne 0) {
            if (-not $Explicit) { Fail "$Repo is at $head and its inputs differ from $($pin[0]) in $PinFile. Use $Option for a development build." }
            Write-Warning "Using $Option development checkout at $head, overriding $($pin[0]) in $PinFile"
            $pinned = $false
        }
    }
    $dirty = @(& git --no-optional-locks -C $Repo status --porcelain -- @Paths)
    if ($LASTEXITCODE -ne 0) { Fail "could not check the sources at $Repo" }
    if ($dirty.Count -gt 0) { Write-Warning "Building with $($dirty.Count) changed source file(s) at $Repo" }
    if ($pinned -and $dirty.Count -eq 0) { return $pin[0] }
    return ""
}

if (-not $Msvc) { Fail "no MSVC 6.0: -Msvc or RDCU_MSVC6" }
foreach ($f in @("$Msvc\VC98\BIN\CL.EXE", "$Msvc\VC98\BIN\LINK.EXE", "$Msvc\VC98\BIN\DUMPBIN.EXE", "$Msvc\Common\MSDev98\Bin\MSPDB60.DLL")) {
    if (-not (Test-Path -LiteralPath $f)) { Fail "missing $f" }
}
$hostHeader = Join-Path $CoreDir "src\include\rdcuhost.h"
if (-not (Test-Path -LiteralPath $hostHeader -PathType Leaf)) { Fail "no rdc-usb-core at $CoreDir (-CoreDir)" }
$contract = Get-Content -LiteralPath $hostHeader -Raw
$major = [regex]::Match($contract, '(?m)^#define\s+RDCU_CONTRACT_MAJOR\s+(\d+)')
$minor = [regex]::Match($contract, '(?m)^#define\s+RDCU_CONTRACT_MINOR\s+(\d+)')
if (-not $major.Success -or -not $minor.Success) { Fail "no core contract version at $CoreDir (-CoreDir)" }
if ([int]$major.Groups[1].Value -eq 0 -and [int]$minor.Groups[1].Value -lt 25) {
    Fail "core contract 0.$($minor.Groups[1].Value) at $CoreDir is too old. Use -CoreDir with contract 0.25 or later."
}
if (-not (Test-Path -LiteralPath (Join-Path $ClassDir "src\basic\storage\rdcumsbv.c") -PathType Leaf)) {
    Fail "no RDCUMSBV probe source at $ClassDir (-ClassDir)"
}
$Msvc = (Resolve-Path -LiteralPath $Msvc).Path
$ClassDir = (Resolve-Path -LiteralPath $ClassDir).Path
$CoreDir = (Resolve-Path -LiteralPath $CoreDir).Path
$classPaths = @("src/basic/storage", "src/common", "src/include")
$corePaths = @("src/include", "src/common", "src/uhci", "src/ohci", "src/ehci", "src/xhci")
$classPin = Check-Checkout $ClassDir "src\wdm\class.commit" "-ClassDir" $explicitClass $classPaths
$corePin = Check-Checkout $CoreDir "src\wdm\core.commit" "-CoreDir" $explicitCore $corePaths
$Own = Join-Path $Root "src\vxd\msbv"
$Adapt = Join-Path $Own "adapt"
$Storage = Join-Path $ClassDir "src\basic\storage"
$Common = Join-Path $ClassDir "src\common"
$Inc = Join-Path $ClassDir "src\include"
$CoreInc = Join-Path $CoreDir "src\include"
$CoreCommon = Join-Path $CoreDir "src\common"
$Dir = Join-Path $Out "x86"
New-Item -ItemType Directory -Force -Path $Dir | Out-Null
$Dir = (Resolve-Path -LiteralPath $Dir).Path
Get-ChildItem -LiteralPath $Dir -File | Remove-Item -Force
$script:log = Join-Path $Dir "build.log"
[System.IO.File]::WriteAllText($script:log, "")
$old = @{}
foreach ($k in @("PATH", "INCLUDE", "LIB", "LIBPATH", "CL", "_CL_", "LINK", "_LINK_")) { $old[$k] = [Environment]::GetEnvironmentVariable($k) }

function Run([string]$Exe, [string[]]$Arguments) {
    [System.IO.File]::AppendAllText($script:log, "$Exe " + ($Arguments -join " ") + "`r`n")
    $e = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    $text = @(& $Exe @Arguments 2>&1 | ForEach-Object { "$_" })
    $code = $LASTEXITCODE
    $ErrorActionPreference = $e
    [System.IO.File]::AppendAllText($script:log, ($text -join "`r`n") + "`r`n")
    if ($code -ne 0) {
        $text | Select-Object -First 30 | ForEach-Object { Write-Host "   $_" }
        throw "$Exe exited $code (see $script:log)"
    }
    return $text
}

$vxd = Join-Path $Dir "$Name.VXD"
try {
    foreach ($k in @("INCLUDE", "LIB", "LIBPATH", "CL", "_CL_", "LINK", "_LINK_")) { [Environment]::SetEnvironmentVariable($k, $null) }
    $vc = "$Msvc\VC98\BIN"
    $env:PATH = "$vc;$Msvc\Common\MSDev98\Bin;$($old['PATH'])"
    # the probe's own files keep their flags; the cores' flags match the WDM
    # front ends' (rdc-usb-core builds with /W3 /WX on MSVC 6.0).
    $cfp = @("/nologo", "/c", "/W4", "/WX", "/Gz", "/Gs", "/GF", "/Zp8", "/Zl", "/Oxs", "/I$Storage", "/I$Own")
    $cf = @("/nologo", "/c", "/W3", "/WX", "/Gz", "/Gs", "/GF", "/Zp8", "/Zl", "/Oxs",
            "/I$Msvc\VC98\INCLUDE", "/DRDCU_ON_CONTRACT", "/I$Storage", "/I$Own", "/I$Adapt", "/I$Common", "/I$Inc", "/I$CoreInc", "/I$CoreCommon")
    # Inspect the actual preprocessed ownership scan, with the build's flags.
    $pp = Join-Path $Dir "scan-own.i"
    $ppText = Run "$vc\CL.EXE" ($cfp + @("/DRDCUMS_OWN", "/EP", "$Storage\rdcumsbv.c"))
    [IO.File]::WriteAllText($pp, ($ppText -join "`r`n"), [Text.Encoding]::ASCII)
    $scanText = [IO.File]::ReadAllText($pp)
    $scanStart = $scanText.IndexOf("static void BvScanDrive(")
    $scanEnd = $scanText.IndexOf("static void BvScanDos(", $scanStart)
    if ($scanStart -lt 0 -or $scanEnd -le $scanStart) { Fail "ownership scan missing" }
    $scanText = $scanText.Substring($scanStart, $scanEnd - $scanStart)
    if ($scanText -match '0x4200|0x0201|Sector0Ok|RdcuMsBpCrc32') {
        Fail "ownership scan contains a sector read"
    }
    Write-Host "ownership scan: no BIOS sector reads"
    $objs = @()
    foreach ($s in @("$Storage\rdcumsbv.c", "$Storage\rdcumsbp.c", "$Own\rdcumsbq.c", "$Storage\rdcumsbi.c", "$Storage\rdcumsbs.c")) {
        $o = "$Dir\" + [System.IO.Path]::GetFileNameWithoutExtension($s) + ".obj"
        [void](Run "$vc\CL.EXE" ($cfp + @("/DRDCUMS_OWN", "/Fo$o", $s)))
        $objs += $o
    }
    foreach ($s in @("$Own\rdcumsbh.c", "$Own\rdcumsbo.c", "$Storage\rdcumsbm.c", "$Storage\rdcumsip.c")) {
        $o = "$Dir\" + [System.IO.Path]::GetFileNameWithoutExtension($s) + ".obj"
        [void](Run "$vc\CL.EXE" ($cf + @("/Fo$o", $s)))
        $objs += $o
    }
    foreach ($s in @("$Adapt\rdcuclad.c", "$Adapt\rdcuclch.c", "$Adapt\rdcuclcb.c",
                     "$Common\rdcuclut.c", "$Common\rdcuclsx.c", "$Common\rdcuscmd.c",
                     "$Storage\rdcumsco.c", "$Storage\rdcumscw.c", "$Storage\rdcumssl.c",
                     "$Adapt\rdcumssg.c", "$Storage\rdcumssv.c")) {
        $o = "$Dir\" + [System.IO.Path]::GetFileNameWithoutExtension($s) + ".obj"
        [void](Run "$vc\CL.EXE" ($cf + @("/Fo$o", $s)))
        $objs += $o
    }
    # rdc-usb-core: the common enumeration and the four controller cores
    foreach ($s in @(Get-ChildItem (Join-Path $CoreCommon "*.c") | Sort-Object Name | ForEach-Object { $_.FullName })) {
        $o = "$Dir\core-" + [System.IO.Path]::GetFileNameWithoutExtension($s) + ".obj"
        [void](Run "$vc\CL.EXE" ($cf + @("/Fo$o", $s)))
        $objs += $o
    }
    foreach ($s in @("$CoreDir\src\uhci\hcuhci.c", "$CoreDir\src\ohci\hcohci.c", "$CoreDir\src\ehci\hcehci.c")) {
        $o = "$Dir\core-" + [System.IO.Path]::GetFileNameWithoutExtension($s) + ".obj"
        [void](Run "$vc\CL.EXE" ($cf + @("/Fo$o", $s)))
        $objs += $o
    }
    foreach ($s in @(Get-ChildItem (Join-Path $CoreDir "src\xhci\*.c") | Sort-Object Name | ForEach-Object { $_.FullName })) {
        $o = "$Dir\core-" + [System.IO.Path]::GetFileNameWithoutExtension($s) + ".obj"
        [void](Run "$vc\CL.EXE" ($cf + @("/Fo$o", $s)))
        $objs += $o
    }
    $rsp = Join-Path $Dir "link.rsp"
    $linkArgs = @("/nologo", "/VXD", "/NODEFAULTLIB", "/SECTION:LDATA_vxdpn,ERW", "/SECTION:LCONST_vxdpn,ER", "/DEF:$Storage\rdcumsbv.def",
        "/MAP:$Dir\$Name.map", "/OUT:$vxd") + $objs
    [IO.File]::WriteAllText($rsp, (($linkArgs | ForEach-Object { '"' + $_ + '"' }) -join "`r`n") + "`r`n", [Text.Encoding]::ASCII)
    # No linker diagnostic is allowed (record 0223): the definition file's
    # three classes and the two /SECTION flags leave nothing to suppress.
    $linkText = Run "$vc\LINK.EXE" @("@$rsp")
    $linkWarn = @($linkText | Where-Object { $_ -match '(?i)\b(LNK\d+|warning)\b' })
    if ($linkWarn.Count -gt 0) {
        $linkWarn | Select-Object -First 10 | ForEach-Object { Write-Host "   $_" }
        throw "LINK.EXE printed a diagnostic (see $script:log)"
    }
    foreach ($x in @("$Name.lib", "$Name.exp")) { if (Test-Path -LiteralPath "$Dir\$x") { Remove-Item -LiteralPath "$Dir\$x" -Force } }
    $head = (Run "$vc\LINK.EXE" @("/dump", "/headers", $vxd)) -join "`n"
    if ($head -notmatch "(?m)^File Type: VXD") { throw "${Name}.VXD: not a VxD" }
    $b = [System.IO.File]::ReadAllBytes($vxd)
    $le = [BitConverter]::ToInt32($b, 0x3C)
    if ([System.Text.Encoding]::ASCII.GetString($b, $le, 2) -ne "LE") { throw "${Name}.VXD: no LE header" }
    if ([BitConverter]::ToInt32($b, $le + 0x74) -ne 0) { throw "${Name}.VXD: imports a module" }
    # LE object virtual sizes, rounded to VMM pages. All image sections
    # are PRELOAD NONDISCARDABLE; runtime heap/DMA is additional.
    $objectAt = $le + [BitConverter]::ToInt32($b, $le + 0x40)
    $objectCount = [BitConverter]::ToInt32($b, $le + 0x44)
    if ($objectCount -lt 1 -or $objectCount -gt 16 -or $objectAt + 24 * $objectCount -gt $b.Length) {
        throw "${Name}.VXD: invalid LE object table"
    }
    [long]$locked = 0
    [long]$virtual = 0
    for ($oi = 0; $oi -lt $objectCount; $oi++) {
        $size = [BitConverter]::ToUInt32($b, $objectAt + 24 * $oi)
        $virtual += $size
        $locked += ([long][Math]::Ceiling($size / 4096.0)) * 4096
    }
    # The class pin's definition file gives three LE objects: LCODE, LDATA
    # and LCONST, flags 2045h, 2047h and 2045h (record 0223).
    if ($objectCount -ne 3) { throw "${Name}.VXD: $objectCount LE objects, expected 3" }
    $wantFlags = @(0x2045, 0x2047, 0x2045)
    for ($oi = 0; $oi -lt 3; $oi++) {
        $flags = [BitConverter]::ToUInt32($b, $objectAt + 24 * $oi + 8)
        if ($flags -ne $wantFlags[$oi]) {
            throw ("${Name}.VXD: LE object {0} flags {1:X4}h, expected {2:X4}h" -f ($oi + 1), $flags, $wantFlags[$oi])
        }
    }
    Check-OwnNameTables $b $le $Name
} catch {
    Write-Host "build-msbv-own.ps1: $($_.Exception.Message)"
    exit 1
} finally {
    foreach ($k in $old.Keys) { [Environment]::SetEnvironmentVariable($k, $old[$k]) }
}
$sha = (Get-FileHash -Algorithm SHA256 -LiteralPath $vxd).Hash.ToLowerInvariant()
if ($classPin -and $corePin -and
    $classPin -eq (Check-Checkout $ClassDir "src\wdm\class.commit" "-ClassDir" $explicitClass $classPaths) -and
    $corePin -eq (Check-Checkout $CoreDir "src\wdm\core.commit" "-CoreDir" $explicitCore $corePaths)) {
    $manifest = [ordered]@{ format = "RDCU-OWN-1"; core = $corePin; class = $classPin; sha256 = $sha }
    [IO.File]::WriteAllText((Join-Path $Dir "OWN.JSON"), (($manifest | ConvertTo-Json -Compress) + "`r`n"), [Text.Encoding]::ASCII)
}
Write-Host ("  x86\{0}.VXD {1} bytes, SHA-256 {2}" -f $Name, (Get-Item -LiteralPath $vxd).Length, $sha)
Write-Host "  locked image: $locked bytes ($virtual virtual bytes); runtime heap and DMA additional"
exit 0
