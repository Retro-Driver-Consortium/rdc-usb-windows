# check-imports.ps1 - the import check (roadmap tasks 0.3 and 0.10): each
# built binary imports only what its tracked list allows (AGENTS.md, "The
# rules that define this repository": each folder uses only what its system
# provides).
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\check-imports.ps1
#       [-Root <tree>] [-Path <binary> ...] [-Flavour <name>] [-ListDir <dir>]
#       [-Report]
#
# With no -Path, check build outputs under out\, including hidden binaries.
# A 98-up scan skips the NT 3.1/3.5 installer window and Tree of the full and
# noboot scopes; a noboot scan holds the installer to the full scope's lists.
# BOOT download staging uses its own checks and, with the converter build,
# its own allowlists (design record 0002, section 9.8). A binary beneath
# a flavour folder (release or qemu) is checked for the nearest enclosing
# flavour. The native NT miniport's x86-<flavour>-netnt stage is also
# flavour-specific. The
# list for a binary is scripts\imports\<file name>-<arch>.allow, the file name
# in lower case and <arch> x86 or amd64 as the image's own machine field says;
# the native NT rdcunet.sys uses its NT list at the package and build paths
# and when NT-only imports identify a copy outside known output folders.
# scripts\imports\README.md gives the format. -Report prints what each image
# imports, list or no list, and checks nothing: it is how a list is drafted.
#
# The row shape of the lists (MODULE!SYMBOL, a flavour column with `all`,
# notes), the symbol held to its case while the module is not, and the lesson
# that a dumper cannot be trusted to read every image are adapted from
# xHCI98's scripts\import-gate\check-imports.ps1 and its .allow files. The LE
# layout facts the VxD reader uses (the page map's three-byte page number and
# type, the last page's length, the fixup record shapes) are those xHCI98's
# src\pfw\check-pfw.ps1 reads; the reader here is written anew.
# Adapted in part from xHCI98 (https://github.com/yeokm1/xhci98), scripts/import-gate/check-imports.ps1 and src/pfw/check-pfw.ps1; see docs/legal-provenance.md.
#
# PE images: the import table and the delay import table are read from the
# file's bytes, with no dumper. An unresolved import stops a driver before
# its entry point with no message that names it, so this check is the only
# place it is caught before a machine; a dumper that misreads an image (MSVC
# 6.0's dumpbin prints no imports at all for an amd64 image and exits 0)
# would pass it unchecked. The list is of what the binary itself imports: a
# forwarder in the module it imports from is that module's business.
#
# LE images (VxDs): a VxD has no import table. It reaches VMM and other VxDs
# by `int 20h` (CD 20) followed by a dword, the service number in the low
# word and the device id in the high word, bit 15 of the service word marking
# the jump form (VMMJmp, VxDJmp). VMM patches each into a direct call when it
# first runs, so on disk every call is intact. The reader maps each object
# from the page map, validates every fixup record, and reports every CD 20 in
# every object whose six bytes no fixup touches, as vxd!DEVICE.SERVICE. A
# byte scan can match an instruction's operand or data, so the result is a
# superset of the calls: a false match fails closed and is listed with a note
# saying so, or the scan is refined.
#
# NE images (16-bit Windows programs, as the 98 SE and ME device install
# helper): no import table either; each import is a segment's relocation
# record by ordinal or by name, read from the segment table, the module-
# reference table and the imported-names table (Read-NeImports). Its list
# is <file>-win16.allow.
#
# It fails closed: a binary with no list, an image it cannot parse, a table
# that leaves the bytes the loader maps, and an image of a format it does not
# read (an LX) are failures, not passes.
#
# The lists named in scripts\imports\systems-9x.list are also held, row by
# row, to the export tables of Windows 95, 98 and ME that
# docs\gap-analysis\wdm9x.csv records (roadmap task 2.4,
# Test-ListsAgainstExports). The lists named in
# scripts\imports\systems-winwdm.list are held the same way to what
# rdc-winwdm answers on Windows 95 and NT 3.1 to 4.0, as
# docs\gap-analysis\winwdm-names.csv records it (design record 0053,
# section 5). The lists named in scripts\imports\systems-user.list, the
# installer's x86 programs, are held the same way to the user-mode exports
# of NT 3.1 to 4.0 and Windows 95 that docs\gap-analysis\user-exports.csv
# records (design record 0057, section 8; roadmap task 11.15). The lists
# named in scripts\imports\systems-win16.list, the 16-bit device install
# helper's, are held the same way to Windows 95's 16-bit exports that
# docs\gap-analysis\win16-exports.csv records, each ordinal also under the
# name its row's notes give (design record 0057, step 5; Test-ListNames).
#
# Exit 0 when every binary is within its list and every list named in any of
# these files within its systems' tables, 1 otherwise.

[CmdletBinding()]
param(
    [string]$Root = "",

    # Binaries to check. Default: the build outputs under out\.
    [string[]]$Path = @(),

    # The build flavour being checked, matched against each row's FLAVOURS
    # column. Rows marked `all` apply to every flavour.
    [string]$Flavour = "release",

    # Where the lists are read from. Default: scripts\imports under -Root.
    [string]$ListDir = "",

    # Select the converter's per-target system check. With no paths this
    # checks the export evidence before the converter's staged build.
    [ValidateSet("", "x86", "amd64", "w9x")]
    [string]$BootConverter = "",

    # Print each image's imports and check nothing.
    [switch]$Report,
    [ValidateSet("full", "98-up", "noboot")]
    [string]$ReleaseScope = "full"
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
if ($Root -eq "") { $Root = Get-RepoRoot }
if ($ListDir -eq "") { $ListDir = Join-Path $Root "scripts\imports" }

$binaryExt = @(".sys", ".exe", ".dll", ".vxd", ".386", ".drv", ".cpl", ".mpd", ".pdr")

# The flavours a build writes into folders of their own names. scripts\build.ps1
# runs this check once for each.
$flavourDirs = @("release", "qemu")

. (Join-Path $PSScriptRoot "pe-imports.ps1")

# ---- the LE reader ----------------------------------------------------------------

# Device ids a name is shown for: the Windows 98 DDK's VMM.H, its list of
# *_DEVICE_ID values (lines 120 to 210), and IFS.H's IFSMgr_Device_ID (line
# 38). A convenience for the reader of the
# output; the number is the identity, and an id not here is shown bare.
$leDevices = @{
    0x0001 = "VMM"; 0x0002 = "DEBUG"; 0x0003 = "VPICD"; 0x0004 = "VDMAD"; 0x0005 = "VTD"
    0x0006 = "V86MMGR"; 0x0007 = "PAGESWAP"; 0x000A = "VDD"; 0x000B = "VSD"; 0x000C = "VMD"
    0x000D = "VKD"; 0x000E = "VCD"; 0x000F = "VPD"; 0x0010 = "BLOCKDEV (IOS)"; 0x0015 = "DOSMGR"
    0x0017 = "SHELL"; 0x0018 = "VMPOLL"; 0x0026 = "APM (VPOWERD)"; 0x0027 = "VXDLDR"; 0x0028 = "NDIS"
    0x002A = "VWIN32"; 0x002B = "VCOMM"; 0x0033 = "CONFIGMG"; 0x003C = "ISAPNP"; 0x0040 = "IFSMGR"; 0x0043 = "PCI"
    0x004B = "NTKERN"; 0x004C = "ACPI"
}

function Get-LeServiceLabel {
    param([string]$Key)
    if ($Key -cmatch '^vxd!([0-9A-F]{4})\.([0-9A-F]{4})$') {
        $dev = [Convert]::ToInt32($Matches[1], 16)
        if ($leDevices.ContainsKey($dev)) { return "$Key ($($leDevices[$dev]) service $($Matches[2])h)" }
        return "$Key (device $($Matches[1])h service $($Matches[2])h)"
    }
    return $Key
}

function Read-LeFixupPage {
    # The fixup records of one page, [$Start, $End) in the file: returns the
    # offset in its object and the size of each field a fixup writes. A byte
    # a fixup writes is taken as an address, not a call, so a record that
    # does not hold together could hide a call; every record is therefore
    # validated whole before any byte is marked, and a malformed one refuses
    # the image: a source type or flag the format does not define, an empty
    # source list, a target that is not an internal reference to an object
    # of this image, a target offset past that object's size, or a field that
    # does not lie in this page's object. An import fixup and an entry-table
    # target are refused too: the check reads neither table.
    # $ObjSizes holds each object's virtual size (from 1); $K is the page's
    # place in its object of $Npe pages.
    param([byte[]]$B, [long]$Start, [long]$End, [long]$Page, [long[]]$ObjSizes, [long]$PageSize, [long]$K, [long]$Npe)
    $fields = New-Object System.Collections.Generic.List[long[]]
    $nObj = $ObjSizes.Length - 1
    $p = $Start
    while ($p -lt $End) {
        $src = Read-U8 $B $p
        $flg = Read-U8 $B ($p + 1)
        $p += 2
        $what = "page {0}: a fixup record at file offset 0x{1:X}" -f $Page, ($p - 2)
        $size = switch ($src -band 0x0F) {
            0x00 { 1 } 0x02 { 2 } 0x03 { 4 } 0x05 { 2 } 0x06 { 6 } 0x07 { 4 } 0x08 { 4 }
            default { throw ("{0} has source type 0x{1:X2}, which no LE image uses" -f $what, $src) }
        }
        if (($src -band 0xC0) -ne 0) { throw ("{0} sets source flags 0x{1:X2} the format does not define" -f $what, ($src -band 0xC0)) }
        $isList = ($src -band 0x20) -ne 0
        $offsets = @()
        if ($isList) {
            $count = Read-U8 $B $p; $p += 1
            if ($count -eq 0) { throw "$what has an empty source list" }
        } else { $offsets += Read-S16 $B $p; $p += 2 }
        switch ($flg -band 0x03) {
            0 { }
            3 { throw "$what targets the entry table, which this check does not read" }
            default { throw "$what is to an imported module, which a VxD has no table for here" }
        }
        # Internal reference: bit 2 additive, 4 a 32-bit target offset, 5 a
        # 32-bit additive, 6 a 16-bit object number. Bits 3 and 7 mean
        # nothing for one.
        if (($flg -band 0x88) -ne 0) { throw ("{0} sets target flags 0x{1:X2} an internal reference does not define" -f $what, ($flg -band 0x88)) }
        if (($flg -band 0x40) -ne 0) { $obj = Read-U16 $B $p; $p += 2 } else { $obj = Read-U8 $B $p; $p += 1 }
        if ($obj -lt 1 -or $obj -gt $nObj) { throw "$what is to object $obj, and the image has objects 1 to $nObj" }
        if (($src -band 0x0F) -ne 0x02) {
            if (($flg -band 0x10) -ne 0) { $tgt = Read-U32 $B $p; $p += 4 } else { $tgt = Read-U16 $B $p; $p += 2 }
            if ($tgt -gt $ObjSizes[$obj]) { throw ("{0} is to offset 0x{1:X} of object {2}, past its 0x{3:X} bytes" -f $what, $tgt, $obj, $ObjSizes[$obj]) }
        }
        if (($flg -band 0x04) -ne 0) { $p += $(if (($flg -band 0x20) -ne 0) { 4 } else { 2 }) }
        if ($isList) {
            for ($j = 0; $j -lt $count; $j++) { $offsets += Read-S16 $B $p; $p += 2 }
        }
        if ($p -gt $End) { throw "$what runs past the page's records" }
        foreach ($o in $offsets) {
            # A field may start in the page before (a negative offset) or end
            # in the next, but must overlap this page and lie in the object.
            $at = $K * $PageSize + $o
            if ($o -le -$size -or $o -ge $PageSize -or $at -lt 0 -or $at + $size -gt $Npe * $PageSize) {
                throw ("{0} writes {1} bytes at page offset {2}, which do not lie in this page of its object" -f $what, $size, $o)
            }
        }
        foreach ($o in $offsets) { $fields.Add([long[]]@(($K * $PageSize + $o), $size)) }
    }
    return ,$fields
}

function Read-LeServices {
    # Returns @{ Arch; Imports; Notes } where Imports holds "vxd!DDDD.SSSS"
    # strings, the device id and the service number in upper-case hex, the
    # jump bit cleared: a jump to a service needs the service as a call does.
    param([byte[]]$Bytes)

    $le = Read-U32 $Bytes 0x3C
    if ($le + 0xAC -gt $Bytes.Length) { throw "the LE header runs past the end of the file" }
    $h = { param([int]$Off) return Read-U32 $Bytes ($le + $Off) }
    if ($Bytes[$le + 2] -ne 0 -or $Bytes[$le + 3] -ne 0) { throw "the byte or word order is not little-endian" }
    if ((& $h 0x04) -ne 0) { throw "format level $(& $h 0x04), not 0" }
    $cpu = Read-U16 $Bytes ($le + 0x08)
    if ($cpu -lt 2 -or $cpu -gt 4) { throw "CPU type $cpu is not an 80386-family processor (2 to 4)" }
    $nPages = & $h 0x14
    $pageSize = & $h 0x28
    $lastBytes = & $h 0x2C
    $objTab = $le + (& $h 0x40)
    $nObj = & $h 0x44
    $pageMap = $le + (& $h 0x48)
    $fixPages = $le + (& $h 0x68)
    $fixRecs = $le + (& $h 0x6C)
    $nImpMods = & $h 0x74
    $dataPages = & $h 0x80
    if ($pageSize -lt 16 -or $pageSize -gt 0x10000) { throw "page size $pageSize" }
    if ($nPages -gt 0x10000) { throw "$nPages pages" }
    if ($nPages -gt 0 -and ($lastBytes -eq 0 -or $lastBytes -gt $pageSize)) { throw "the last page's length $lastBytes is not within the page size" }
    if ($nObj -lt 1 -or $nObj -gt 1024) { throw "$nObj objects" }
    if ($nImpMods -ne 0) { throw "it names $nImpMods modules in the LE import table, which this check does not read" }

    $fp = New-Object long[] ($nPages + 1)
    for ($i = 0; $i -le $nPages; $i++) {
        $fp[$i] = Read-U32 $Bytes ($fixPages + 4 * $i)
        if ($i -gt 0 -and $fp[$i] -lt $fp[$i - 1]) { throw "the fixup page table runs backwards at page $i" }
    }
    if ($fixRecs + $fp[$nPages] -gt $Bytes.Length) { throw "the fixup records run past the end of the file" }

    $owner = New-Object int[] ($nPages + 1)
    $objSizes = New-Object long[] ($nObj + 1)
    for ($o = 1; $o -le $nObj; $o++) { $objSizes[$o] = Read-U32 $Bytes ($objTab + 24 * ($o - 1)) }
    $imports = @()
    $notes = @()
    for ($o = 1; $o -le $nObj; $o++) {
        $t = $objTab + 24 * ($o - 1)
        $pti = Read-U32 $Bytes ($t + 12)
        $npe = Read-U32 $Bytes ($t + 16)
        if ($npe -eq 0) { continue }
        if ($pti -lt 1 -or $pti + $npe - 1 -gt $nPages) { throw "object ${o}'s pages $pti to $($pti + $npe - 1) are not within the $nPages pages" }
        for ($k = 0; $k -lt $npe; $k++) {
            if ($owner[$pti + $k] -ne 0) { throw "page $($pti + $k) belongs to objects $($owner[$pti + $k]) and $o" }
            $owner[$pti + $k] = $o
        }
        # The object as the loader lays it out, and which of its bytes a fixup
        # rewrites: the page map gives each page's bytes, the fixup records
        # each rewritten field. Every page's fixups are parsed and validated,
        # so that an import fixup or a malformed record anywhere is refused.
        $buf = New-Object byte[] ($npe * $pageSize)
        $fixed = New-Object bool[] ($npe * $pageSize)
        for ($k = 0; $k -lt $npe; $k++) {
            $page = $pti + $k
            $e = $pageMap + 4 * ($page - 1)
            [void](Read-U32 $Bytes $e)
            $type = $Bytes[$e + 3]
            $pn = ([long]$Bytes[$e] -shl 16) -bor ([long]$Bytes[$e + 1] -shl 8) -bor [long]$Bytes[$e + 2]
            if ($type -eq 0) {
                if ($pn -lt 1 -or $pn -gt $nPages) { throw "page $page maps to data page $pn, not one of the $nPages" }
                $src = $dataPages + ($pn - 1) * $pageSize
                $len = if ($pn -eq $nPages) { $lastBytes } else { $pageSize }
                if ($src + $len -gt $Bytes.Length) { throw "page ${page}'s $len bytes run past the end of the file" }
                [Array]::Copy($Bytes, [int]$src, $buf, [int]($k * $pageSize), [int]$len)
            } elseif ($type -ne 3) {
                # 3 is a zero-filled page, which the zeros already in $buf
                # are; an iterated page, an invalid one or a range is not the
                # file's bytes, and a scan of the file would miss its calls.
                throw "page $page is of type $type (iterated, invalid or a range), whose bytes this check does not read"
            }
            foreach ($f in (Read-LeFixupPage $Bytes ($fixRecs + $fp[$page - 1]) ($fixRecs + $fp[$page]) $page $objSizes $pageSize $k $npe)) {
                for ($j = $f[0]; $j -lt $f[0] + $f[1]; $j++) { $fixed[$j] = $true }
            }
        }
        # Every object is scanned, not only those flagged executable: VMM
        # maps a VxD's objects into one flat ring-0 space where every byte can
        # run, so code put in an object flagged as data (a segment declared
        # with the wrong class) still calls what it calls. A CD 20 in data is
        # then a false match, which fails closed and is listed with a note.
        # Every CD 20 not under a fixup is a candidate call. A rewritten
        # operand is an address the loader relocates, which no service call
        # carries, so a match there is data, not a call. The object is laid
        # out whole, so a call that straddles two of its pages is seen.
        $skipped = 0
        $i = 0
        while ($true) {
            $i = [Array]::IndexOf($buf, [byte]0xCD, $i)
            if ($i -lt 0 -or $i + 6 -gt $buf.Length) { break }
            if ($buf[$i + 1] -eq 0x20) {
                $touched = $false
                for ($j = $i; $j -lt $i + 6; $j++) { if ($fixed[$j]) { $touched = $true } }
                if ($touched) {
                    $skipped++
                } else {
                    $svc = [long][BitConverter]::ToUInt16($buf, $i + 2) -band 0x7FFF
                    $dev = [long][BitConverter]::ToUInt16($buf, $i + 4)
                    $imports += ("vxd!{0:X4}.{1:X4}" -f $dev, $svc)
                }
            }
            $i++
        }
        if ($skipped -gt 0) { $notes += "object ${o}: $skipped CD 20 under a fixup, not a call" }
    }
    return @{ Arch = "x86"; Imports = $imports; Notes = $notes }
}

# ---- the NE reader ------------------------------------------------------------

function Read-NeImports {
    # Returns @{ Arch = "win16"; Imports; Notes } where Imports holds
    # "module!NAME" and "module!#ordinal" strings, the module in lower case as
    # the PE reader gives it, since the loader matches it so. A 16-bit Windows image
    # has no import table: each import is a relocation record of a segment
    # that carries relocations (segment flag 0x0100), of target type 1 (by
    # ordinal: a module index and an ordinal) or 2 (by name: a module index
    # and an offset into the imported-names table), the module index 1-based
    # into the module-reference table, whose entries are offsets into the
    # imported-names table of length-prefixed names. Types 0 (internal) and 3
    # (an operating-system fixup) import nothing. It fails closed: a table,
    # a segment, its relocation data, a module index, a name or a record of a
    # kind the format does not define that falls outside the file refuses the
    # image.
    param([byte[]]$Bytes)

    $ne = Read-U32 $Bytes 0x3C
    if ($ne + 0x40 -gt $Bytes.Length) { throw "the NE header runs past the end of the file" }
    $segCount = Read-U16 $Bytes ($ne + 0x1C)
    $modCount = Read-U16 $Bytes ($ne + 0x1E)
    $segTab = $ne + (Read-U16 $Bytes ($ne + 0x22))
    $modTab = $ne + (Read-U16 $Bytes ($ne + 0x28))
    $impTab = $ne + (Read-U16 $Bytes ($ne + 0x2A))
    $shift = Read-U16 $Bytes ($ne + 0x32)
    if ($shift -gt 16) { throw "an alignment shift of $shift" }
    if ($segCount -eq 0) { throw "no segment" }
    if ($segTab + 8 * $segCount -gt $Bytes.Length) { throw "the segment table runs past the end of the file" }
    if ($modTab + 2 * $modCount -gt $Bytes.Length) { throw "the module-reference table runs past the end of the file" }
    if ($impTab -gt $Bytes.Length) { throw "the imported-names table lies past the end of the file" }

    $readName = {
        param([long]$Off, [string]$What)
        $p = $impTab + $Off
        $len = Read-U8 $Bytes $p
        if ($len -eq 0 -or $p + 1 + $len -gt $Bytes.Length) { throw "$What at imported-names offset $Off runs past the end of the file or is empty" }
        $s = [System.Text.Encoding]::ASCII.GetString($Bytes, [int]($p + 1), [int]$len)
        if ($s -notmatch "^[\x21-\x7E]+$") { throw "$What at imported-names offset $Off is not a printable name" }
        return $s
    }
    $modules = @()
    for ($m = 0; $m -lt $modCount; $m++) {
        $modules += (& $readName (Read-U16 $Bytes ($modTab + 2 * $m)) "module $($m + 1)'s name").ToLowerInvariant()
    }

    $imports = @()
    $notes = @()
    for ($s = 0; $s -lt $segCount; $s++) {
        $e = $segTab + 8 * $s
        $sector = Read-U16 $Bytes $e
        $len = Read-U16 $Bytes ($e + 2)
        $flags = Read-U16 $Bytes ($e + 4)
        if ($len -eq 0) { $len = 0x10000 }
        if (($flags -band 0x0100) -eq 0) { continue }
        if ($sector -eq 0) { throw "segment $($s + 1) has relocations but no data in the file" }
        $start = [long]$sector * [long][math]::Pow(2, $shift)
        $relocs = $start + $len
        $count = Read-U16 $Bytes $relocs
        if ($relocs + 2 + 8 * $count -gt $Bytes.Length) { throw "segment $($s + 1)'s relocation records run past the end of the file" }
        for ($r = 0; $r -lt $count; $r++) {
            $p = $relocs + 2 + 8 * $r
            $src = Read-U8 $Bytes $p
            $tflags = Read-U8 $Bytes ($p + 1)
            if ($src -notin @(0, 2, 3, 5, 11, 12, 13)) { throw ("segment {0}'s record {1} has source type 0x{2:X2}, which no NE image uses" -f ($s + 1), ($r + 1), $src) }
            if (($tflags -band 0xF8) -ne 0) { throw ("segment {0}'s record {1} sets target flags 0x{2:X2}, which the format does not define" -f ($s + 1), ($r + 1), $tflags) }
            $type = $tflags -band 3
            if ($type -eq 1 -or $type -eq 2) {
                $mi = Read-U16 $Bytes ($p + 4)
                if ($mi -lt 1 -or $mi -gt $modCount) { throw "segment $($s + 1)'s record $($r + 1) names module $mi, of $modCount" }
                $arg = Read-U16 $Bytes ($p + 6)
                if ($type -eq 1) {
                    $imports += ("{0}!#{1}" -f $modules[$mi - 1], $arg)
                } else {
                    $imports += ("{0}!{1}" -f $modules[$mi - 1], (& $readName $arg "the name of segment $($s + 1)'s record $($r + 1)"))
                }
            }
        }
    }
    return @{ Arch = "win16"; Imports = $imports; Notes = $notes }
}

# ---- the lists --------------------------------------------------------------

function Read-AllowList {
    # Format: scripts\imports\README.md. A malformed row is an error, not a
    # skipped line: a row the reader dropped is a permission nobody can see
    # was withdrawn, and a row it misread is one nobody granted.
    # -AllRows: every row, whatever its flavours, for the check of the lists
    # against the systems' export tables, which holds each permission.
    param([string[]]$Lines, [string]$File, [string]$Flavour, [switch]$AllRows)
    $allowed = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::Ordinal)
    # Keyed as the allowed set is, the module lowered and the symbol as
    # written: two rows a case apart in the symbol are two imports, and two a
    # case apart in the module are one row written twice.
    $rows = New-Object 'System.Collections.Generic.Dictionary[string,int]' ([StringComparer]::Ordinal)
    $lineNo = 0
    foreach ($raw in $Lines) {
        $lineNo++
        $line = $raw.Trim()
        if ($line -eq "" -or $line.StartsWith("#")) { continue }
        $fields = $line -split "\s+", 3
        if ($fields.Count -lt 2) { throw "${File} line ${lineNo}: expected 'MODULE!SYMBOL FLAVOURS [notes]'" }
        if ($fields[0] -notmatch "^([^!\s]+)!([^!\s]+)$") { throw "${File} line ${lineNo}: '$($fields[0])' is not MODULE!SYMBOL" }
        $module = $Matches[1].ToLowerInvariant()
        $symbol = $Matches[2]
        $key = $module + "!" + $symbol
        if ($symbol.StartsWith("#") -and $symbol -notmatch "^#\d+$") { throw "${File} line ${lineNo}: an ordinal is written #<decimal>" }
        # A service row has one spelling, so that a row the reader would never
        # match cannot sit in the list looking like a permission.
        if ($module -eq "vxd" -and $symbol -cnotmatch "^[0-9A-F]{4}\.[0-7][0-9A-F]{3}$") {
            throw "${File} line ${lineNo}: a VxD service is written VXD!DDDD.SSSS, device and service in upper-case hex, the service below 8000"
        }
        if ($fields[1] -cnotmatch "^[a-z0-9]+(,[a-z0-9]+)*$") { throw "${File} line ${lineNo}: FLAVOURS is 'all' or a comma-separated list of lower-case flavour names" }
        if ($rows.ContainsKey($key)) { throw "${File} line ${lineNo}: $key is listed twice (line $($rows[$key]))" }
        $rows[$key] = $lineNo
        $flavours = $fields[1] -split ","
        if ($AllRows -or $flavours -contains "all" -or $flavours -contains $Flavour) { [void]$allowed.Add($key) }
    }
    return ,$allowed
}

# ---- self-test of the list reader, every run ----------------------------------

# In memory: a reader whose refusals have never run proves nothing by
# accepting the tracked lists.
$a = Read-AllowList @("# c", "NTOSKRNL.EXE!IoCreateDevice all note", "hal.dll!#7 qemu", "ntoskrnl.exe!iocreatedevice all", "VXD!0001.010D all") "self-test" "release"
if (-not ($a.Contains("ntoskrnl.exe!IoCreateDevice") -and $a.Contains("ntoskrnl.exe!iocreatedevice") -and $a.Contains("vxd!0001.010D") -and
          -not $a.Contains("hal.dll!#7") -and $a.Count -eq 3)) {
    Write-Err "import check self-test failed: the list reader misread a well-formed list"; exit 1
}
foreach ($badRows in @(@("ntoskrnl.exe!IoCreateDevice"), @("ntoskrnl.exe IoCreateDevice all"),
                       @("a!b all", "A!b all"), @("a!#x all"), @("a!b All"), @("vxd!0001.010d all"),
                       @("vxd!1.10D all"), @("vxd!0001.810D all"))) {
    $threw = $false
    try { [void](Read-AllowList $badRows "self-test" "release") } catch { $threw = $true }
    if (-not $threw) { Write-Err "import check self-test failed: the list reader accepted '$($badRows -join ' / ')'"; exit 1 }
}

# ---- the lists held to the systems' export tables (roadmap task 2.4) ----------

function Test-ListsAgainstExports {
    # imports\systems-9x.list names the lists of images that load on Windows
    # 95, 98 or ME, each with the systems it must load on, as columns of
    # docs\gap-analysis\wdm9x.csv (generated by scripts\gap\analyze.py: for
    # each module and name, the VxD that registers it with VXDLDR on that
    # system, or "missing"). Every row of each named list, whatever its
    # flavours, must be registered for its module on every system named: an
    # import no VxD registers stops the driver's load with no message that
    # names it. The rows are held, not one image's imports, so that a
    # permission no system grants cannot sit in a list unused. A row the
    # table does not hold (an ordinal, a name no system registers, a module
    # the table does not read) fails: the table is the only evidence read
    # here. Returns the failures.
    # imports\systems-winwdm.list is held the same way to
    # docs\gap-analysis\winwdm-names.csv (generated by scripts\gap\winwdm.py:
    # for each module and name, what answers it under rdc-winwdm on Windows
    # 95 and NT 3.1 to 4.0, or "missing"; design record 0053, section 5).
    # -NotOn and -NotAny word the failures for the table held to; -NotSystems
    # are its columns that are no system.
    param([string[]]$MapLines, [string]$MapFile, [object[]]$Table, [string[]]$Columns, [scriptblock]$GetList,
          [string]$NotOn = "is registered by no VxD on",
          [string]$NotAny = "is registered on none of the systems the export table reads",
          [string[]]$NotSystems = @("module", "name"), [string]$RequiredSystem = "")
    $fails = New-Object System.Collections.Generic.List[string]
    $reg = New-Object 'System.Collections.Generic.Dictionary[string,object]' ([StringComparer]::Ordinal)
    if (@($MapLines | Where-Object { $_.Trim() -ne "" -and -not $_.Trim().StartsWith("#") }).Count -eq 0) {
        $fails.Add("${MapFile}: names no list, so no list is held to the export table")
        return ,$fails
    }
    foreach ($r in $Table) { $reg[$r.module.ToLowerInvariant() + "!" + $r.name] = $r }
    $seen = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
    $lineNo = 0
    foreach ($raw in $MapLines) {
        $lineNo++
        $line = $raw.Trim()
        if ($line -eq "" -or $line.StartsWith("#")) { continue }
        $fields = $line -split "\s+", 2
        if ($fields.Count -lt 2 -or $fields[0] -notmatch "\.allow$") { $fails.Add("${MapFile} line ${lineNo}: expected 'LIST.allow SYSTEM, SYSTEM ...'"); continue }
        if (-not $seen.Add($fields[0])) { $fails.Add("${MapFile} line ${lineNo}: $($fields[0]) is named twice"); continue }
        $systems = @($fields[1] -split "," | ForEach-Object { $_.Trim() })
        if ($RequiredSystem -ne "" -and $systems -cnotcontains $RequiredSystem) {
            $fails.Add("${MapFile} line ${lineNo}: $($fields[0]) must cover $RequiredSystem")
            continue
        }
        $bad = @($systems | Where-Object { $_ -eq "" -or $NotSystems -contains $_ -or $Columns -cnotcontains $_ })
        if ($bad.Count -gt 0) { $fails.Add("${MapFile} line ${lineNo}: '$($bad -join "', '")' is not a system of the export table"); continue }
        if ($systems.Count -eq 0) { $fails.Add("${MapFile} line ${lineNo}: no systems with export evidence"); continue }
        try { $rows = & $GetList $fields[0] } catch { $fails.Add("${MapFile} line ${lineNo}: $($_.Exception.Message)"); continue }
        if (@($rows).Count -eq 0) { $fails.Add("$($fields[0]): the list holds no row, so there is nothing to hold to the export table"); continue }
        foreach ($key in ($rows | Sort-Object -CaseSensitive)) {
            if (-not $reg.ContainsKey($key)) {
                $fails.Add("$($fields[0]): $key $NotAny")
                continue
            }
            $r = $reg[$key]
            $missing = @($systems | Where-Object { [string]::IsNullOrWhiteSpace([string]$r.$_) -or $r.$_ -eq "missing" })
            if ($missing.Count -gt 0) { $fails.Add("$($fields[0]): $key $NotOn $($missing -join ', ')") }
        }
    }
    return ,$fails
}

# In memory, as the list reader's: a table of three systems, a list whose
# rows it holds on two of them, then a row missing on one system, a name it
# does not hold, an ordinal, a system it has no column for, a malformed line,
# a list named twice and a list that is not there.
$stTable = @(@("module,name,A,B,C", "ntoskrnl.exe,IoCreateDevice,x.vxd,x.vxd,x.vxd", "hal.dll,KfLowerIrql,missing,x.vxd,x.vxd") | ConvertFrom-Csv)
$stCols = @("module", "name", "A", "B", "C")
# A row with a cell left out (a short line) reads as null: not registered.
$stCellTable = @(@("module,name,A,B,C", "hal.dll,KfLowerIrql,x.vxd,x.vxd") | ConvertFrom-Csv)
$stLists = @{
    "good.allow" = @("NTOSKRNL.EXE!IoCreateDevice all", "hal.dll!KfLowerIrql qemu");
    "gap.allow"  = @("hal.dll!KfLowerIrql qemu");
    "none.allow" = @("ntoskrnl.exe!IoCreateDevicex all");
    "ord.allow"  = @("ntoskrnl.exe!#7 all");
    "empty.allow" = @("# no row", "");
    "cell.allow" = @("hal.dll!KfLowerIrql all")
}
$stGet = { param($n) if (-not $stLists.ContainsKey($n)) { throw "no list $n" }; Read-AllowList $stLists[$n] $n "release" -AllRows }
$r = Test-ListsAgainstExports @("# c", "good.allow B, C") "self-test" $stTable $stCols $stGet
if ($r.Count -ne 0) { Write-Err "import check self-test failed: the export check refused a list the table holds: $($r -join ' / ')"; exit 1 }
foreach ($badMap in @("good.allow A, B", "gap.allow A", "none.allow A", "ord.allow A", "good.allow D", "good.allow b",
                      "good.allow module", "good.allow", "good.allow B|good.allow C", "absent.allow B",
                      "empty.allow B", "good.allow B|empty.allow B", "# only a comment", "")) {
    $r = Test-ListsAgainstExports ($badMap -split "\|") "self-test" $stTable $stCols $stGet
    if ($r.Count -eq 0) { Write-Err "import check self-test failed: the export check accepted '$badMap'"; exit 1 }
}
# A cell the table leaves out is not a registration: C is null for the row.
$r = Test-ListsAgainstExports @("cell.allow C") "self-test" $stCellTable $stCols $stGet
if ($r.Count -eq 0) { Write-Err "import check self-test failed: the export check took a null cell for a registration"; exit 1 }
$r = Test-ListsAgainstExports @("cell.allow B") "self-test" $stCellTable $stCols $stGet
if ($r.Count -ne 0) { Write-Err "import check self-test failed: the export check refused a cell the table holds: $($r -join ' / ')"; exit 1 }
# The table of rdc-winwdm's answers: a column "needed by" that is no system,
# cells naming what answers, "missing" where nothing does.
$stWwTable = @(@("module,name,needed by,NT 3.1,95 RTM", "ntoskrnl.exe,IoCreateDevice,good.allow,ntoskrnl.exe,WINWDM.386",
                 "hal.dll,KfLowerIrql,good.allow,WDMHOST.SYS,missing") | ConvertFrom-Csv)
$stWwCols = @("module", "name", "needed by", "NT 3.1", "95 RTM")
$stWwArgs = @{ NotOn = "is answered by nothing on"; NotAny = "is in no row of the table"; NotSystems = @("module", "name", "needed by") }
$r = Test-ListsAgainstExports @("good.allow NT 3.1") "self-test" $stWwTable $stWwCols $stGet @stWwArgs
if ($r.Count -ne 0) { Write-Err "import check self-test failed: the rdc-winwdm check refused a list the table holds: $($r -join ' / ')"; exit 1 }
foreach ($badMap in @("good.allow 95 RTM", "good.allow needed by", "good.allow NT 3.1, needed by", "none.allow NT 3.1")) {
    $r = Test-ListsAgainstExports @($badMap) "self-test" $stWwTable $stWwCols $stGet @stWwArgs
    if ($r.Count -eq 0) { Write-Err "import check self-test failed: the rdc-winwdm check accepted '$badMap'"; exit 1 }
}
# The table of the systems' user-mode exports (design record 0057): an
# ordinal is a row of its own, #n, held as a name is; the cell names the
# module, "missing" where the system does not export it.
$stUmTable = @(@("module,name,NT 3.1,95 RTM", "comctl32.dll,#17,comctl32.dll,comctl32.dll", "kernel32.dll,GetVersionExA,missing,kernel32.dll",
                 "kernel32.dll,#5,kernel32.dll,missing") | ConvertFrom-Csv)
$stUmCols = @("module", "name", "NT 3.1", "95 RTM")
$stLists["umord.allow"] = @("COMCTL32.DLL!#17 all")
$stLists["umname.allow"] = @("KERNEL32.DLL!GetVersionExA all", "COMCTL32.DLL!#17 all")
$stLists["umcase.allow"] = @("KERNEL32.DLL!getversionexa all")
$stLists["umord5.allow"] = @("KERNEL32.DLL!#5 all")
$r = Test-ListsAgainstExports @("umord.allow NT 3.1, 95 RTM", "umname.allow 95 RTM") "self-test" $stUmTable $stUmCols $stGet
if ($r.Count -ne 0) { Write-Err "import check self-test failed: the user-mode export check refused a list the table holds: $($r -join ' / ')"; exit 1 }
foreach ($badMap in @("umname.allow NT 3.1", "umcase.allow 95 RTM", "umord5.allow 95 RTM", "umord.allow NT 3.5")) {
    $r = Test-ListsAgainstExports @($badMap) "self-test" $stUmTable $stUmCols $stGet
    if ($r.Count -eq 0) { Write-Err "import check self-test failed: the user-mode export check accepted '$badMap'"; exit 1 }
}

# Question 2014: a valid export on another system cannot replace Server 2003.
$stConverterCols = @("module", "name", "XP x86", "Server 2003 x86")
$stConverterTable = @(@(($stConverterCols -join ","), "kernel32.dll,GetVersionExA,kernel32.dll,kernel32.dll") | ConvertFrom-Csv)
$stLists["converter.allow"] = @("kernel32.dll!GetVersionExA all")
$r = Test-ListsAgainstExports @("converter.allow XP x86") "self-test" $stConverterTable $stConverterCols $stGet -RequiredSystem "Server 2003 x86"
if ($r.Count -ne 1 -or $r[0] -cne "self-test line 1: converter.allow must cover Server 2003 x86") {
    Write-Err "import check self-test failed: the x86 converter check must require Server 2003 x86 in the mapping: $($r -join ' / ')"
    exit 1
}
$r = Test-ListsAgainstExports @("converter.allow XP x86, Server 2003 x86") "self-test" $stConverterTable $stConverterCols $stGet -RequiredSystem "Server 2003 x86"
if ($r.Count -ne 0) {
    Write-Err "import check self-test failed: the x86 converter check refused a list the table holds: $($r -join ' / ')"
    exit 1
}

function Test-ListNames {
    # imports\systems-win16.list (design record 0057, step 5): a 16-bit
    # image binds by ordinal, so a module that defines the ordinal for
    # another routine loads the program and runs the wrong one. Each row of
    # each named list carries, as the first word of its notes, the name the
    # import library that bound it gives the ordinal; on every system named
    # the table's cell for the row (the name that system's file gives the
    # ordinal) must be that name, compared without case. A cell that is
    # "missing" or "-" (no name) fails here too. The map's own form, the
    # systems and a row the table does not hold are
    # Test-ListsAgainstExports's to report. Returns the failures.
    param([string[]]$MapLines, [object[]]$Table, [string[]]$Columns, [scriptblock]$GetLines)
    $fails = New-Object System.Collections.Generic.List[string]
    $reg = New-Object 'System.Collections.Generic.Dictionary[string,object]' ([StringComparer]::Ordinal)
    foreach ($r in $Table) { $reg[$r.module.ToLowerInvariant() + "!" + $r.name] = $r }
    foreach ($raw in $MapLines) {
        $line = $raw.Trim()
        if ($line -eq "" -or $line.StartsWith("#")) { continue }
        $fields = $line -split "\s+", 2
        if ($fields.Count -lt 2) { continue }
        $systems = @($fields[1] -split "," | ForEach-Object { $_.Trim() } | Where-Object { $_ -ne "" -and $Columns -ccontains $_ -and $_ -ne "module" -and $_ -ne "name" })
        try { $lines = @(& $GetLines $fields[0]) } catch { continue }
        $n = 0
        foreach ($l in $lines) {
            $n++
            $t = $l.Trim()
            if ($t -eq "" -or $t.StartsWith("#")) { continue }
            $f = $t -split "\s+", 3
            if ($f.Count -lt 3 -or $f[0] -notmatch "^([^!\s]+)!([^!\s]+)$") {
                $fails.Add("$($fields[0]) line ${n}: the row names no routine in its notes")
                continue
            }
            $key = $Matches[1].ToLowerInvariant() + "!" + $Matches[2]
            $want = ($f[2].Trim() -split "\s+")[0]
            if (-not $reg.ContainsKey($key)) { continue }
            foreach ($s in $systems) {
                $got = [string]$reg[$key].$s
                if ($got -eq "" -or $got -eq "missing" -or $got -eq "-" -or
                    -not [string]::Equals($got, $want, [StringComparison]::OrdinalIgnoreCase)) {
                    $fails.Add("$($fields[0]): $key is $want in its notes and '$got' on $s")
                }
            }
        }
    }
    return ,$fails
}

# The table of Windows 95's 16-bit exports (design record 0057, step 5):
# a row per ordinal, the cell the name the system's file gives it, "-" for
# none, "missing" where the file does not define it.
$stW16Table = @(@("module,name,95 RTM,95 OSR2", "setupx,#406,DIGETCLASSDEVSEX,DIGETCLASSDEVSEX",
                  "kernel,#3,GETVERSION,OTHERNAME", "user,#5,-,INITAPP") | ConvertFrom-Csv)
$stW16Cols = @("module", "name", "95 RTM", "95 OSR2")
$stW16Lists = @{
    "w16good.allow" = @("# c", "SETUPX!#406 all DiGetClassDevsEx");
    "w16moved.allow" = @("KERNEL!#3 all GETVERSION");
    "w16noname.allow" = @("USER!#5 all INITAPP");
    "w16nonote.allow" = @("SETUPX!#406 all")
}
$stW16Get = { param($n) if (-not $stW16Lists.ContainsKey($n)) { throw "no list $n" }; $stW16Lists[$n] }
foreach ($goodMap in @("w16good.allow 95 RTM, 95 OSR2", "w16moved.allow 95 RTM", "w16noname.allow 95 OSR2")) {
    $r = Test-ListNames @($goodMap) $stW16Table $stW16Cols $stW16Get
    if ($r.Count -ne 0) { Write-Err "import check self-test failed: the 16-bit name check refused '$goodMap': $($r -join ' / ')"; exit 1 }
}
foreach ($badMap in @("w16moved.allow 95 OSR2", "w16noname.allow 95 RTM", "w16nonote.allow 95 RTM")) {
    $r = Test-ListNames @($badMap) $stW16Table $stW16Cols $stW16Get
    if ($r.Count -eq 0) { Write-Err "import check self-test failed: the 16-bit name check accepted '$badMap'"; exit 1 }
}
$stLists["w16ord.allow"] = @("SETUPX!#406 all DiGetClassDevsEx", "KERNEL!#3 all GETVERSION")
$stLists["w16gone.allow"] = @("SETUPX!#999 all NOSUCH")
$r = Test-ListsAgainstExports @("w16ord.allow 95 RTM, 95 OSR2") "self-test" $stW16Table $stW16Cols $stGet
if ($r.Count -ne 0) { Write-Err "import check self-test failed: the 16-bit export check refused a list the table holds: $($r -join ' / ')"; exit 1 }
$r = Test-ListsAgainstExports @("w16gone.allow 95 RTM") "self-test" $stW16Table $stW16Cols $stGet
if ($r.Count -eq 0) { Write-Err "import check self-test failed: the 16-bit export check accepted an ordinal the table does not hold"; exit 1 }

if (-not $Report) {
    # Each map, its table, and how its failures and its pass are worded:
    # systems-9x.list against the systems' own export tables (task 2.4);
    # systems-winwdm.list against what rdc-winwdm answers on Windows 95 and
    # NT 3.1 to 4.0 (design record 0053, section 5); systems-user.list, the
    # installer's x86 programs, against the user-mode exports of NT 3.1 to
    # 4.0 and Windows 95 (design record 0057, section 8).
    $maps = @(
        @{ Map = "systems-9x.list"; Table = "docs\gap-analysis\wdm9x.csv"; Args = @{};
           Fail = "a list holds a row its systems do not register:"; Ok = "every row registered on each system named" },
        @{ Map = "systems-winwdm.list"; Table = "docs\gap-analysis\winwdm-names.csv";
           Args = @{ NotOn = "is answered neither by rdc-winwdm nor by the system on"; NotAny = "is in no row of the table (run scripts\gap\winwdm.py again)";
                     NotSystems = @("module", "name", "needed by") };
           Fail = "a list holds a row rdc-winwdm and the system do not answer:"; Ok = "every row answered on each system named" },
        @{ Map = "systems-user.list"; Table = "docs\gap-analysis\user-exports.csv";
           Args = @{ NotOn = "is not exported by its module on"; NotAny = "is in no row of the table (run scripts\gap\userexports.py again)" };
           Fail = "a list holds a row its systems do not export:"; Ok = "every row exported on each system named" },
        @{ Map = "systems-user-amd64.list"; Table = "docs\gap-analysis\user-exports-amd64.csv";
           Args = @{ NotOn = "is not exported by its module on"; NotAny = "is in no row of the amd64 export table" };
           Fail = "a list holds a row its systems do not export:"; Ok = "every row exported on each system named" },
        @{ Map = "systems-win16.list"; Table = "docs\gap-analysis\win16-exports.csv"; Names = $true;
           Args = @{ NotOn = "is not defined by its module on"; NotAny = "is in no row of the table (run scripts\gap\win16exports.py again)" };
           Fail = "a list holds a row its systems do not define, or under another name:"; Ok = "every row defined under its name on each system named" }
    )
    if ($ReleaseScope -ne "98-up" -and $BootConverter -eq "") {
        $maps += @{ Map = "systems-tree-early.list"; Table = "docs\gap-analysis\user-exports.csv"; Args = @{};
                    Fail = "an early NT list holds a row missing on NT 3.1 or 3.5:"; Ok = "every row exported on NT 3.1 and 3.5" }
        $maps += @{ Map = "systems-nt3-native.list"; Table = "docs\gap-analysis\winwdm-names.csv";
                    Args = @{ RequiredSystem = "NT 3.5" };
                    Fail = "a native NT list holds a row missing from the retail exports:"; Ok = "every row in the retail NT 3.5 export evidence" }
    }
    if ($ReleaseScope -eq "98-up") {
        $maps = @($maps | Where-Object Map -ne "systems-winwdm.list")
        $maps += @{ Map = "systems-user-98-up.list"; Table = "docs\gap-analysis\user-exports.csv"; Args = @{};
                    Fail = "a list holds a row missing on a 98-up system:"; Ok = "every row exported on each system named" }
    }
    $getList = {
        param($n)
        $f = Join-Path $ListDir $n
        if (-not (Test-Path -LiteralPath $f -PathType Leaf)) { throw "no list $n in $ListDir" }
        Read-AllowList ([System.IO.File]::ReadAllLines($f)) $f "" -AllRows
    }
    if ($BootConverter -ne "") {
        $mapName = if ($BootConverter -eq "amd64") { "systems-user-amd64.list" } else { "systems-user.list" }
        $maps = @($maps | Where-Object Map -eq $mapName)
        if (-not (Test-Path -LiteralPath (Join-Path $ListDir $mapName) -PathType Leaf)) {
            Write-Err "import check: no converter system list $mapName in $ListDir"; exit 1
        }
    } else {
        $maps = @($maps | Where-Object Map -ne "systems-user-amd64.list")
    }
    foreach ($m in $maps) {
        $mapFile = Join-Path $ListDir $m.Map
        if (-not (Test-Path -LiteralPath $mapFile -PathType Leaf)) { continue }
        $tableFile = Join-Path $Root $m.Table
        if (-not (Test-Path -LiteralPath $tableFile -PathType Leaf)) {
            Write-Err "import check: $mapFile names lists to hold to its table, and $tableFile is not there"; exit 1
        }
        $tableLines = [System.IO.File]::ReadAllLines($tableFile)
        $table = @($tableLines | ConvertFrom-Csv)
        $columns = @($tableLines[0] -split ",")
        if ($m.Map -eq "systems-nt3-native.list") {
            # Only native kernel and HAL answers count. Add the retail exports
            # recorded separately for the lookup and the NDIS miniport.
            $evidence = Split-Path -Parent $tableFile
            $keys = [Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
            foreach ($row in $table) {
                if ($row.module -in @("hal.dll", "ntoskrnl.exe") -and $row.'NT 3.5' -eq $row.module) {
                    [void]$keys.Add("$($row.module)!$($row.name)")
                }
            }
            foreach ($row in (Import-Csv -LiteralPath (Join-Path $evidence "calls.csv"))) {
                if ($row.module -in @("hal.dll", "ntoskrnl.exe") -and $row.'NT 3.5' -eq "present") {
                    [void]$keys.Add("$($row.module)!$($row.name)")
                }
            }
            foreach ($line in [IO.File]::ReadAllLines((Join-Path $evidence "nt35-native-exports.txt"))) {
                if ($line -match '^(hal[.]dll|ntoskrnl[.]exe)!\S+$') { [void]$keys.Add($line) }
            }
            foreach ($line in [IO.File]::ReadAllLines((Join-Path $evidence "nt35-ndis-exports.txt"))) {
                if ($line -match '^[^#\s]\S*$') { [void]$keys.Add("ndis.sys!$line") }
            }
            $columns = @("module", "name", "NT 3.5")
            $table = @(foreach ($key in $keys) {
                $module, $symbol = $key -split "!", 2
                [pscustomobject]@{ module = $module; name = $symbol; "NT 3.5" = $module }
            })
        }
        if ($m.Map -eq "systems-win16.list" -and $columns -cnotcontains "98 FE") {
            $fe = Join-Path $ListDir "win16-exports-98fe.csv"
            if (Test-Path -LiteralPath $fe -PathType Leaf) {
                $byOrdinal = @{}
                foreach ($row in $table) { $byOrdinal["$($row.module)!$($row.name)"] = $row }
                foreach ($row in (Import-Csv -LiteralPath $fe)) {
                    $key = "$($row.module)!$($row.name)"
                    if ($byOrdinal.ContainsKey($key)) {
                        Add-Member -InputObject $byOrdinal[$key] -NotePropertyName "98 FE" -NotePropertyValue $row.'98 FE'
                    } else {
                        $byOrdinal[$key] = $row
                    }
                }
                $table = @($byOrdinal.Values)
                $columns += "98 FE"
            }
        }
        $mapLines = [System.IO.File]::ReadAllLines($mapFile)
        if ($BootConverter -eq "x86") {
            $mapLines = @($mapLines | Where-Object { $_ -match '^rdcuboot[.]exe-x86[.]allow\s' })
        } elseif ($BootConverter -eq "" -and $m.Map -eq "systems-user.list") {
            $mapLines = @($mapLines | Where-Object { $_ -notmatch '^rdcuboot[.]exe-x86[.]allow\s' })
        }
        $mapArgs = $m.Args
        if ($BootConverter -eq "x86") { $mapArgs.RequiredSystem = "Server 2003 x86" }
        $exportFails = Test-ListsAgainstExports $mapLines $mapFile $table $columns $getList @mapArgs
        if ($m.ContainsKey("Names") -and $m.Names) {
            $getLines = {
                param($n)
                $f = Join-Path $ListDir $n
                if (-not (Test-Path -LiteralPath $f -PathType Leaf)) { throw "no list $n in $ListDir" }
                [System.IO.File]::ReadAllLines($f)
            }
            foreach ($f in (Test-ListNames $mapLines $table $columns $getLines)) { $exportFails.Add($f) }
        }
        if ($exportFails.Count -gt 0) {
            Write-Err ("import check: " + $m.Fail)
            foreach ($f in $exportFails) { Write-Host "  $f" }
            exit 1
        }
        $named = @($mapLines | Where-Object { $_.Trim() -ne "" -and -not $_.Trim().StartsWith("#") })
        Write-Ok ("import check: {0} list(s) of {1}, {2}" -f $named.Count, [System.IO.Path]::GetFileName($mapFile), $m.Ok)
    }
}

# ---- the check ----------------------------------------------------------------

if ($BootConverter -ne "" -and $Path.Count -eq 0) { exit 0 }

$earlyNames = @("rdcutr31.exe", "rdcuwz31.exe")
if ($Path.Count -eq 0) {
    $outDir = Join-Path $Root "out"
    if (Test-Path -LiteralPath $outDir) {
        # -Force: a hidden file, or a file under a hidden folder, is still a
        # binary the build made and could ship.
        # A binary under a folder named for a flavour is that flavour's, the
        # nearest such folder deciding (out\wdm\<arch>\qemu\, and a package's
        # out\pkg\qemu\nt-x86\): a run for another flavour leaves it to that
        # flavour's run, and the build runs every flavour in $flavourDirs.
        # Any other binary is checked on every run.
        $outFull = (Resolve-Path -LiteralPath $outDir).Path.TrimEnd("\")
        $baseDownloads = Join-Path $outFull "dl\base"
        $bootStage = @($flavourDirs | ForEach-Object { (Join-Path $baseDownloads "$_\BOOT") + "\" })
        $Path = @(Get-ChildItem -LiteralPath $outDir -Recurse -File -Force |
            Where-Object { $binaryExt -contains $_.Extension.ToLowerInvariant() } |
            Where-Object {
                if (-not $Report -and $ReleaseScope -eq "98-up" -and $_.Name -in $earlyNames) { return $false }
                foreach ($prefix in $bootStage) {
                    if ($_.FullName.StartsWith($prefix, [StringComparison]::OrdinalIgnoreCase)) { return $false }
                }
                $owner = ""
                $d = $_.Directory
                while ($null -ne $d -and $d.FullName.TrimEnd("\").Length -gt $outFull.Length) {
                    if ($flavourDirs -contains $d.Name.ToLowerInvariant()) { $owner = $d.Name.ToLowerInvariant(); break }
                    $d = $d.Parent
                }
                $nativeStage = $_.FullName.Substring($outFull.Length)
                if ($owner -eq "" -and $nativeStage -match '^\\wdm\\stage\\x86-(release|qemu)-netnt\\') {
                    $owner = $Matches[1].ToLowerInvariant()
                }
                ($owner -eq "") -or ($owner -eq $Flavour.ToLowerInvariant())
            } |
            ForEach-Object { $_.FullName })
    }
}

if ($Path.Count -eq 0) {
    Write-Ok "import check: no binaries built, nothing to check"
    exit 0
}

$net98List = "rdcunet.sys-x86.allow"
$netNtList = "rdcunet.sys-nt3-x86.allow"
$netNtOnly = $null
$failures = New-Object System.Collections.Generic.List[string]
foreach ($bin in $Path) {
    $name = [System.IO.Path]::GetFileName($bin).ToLowerInvariant()
    $kind = ""
    try {
        $bytes = [System.IO.File]::ReadAllBytes($bin)
        $kind = Get-ImageKind $bytes
        if ($kind -eq "PE") {
            $img = Read-PeImports $bytes
        } elseif ($kind -eq "LE") {
            $img = Read-LeServices $bytes
        } elseif ($kind -eq "NE") {
            $img = Read-NeImports $bytes
        } else {
            $why = switch ($kind) {
                "LX" { "an LX image, which this check does not read" }
                default { "not an image this check recognizes" }
            }
            $failures.Add("${bin}: $why. An image the check cannot read is not passed.")
            continue
        }
    } catch {
        $failures.Add("${bin}: could not be read as $(switch ($kind) { 'LE' { 'an LE' } 'NE' { 'an NE' } default { 'a PE' } }) image: $($_.Exception.Message)")
        continue
    }
    # Case-sensitive: two symbols a case apart are two imports, and a
    # case-blind -Unique would drop one of them unchecked.
    $unique = @($img.Imports | Sort-Object -Unique -CaseSensitive)

    if ($Report) {
        Write-Host ("{0} ({1}, {2}): {3} distinct" -f $bin, $kind, $img.Arch, $unique.Count)
        foreach ($imp in $unique) { Write-Host "  $(Get-LeServiceLabel $imp)" }
        foreach ($n in $img.Notes) { Write-Host "  note: $n" }
        continue
    }

    # The two installer output trees can coexist under out.
    $imageScope = $ReleaseScope
    if ([System.IO.Path]::GetFullPath($bin) -match '(^|[\\/])installer-98-up[\\/]') {
        $imageScope = "98-up"
    } elseif ([System.IO.Path]::GetFullPath($bin) -match '(^|[\\/])installer-noboot[\\/]') {
        $imageScope = "noboot"
    }

    $listName = "{0}-{1}.allow" -f $name, $img.Arch
    if ($name -eq "rdcunet.sys" -and $img.Arch -eq "x86") {
        try {
            if ($null -eq $netNtOnly) {
                # Classify the image using names unique to the NT list across
                # all flavours. The selected list still checks permissions for
                # the requested flavour below.
                $ntPath = Join-Path $ListDir $netNtList
                $laterPath = Join-Path $ListDir $net98List
                $ntNames = Read-AllowList ([IO.File]::ReadAllLines($ntPath)) $ntPath $Flavour -AllRows
                $laterNames = Read-AllowList ([IO.File]::ReadAllLines($laterPath)) $laterPath $Flavour -AllRows
                $ntNames.ExceptWith($laterNames)
                $netNtOnly = $ntNames
            }
        } catch {
            $failures.Add("$($_.Exception.Message)")
            continue
        }
        $ntImports = @($unique | Where-Object { $netNtOnly.Contains($_) })
        $folder = [IO.Path]::GetDirectoryName([IO.Path]::GetFullPath($bin)).Replace('\', '/')
        $ntFolder = $folder -match '/nt3-4/cm/tbnet$' -or
                    $folder -match '/out/wdm/x86/(?:release|qemu)/ndisn$' -or
                    $folder -match '/out/(?:rdcunet-nt|wdm/stage/x86-(?:release|qemu)-netnt)/src/wdm/net/ndisn$'
        $laterFolder = $folder -match '/(?:98-me|nt-x86|nt-x64)(?:/|$)' -or
                       $folder -match '/wdm/x86/[^/]+/net$'
        if ($ntFolder -or (-not $laterFolder -and $ntImports.Count -gt 0)) {
            $listName = $netNtList
        }
        if ($listName -eq $netNtList -and $ntImports.Count -eq 0) {
            $failures.Add("${bin}: $netNtList requires at least one import absent from $net98List.")
            continue
        }
        if ($listName -eq $net98List -and $ntImports.Count -gt 0) {
            $failures.Add("${bin}: $net98List rejects imports exclusive to ${netNtList}: $($ntImports -join ', ').")
            continue
        }
    }
    $list = Join-Path $ListDir $listName
    # A binary of rdc-usb-function-drivers is held to that repository's own list
    # (design record 0012, section 11.4), which scripts\build-class.ps1 puts
    # beside its output: out\basic\uas for UAS, out\class\<driver> for the
    # others. The list has MODULE!SYMBOL rows for every flavour and is named
    # <image>.imports for an x86 image, <image>.amd64.imports for an
    # amd64 one (design record 0012, section 11.12). A list here of the same
    # name comes first.
    if ($BootConverter -eq "" -and $kind -eq "PE" -and
        $img.Arch -eq "x86" -and $name -in @("setup.exe", "rdcuwiz.exe", "rdcuinst.exe", "rdcuscr.exe", "rdcufin.exe")) {
        $subsystem = if ($name -in @("rdcuinst.exe", "rdcuscr.exe")) { 3 } else { 2 }
        $major, $minor = if ($imageScope -ne "98-up" -and $name -in @("setup.exe", "rdcuinst.exe", "rdcuscr.exe")) {
            3, 10
        } else {
            4, 0
        }
        if ($img.Subsystem -ne $subsystem -or $img.SubsystemMajor -ne $major -or $img.SubsystemMinor -ne $minor) {
            $failures.Add("${bin}: the $imageScope x86 installer requires subsystem $subsystem version $major.$minor.")
        }
    }
    if ($BootConverter -eq "" -and $name -eq "rdcutr32.exe" -and
        ($img.Arch -ne "x86" -or $img.Subsystem -ne 2 -or
         $img.SubsystemMajor -ne 4 -or $img.SubsystemMinor -ne 0)) {
        $failures.Add("${bin}: RDCUTR32.EXE requires x86 Windows subsystem version 4.0.")
    }
    if ($BootConverter -eq "" -and $name -in $earlyNames) {
        $earlyName = $name.ToUpperInvariant()
        if ($imageScope -eq "98-up") {
            $failures.Add("${bin}: $earlyName belongs to the full and noboot scopes.")
        } elseif ($img.Arch -ne "x86" -or $img.Subsystem -ne 2 -or
                  $img.SubsystemMajor -ne 3 -or $img.SubsystemMinor -ne 10 -or
                  $img.OsMajor -ne 3 -or $img.OsMinor -ne 10) {
            $failures.Add("${bin}: $earlyName requires x86 Windows subsystem and OS version 3.10.")
        }
    }
    $classRows = $null
    if (-not (Test-Path -LiteralPath $list -PathType Leaf) -and ($img.Arch -eq "x86" -or $img.Arch -eq "amd64")) {
        $classTail = if ($img.Arch -eq "amd64") { ".amd64.imports" } else { ".imports" }
        $fdListDir = if ($name -eq "rdcuas.sys") { "out\basic\uas" } else { "out\class\*" }
        $classLists = @(Get-ChildItem -Path (Join-Path $Root "$fdListDir\$([System.IO.Path]::GetFileNameWithoutExtension($name))$classTail") -File -ErrorAction SilentlyContinue)
        if ($classLists.Count -eq 1) {
            $list = $classLists[0].FullName
            $classRows = @([System.IO.File]::ReadAllLines($list) | ForEach-Object { if ($_.Trim() -eq "" -or $_.Trim().StartsWith("#")) { $_ } else { "$($_.Trim()) all" } })
        }
    }
    if (-not (Test-Path -LiteralPath $list -PathType Leaf)) {
        $failures.Add("${bin}: no import list at $list.")
        continue
    }
    try {
        $allowed = Read-AllowList $(if ($null -ne $classRows) { $classRows } else { [System.IO.File]::ReadAllLines($list) }) $list $Flavour
        if ($imageScope -eq "98-up" -and $BootConverter -eq "" -and $img.Arch -eq "x86" -and
            $name -in @("setup.exe", "rdcuwiz.exe", "rdcuinst.exe", "rdcuscr.exe")) {
            $native = Join-Path $ListDir "installer-98-up-x86.allow"
            $allowed.UnionWith((Read-AllowList ([IO.File]::ReadAllLines($native)) $native $Flavour))
        }
    } catch {
        $failures.Add("$($_.Exception.Message)")
        continue
    }
    $outside = @($unique | Where-Object { -not $allowed.Contains($_) })
    if ($outside.Count -gt 0) {
        foreach ($imp in $outside) {
            $failures.Add("${bin}: imports $(Get-LeServiceLabel $imp), which $([System.IO.Path]::GetFileName($list)) does not allow for flavour $Flavour.")
        }
    } else {
        $what = if ($kind -eq "LE") { "service calls" } else { "imports" }
        Write-Ok ("{0} ({1}): {2} {3}, each in its list" -f $bin, $img.Arch, $unique.Count, $what)
    }
}

if ($failures.Count -gt 0) {
    Write-Err "import check:"
    foreach ($f in $failures) { Write-Host "  $f" }
    exit 1
}
if ($Report) { exit 0 }
Write-Ok ("import check: {0} binaries within their lists" -f $Path.Count)
exit 0
