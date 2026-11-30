# check-pfwsys.ps1 - the check of RDCUPFW.SYS after its link (design record
# 0017, section 3.5), run by scripts\build-pfwsys.ps1:
#
#   check-pfwsys.ps1 <image> [-Root <tree>] [-Qemu]
#
#   - a PE32 image for i386, native subsystem, a driver (no DLL flag);
#   - every import a row of scripts\imports\rdcupfw.sys-x86.allow (the import
#     check, scripts\check-imports.ps1, holds the same in every build), and
#     every row of the image's flavour imported;
#   - no module but ntoskrnl.exe and HAL.dll, and not KeIpiGenericCall, which
#     2000's kernel lacks: the driver looks it up at run time;
#   - the stamp "RDCUPFW.SYS <version>" at src\include\rdcu_version.h's
#     release version;
#   - exactly one flavour marker, RDCUXHCI_FLAVOUR_RELEASE or (-Qemu)
#     RDCUXHCI_FLAVOUR_QEMU;
#   - in the release image no HAL.dll!WRITE_PORT_UCHAR (the qemu image's
#     debug-console writer): its only port writes are the configuration
#     pair's WRITE_PORT_ULONG.
#
# Adapted from xHCI98 3.6.0.0 (https://github.com/yeokm1/xhci98),
# src/pfw/nt/check-pfwsys.ps1; see docs/legal-provenance.md.
#
# Exit 0 when the image passes, 1 otherwise (each reason printed).
param([Parameter(Mandatory = $true)][string]$Image, [string]$Root = "", [switch]$Qemu)
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
if ($Root -eq '') { $Root = Join-Path $here '..\..' }
$repo = (Resolve-Path -LiteralPath $Root).Path
$bad = 0
function Bad([string]$why) { Write-Output "check-pfwsys: $why"; $script:bad++ }

$d = [System.IO.File]::ReadAllBytes($Image)
function U32([int]$o) { return [BitConverter]::ToUInt32($d, $o) }
function U16([int]$o) { return [BitConverter]::ToUInt16($d, $o) }
if ($d.Length -lt 0x40 -or $d[0] -ne 0x4D -or $d[1] -ne 0x5A) { Bad 'not an MZ image'; exit 1 }
$pe = [int](U32 0x3C)
if ($pe -le 0 -or $pe + 0xF8 -gt $d.Length -or (U32 $pe) -ne 0x00004550) { Bad 'not a PE image'; exit 1 }
if ((U16 ($pe + 4)) -ne 0x14C) { Bad 'not an i386 image' }
$chars = U16 ($pe + 0x16)
if (($chars -band 0x2000) -ne 0) { Bad 'the DLL flag is set' }
$opt = $pe + 0x18
if ((U16 $opt) -ne 0x10B) { Bad 'not a PE32 optional header'; exit 1 }
if ((U16 ($opt + 0x44)) -ne 1) { Bad 'the subsystem is not native (1)' }
$nsec = [int](U16 ($pe + 6))
$sect = $opt + [int](U16 ($pe + 0x14))
function RvaToOff([uint32]$rva) {
    for ($i = 0; $i -lt $nsec; $i++) {
        $s = $sect + 40 * $i
        $va = U32 ($s + 12); $vs = U32 ($s + 8); $raw = U32 ($s + 20); $rs = U32 ($s + 16)
        $size = [Math]::Max($vs, $rs)
        if ($rva -ge $va -and $rva -lt $va + $size) { return [int]($raw + ($rva - $va)) }
    }
    return -1
}
function CStr([int]$o) {
    $e = $o; while ($e -lt $d.Length -and $d[$e] -ne 0) { $e++ }
    return [System.Text.Encoding]::ASCII.GetString($d, $o, $e - $o)
}

# The imports.
$imports = @()
$irva = U32 ($opt + 0x68)
if ($irva -ne 0) {
    $io = RvaToOff $irva
    for ($k = 0; ; $k++) {
        $desc = $io + 20 * $k
        $ilt = U32 $desc; $nameRva = U32 ($desc + 12); $iat = U32 ($desc + 16)
        if ($nameRva -eq 0) { break }
        $mod = CStr (RvaToOff $nameRva)
        $t = RvaToOff $(if ($ilt -ne 0) { $ilt } else { $iat })
        for ($j = 0; ; $j++) {
            $v = U32 ($t + 4 * $j)
            if ($v -eq 0) { break }
            if (($v -band 0x80000000) -ne 0) { $imports += "$mod!#$($v -band 0xFFFF)"; continue }
            $imports += "$mod!" + (CStr ((RvaToOff $v) + 2))
        }
    }
}
$allowRel = 'scripts\imports\rdcupfw.sys-x86.allow'
$flavour = if ($Qemu) { 'qemu' } else { 'release' }
$allow = @{}
foreach ($line in [System.IO.File]::ReadAllLines((Join-Path $repo $allowRel))) {
    $l = $line.Trim()
    if ($l -eq '' -or $l.StartsWith('#')) { continue }
    $f = $l -split '\s+'
    if ($f[1] -eq 'all' -or @($f[1] -split ',') -contains $flavour) { $allow[$f[0].ToLowerInvariant()] = $f[0] }
}
foreach ($i in $imports) {
    if (-not $allow.ContainsKey($i.ToLowerInvariant())) { Bad "import $i is not in $allowRel for $flavour" }
    if ($i -notmatch '^(ntoskrnl\.exe|HAL\.dll)!') { Bad "import $i is of neither ntoskrnl.exe nor HAL.dll" }
    if ($i -match '!KeIpiGenericCall$') { Bad "import $i, which 2000's kernel lacks" }
}
$have = @($imports | ForEach-Object { $_.ToLowerInvariant() })
foreach ($k in $allow.Keys) { if ($have -notcontains $k) { Bad "${allowRel}: $($allow[$k]) is not imported" } }
if (-not $Qemu -and ($imports -contains 'HAL.dll!WRITE_PORT_UCHAR')) {
    Bad 'the release image imports HAL.dll!WRITE_PORT_UCHAR (the debug-console writer)'
}
if ($imports.Count -eq 0) { Bad 'no imports read' }

# The stamp and the flavour marker.
$text = [System.Text.Encoding]::ASCII.GetString($d)
. (Join-Path $PSScriptRoot "..\driverver.ps1")
$ver = Get-WindowsVersion $repo
if (-not $text.Contains("RDCUPFW.SYS $ver")) { Bad "no stamp `"RDCUPFW.SYS $ver`"" }
$markers = @([regex]::Matches($text, 'RDCUXHCI_FLAVOUR_[A-Z]+') | ForEach-Object { $_.Value })
$want = if ($Qemu) { 'RDCUXHCI_FLAVOUR_QEMU' } else { 'RDCUXHCI_FLAVOUR_RELEASE' }
if ($markers.Count -ne 1 -or $markers[0] -ne $want) { Bad ("flavour markers [{0}], want exactly {1}" -f ($markers -join ', '), $want) }

if ($bad -ne 0) { exit 1 }
Write-Output ("check-pfwsys: {0} passes ({1} imports, stamp {2}, {3})" -f $Image, $imports.Count, $ver, $want)
exit 0
