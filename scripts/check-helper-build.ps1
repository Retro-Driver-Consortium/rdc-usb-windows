# check-helper-build.ps1 - holds a build of rdcuhlpr.sys, the x86 helper
# (src/wdm/hlpr/README.md), to the toolchain it is built with: WDK 7.1's
# WXP environment, its libraries, subsystem 5.00.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\check-helper-build.ps1
#       -Log <build log> -Image <rdcuhlpr.sys>
#
# Why: WDK 7.1 has no Windows 2000 build environment, and for a target it
# does not know its makefile.new prints that the value is unknown and builds
# for the latest target instead of stopping, so a mistaken environment would
# build for Windows 7 without a word; and no field of the image's header
# shows it, because SUBSYSTEM_VERSION=5.00 in src\wdm\hlpr\sources sets the
# subsystem whatever the target. So two things are read, each refused on its
# own:
#
#   - The build log: the kit's own line "BUILDMSG: _NT_TARGET_VERSION SET TO
#     WINXP" must be there, and every library the link names must come from
#     lib\wxp\i386, except the one the kit adds for a driver whose subsystem
#     is below 6.01, lib\crt\i386\safecrtnt.lib, admitted by that name alone.
#     A wlh, win7 or wnet library is refused by name, and so is any other
#     directory. A log that names no library is refused.
#   - The image's header, read from its bytes: subsystem Native at version
#     5.00, section alignment 0x80 (the WXP driver default) and a non-zero
#     checksum, so a change of toolchain cannot move those fields unseen.
#
# The rules are xHCI98's scripts/check-helper-build.ps1's (xHCI98 3.6.0.0,
# xHCI98 3.6.0.0; see docs/legal-provenance.md);
# this script is written anew and reads the header itself, with no dumper.
# tests\test-checks.ps1 holds its self-tests.
#
# Exit 0 when the log and the image keep every rule, 1 otherwise.

[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Log,
    [Parameter(Mandatory = $true)][string]$Image
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force

function Get-LogErrors {
    param([string[]]$Lines)
    $errors = @()
    if (-not @($Lines | Where-Object { $_ -match "BUILDMSG:\s*_NT_TARGET_VERSION SET TO WINXP\s*$" })) {
        $errors += "the build log lacks the kit's line 'BUILDMSG: _NT_TARGET_VERSION SET TO WINXP': the helper was not built for the WXP target"
    }
    $libs = @()
    foreach ($line in $Lines) {
        $text = ($line -replace "^\d+>", "").Trim()
        foreach ($m in [regex]::Matches($text, '(?:[^\s"]|"[^"]*")+')) {
            $op = $m.Value.Replace('"', '')
            if ($op -match '(?i)^[/-]NODEFAULTLIB') { continue }
            if ($op -match '(?i)^[/-]DEFAULTLIB:(.+)$') {
                $lib = $Matches[1]
                if ($lib -notmatch '(?i)\.lib$') { $lib += ".lib" }
                $libs += $lib
            } elseif ($op -match '(?i)\.lib$' -and $op -notmatch '^[/-]') {
                $libs += $op
            }
        }
    }
    if ($libs.Count -eq 0) { $errors += "the build log names no library: no link line was read" }
    foreach ($lib in $libs) {
        $norm = $lib.Replace("/", "\").ToLowerInvariant()
        $cut = $norm.LastIndexOf("\")
        $dir = if ($cut -ge 0) { $norm.Substring(0, $cut) } else { "" }
        $leaf = $norm.Substring($cut + 1)
        if ($dir -match "\\lib\\wxp\\i386$") { continue }
        if ($dir -match "\\lib\\crt\\i386$" -and $leaf -eq "safecrtnt.lib") { continue }
        if ($norm -match "\\lib\\(wlh|win7|wnet)\\") {
            $errors += "the link names $lib, a $($Matches[1]) library: the helper links lib\wxp\i386 alone"
        } else {
            $errors += "the link names $lib, outside lib\wxp\i386 and not the admitted lib\crt\i386\safecrtnt.lib"
        }
    }
    return $errors
}

function Get-HeaderErrors {
    param([byte[]]$B)
    $errors = @()
    try {
        if ($B.Length -lt 0x40 -or $B[0] -ne 0x4D -or $B[1] -ne 0x5A) { throw "no MZ header" }
        $pe = [BitConverter]::ToInt32($B, 0x3C)
        if ($pe -lt 0 -or $pe + 24 + 96 -gt $B.Length) { throw "the PE header lies outside the file" }
        if ([BitConverter]::ToUInt32($B, $pe) -ne 0x00004550) { throw "no PE signature" }
        $opt = $pe + 24
        if ([BitConverter]::ToUInt16($B, $opt) -ne 0x10B) { throw "not a PE32 optional header" }
        $align = [BitConverter]::ToUInt32($B, $opt + 32)
        $major = [BitConverter]::ToUInt16($B, $opt + 48)
        $minor = [BitConverter]::ToUInt16($B, $opt + 50)
        $sum = [BitConverter]::ToUInt32($B, $opt + 64)
        $subsystem = [BitConverter]::ToUInt16($B, $opt + 68)
    } catch {
        return @("the image's header cannot be read: $($_.Exception.Message)")
    }
    if ($subsystem -ne 1) { $errors += "the image's subsystem is $subsystem, not 1 (Native)" }
    if ($major -ne 5 -or $minor -ne 0) { $errors += "the image's subsystem version is $major.$minor, not 5.00 (src\wdm\hlpr\sources, SUBSYSTEM_VERSION)" }
    if ($align -ne 0x80) { $errors += ("the image's section alignment is 0x{0:X}, not 0x80 (the WXP driver default)" -f $align) }
    if ($sum -eq 0) { $errors += "the image's checksum is zero" }
    return $errors
}

$errors = @()
if (-not (Test-Path -LiteralPath $Log -PathType Leaf)) { $errors += "no build log at $Log" }
else { $errors += @(Get-LogErrors -Lines (Get-Content -LiteralPath $Log)) }
if (-not (Test-Path -LiteralPath $Image -PathType Leaf)) { $errors += "no image at $Image" }
else { $errors += @(Get-HeaderErrors -B ([System.IO.File]::ReadAllBytes((Resolve-Path -LiteralPath $Image).Path))) }

if ($errors.Count -gt 0) {
    foreach ($e in $errors) { Write-Err "helper build: $e" }
    exit 1
}
Write-Ok "helper build: WXP target, lib\wxp\i386, Native 5.00, alignment 0x80, checksum set: $(Split-Path -Leaf $Image)"
exit 0
