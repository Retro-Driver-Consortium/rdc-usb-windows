# pe-fixture.psm1 - builds small images in memory for the import check's
# self-tests. Import it with Import-Module (a module, not a script to
# dot-source, for the reason scripts\common.psm1 gives).
#
# The images are made at run time rather than tracked: the repository tracks
# no binary (AGENTS.md), and an image built from the bytes below says exactly
# what it imports or calls. They carry headers and the tables the import
# check reads, and nothing a loader would run.

Set-StrictMode -Version 2.0

function Set-U16 { param([byte[]]$B, [int]$O, [long]$V) $B[$O] = [byte]($V -band 0xFF); $B[$O + 1] = [byte](($V -shr 8) -band 0xFF) }
function Set-U32 { param([byte[]]$B, [int]$O, [long]$V) for ($k = 0; $k -lt 4; $k++) { $B[$O + $k] = [byte](($V -shr (8 * $k)) -band 0xFF) } }
function Set-Ascii { param([byte[]]$B, [int]$O, [string]$S) $a = [System.Text.Encoding]::ASCII.GetBytes($S); [Array]::Copy($a, 0, $B, $O, $a.Length) }

function New-PeFixture {
    # $Imports and $DelayImports: arrays of @{ Module = "x.dll"; Names = @(...) },
    # a name "#n" being an import by ordinal n.
    #
    # The tables are laid out in one block of 0x1000 bytes at RVA 0x1000, in
    # the order the descriptors, the delay descriptors, then each module's
    # lookup table, address table and name. The switches bend that layout into
    # the shapes the reader must handle or refuse:
    #   -Lead n         the first table starts n bytes into the block
    #   -Split n        the block is two sections, adjacent in memory at n,
    #                   with -Gap bytes of zeros between them in the file
    #   -HeaderName     the first module's name is placed in the headers
    #   -NoOft          no OriginalFirstThunk: the names are in FirstThunk
    #   -Bound          as -NoOft, with the time stamp of a bound image
    #   -ImportDirSize  the import directory's size, in place of the true one
    #   -NarrowOrdinal  an ordinal thunk of a PE32+ image flagged at bit 31,
    #                   as a PE32 image flags it, not at bit 63
    #   -DelayVa        the delay descriptors in the old form: attribute bit
    #                   0 clear, their fields and the name thunks virtual
    #                   addresses rather than RVAs
    param(
        [ValidateSet("x86", "amd64")][string]$Arch,
        [object[]]$Imports = @(),
        [object[]]$DelayImports = @(),
        [int]$Lead = 0,
        [int]$Split = 0,
        [int]$Gap = 0x200,
        [switch]$HeaderName,
        [switch]$NoOft,
        [switch]$Bound,
        [int]$ImportDirSize = -1,
        [switch]$NarrowOrdinal,
        [switch]$DelayVa
    )
    $wide = $Arch -eq "amd64"
    $thunk = if ($wide) { 8 } else { 4 }
    $secRva = 0x1000
    $hdrSize = 0x200
    $blockSize = 0x1000
    $blk = New-Object byte[] $blockSize
    $imageBase = 0x10000

    $script:fixturePos = $Lead
    $alloc = {
        param([int]$Size)
        $at = $script:fixturePos
        $script:fixturePos = ($at + $Size + 7) -band (-bnot 7)
        if ($script:fixturePos -gt $blockSize) { throw "fixture block overflow" }
        return $at
    }
    $putThunks = {
        param([string[]]$Names, [int]$TableAt, [long]$Bias)
        for ($i = 0; $i -lt $Names.Count; $i++) {
            $o = $TableAt + $i * $thunk
            if ($Names[$i] -match '^#(\d+)$') {
                Set-U16 $blk $o ([long]$Matches[1])
                # The ordinal flag is the top bit of the thunk.
                if ($wide -and -not $NarrowOrdinal) { $blk[$o + 7] = 0x80 } else { $blk[$o + 3] = 0x80 }
            } else {
                $hn = & $alloc (2 + $Names[$i].Length + 1)
                Set-Ascii $blk ($hn + 2) $Names[$i]
                Set-U32 $blk $o ($Bias + $secRva + $hn)
            }
        }
    }
    $putModule = {
        param($Entry, [long]$Bias = 0)
        $names = @($Entry.Names)
        $ilt = & $alloc (($names.Count + 1) * $thunk)
        $iat = & $alloc (($names.Count + 1) * $thunk)
        $nm = & $alloc ($Entry.Module.Length + 1)
        Set-Ascii $blk $nm $Entry.Module
        & $putThunks $names $ilt $Bias
        & $putThunks $names $iat $Bias
        return @{ Ilt = $ilt; Iat = $iat; Name = $nm }
    }

    $desc = & $alloc ((@($Imports).Count + 1) * 20)
    $delay = if (@($DelayImports).Count -gt 0) { & $alloc ((@($DelayImports).Count + 1) * 32) } else { -1 }
    $headerNameRva = 0x1C0
    for ($i = 0; $i -lt @($Imports).Count; $i++) {
        $m = & $putModule $Imports[$i]
        $d = $desc + 20 * $i
        if (-not ($NoOft -or $Bound)) { Set-U32 $blk $d ($secRva + $m.Ilt) }
        if ($Bound) { Set-U32 $blk ($d + 4) 0xFFFFFFFF }
        $nameRva = $secRva + $m.Name
        if ($HeaderName -and $i -eq 0) { $nameRva = $headerNameRva }
        Set-U32 $blk ($d + 12) $nameRva
        Set-U32 $blk ($d + 16) ($secRva + $m.Iat)
    }
    $delayBias = if ($DelayVa) { [long]$imageBase } else { [long]0 }
    for ($i = 0; $i -lt @($DelayImports).Count; $i++) {
        $m = & $putModule $DelayImports[$i] $delayBias
        $handle = & $alloc $thunk
        $d = $delay + 32 * $i
        Set-U32 $blk $d $(if ($DelayVa) { 0 } else { 1 })
        Set-U32 $blk ($d + 4) ($delayBias + $secRva + $m.Name)
        Set-U32 $blk ($d + 8) ($delayBias + $secRva + $handle)
        Set-U32 $blk ($d + 12) ($delayBias + $secRva + $m.Iat)
        Set-U32 $blk ($d + 16) ($delayBias + $secRva + $m.Ilt)
    }

    $nSec = if ($Split -gt 0) { 2 } else { 1 }
    $fileSize = $hdrSize + $blockSize + $(if ($Split -gt 0) { $Gap } else { 0 })
    $img = New-Object byte[] $fileSize
    if ($Split -gt 0) {
        [Array]::Copy($blk, 0, $img, $hdrSize, $Split)
        [Array]::Copy($blk, $Split, $img, $hdrSize + $Split + $Gap, $blockSize - $Split)
    } else {
        [Array]::Copy($blk, 0, $img, $hdrSize, $blockSize)
    }
    if ($HeaderName -and @($Imports).Count -gt 0) { Set-Ascii $img $headerNameRva $Imports[0].Module }

    # MZ header, then the PE signature at 0x40.
    Set-Ascii $img 0 "MZ"
    Set-U32 $img 0x3C 0x40
    Set-Ascii $img 0x40 "PE"
    $coff = 0x44
    $optSize = if ($wide) { 240 } else { 224 }
    Set-U16 $img $coff $(if ($wide) { 0x8664 } else { 0x014C })
    Set-U16 $img ($coff + 2) $nSec
    Set-U16 $img ($coff + 16) $optSize
    Set-U16 $img ($coff + 18) $(if ($wide) { 0x0022 } else { 0x0102 })
    $opt = $coff + 20
    Set-U16 $img $opt $(if ($wide) { 0x20B } else { 0x10B })
    if ($wide) { Set-U32 $img ($opt + 24) $imageBase } else { Set-U32 $img ($opt + 28) $imageBase }
    # Section and file alignment both 0x200, so that a split may fall on any
    # 0x200 boundary of the block.
    Set-U32 $img ($opt + 32) 0x200
    Set-U32 $img ($opt + 36) 0x200
    Set-U32 $img ($opt + 56) ($secRva + $blockSize)
    Set-U32 $img ($opt + 60) $hdrSize
    Set-U16 $img ($opt + 68) 1
    $nDir = if ($wide) { $opt + 108 } else { $opt + 92 }
    Set-U32 $img $nDir 16
    if (@($Imports).Count -gt 0) {
        Set-U32 $img ($nDir + 4 + 8) ($secRva + $desc)
        $size = if ($ImportDirSize -ge 0) { $ImportDirSize } else { (@($Imports).Count + 1) * 20 }
        Set-U32 $img ($nDir + 4 + 12) $size
    }
    if ($delay -ge 0) {
        Set-U32 $img ($nDir + 4 + 13 * 8) ($secRva + $delay)
        Set-U32 $img ($nDir + 4 + 13 * 8 + 4) ((@($DelayImports).Count + 1) * 32)
    }
    $sec = $opt + $optSize
    # Each section: its start in the block, its length, its file offset.
    $parts = New-Object System.Collections.ArrayList
    if ($Split -gt 0) {
        [void]$parts.Add([int[]]@(0, $Split, $hdrSize))
        [void]$parts.Add([int[]]@($Split, ($blockSize - $Split), ($hdrSize + $Split + $Gap)))
    } else {
        [void]$parts.Add([int[]]@(0, $blockSize, $hdrSize))
    }
    foreach ($p in $parts) {
        Set-Ascii $img $sec ".idata"
        Set-U32 $img ($sec + 8) $p[1]
        Set-U32 $img ($sec + 12) ($secRva + $p[0])
        Set-U32 $img ($sec + 16) $p[1]
        Set-U32 $img ($sec + 20) $p[2]
        Set-U32 $img ($sec + 36) 0xC0000040
        $sec += 40
    }
    return ,$img
}

function Set-PeSectionField {
    # Rewrites one field of one section header (Index from 0): VirtualSize,
    # VirtualAddress, SizeOfRawData or PointerToRawData.
    param([byte[]]$Image, [int]$Index, [ValidateSet("VirtualSize", "VirtualAddress", "SizeOfRawData", "PointerToRawData")][string]$Field, [long]$Value)
    $coff = [BitConverter]::ToInt32($Image, 0x3C) + 4
    $sec = $coff + 20 + [BitConverter]::ToUInt16($Image, $coff + 16) + 40 * $Index
    $at = @{ VirtualSize = 8; VirtualAddress = 12; SizeOfRawData = 16; PointerToRawData = 20 }[$Field]
    Set-U32 $Image ($sec + $at) $Value
}

function New-LeFixture {
    # An MZ stub whose new header is LE, the shape of a VxD's: a code object
    # (readable, executable, 32-bit) of -CodePages pages, then a data object
    # (readable, writable, not executable) of one.
    #   -Services       @(@{ Device; Service; Jump }) called from the code
    #   -DataServices   the same bytes placed in the data object
    #   -FixedService   a CD 20 in the code whose dword a 32-bit fixup
    #                   rewrites, so it is an address, not a call
    #   -FixupObject    the object that fixup targets (2, the data object)
    #   -FixupFlags     its target flags byte (0: internal, 8-bit object,
    #                   16-bit offset)
    #   -StraddleService  a call placed across the code object's first page
    #                   boundary (needs -CodePages 2)
    #   -CodePages      the code object's pages
    #   -CodePageType   the page map's type for the first code page (0 a
    #                   file page)
    #   -ImportModules  the LE import module count
    param(
        [object[]]$Services = @(),
        [object[]]$DataServices = @(),
        [object]$FixedService = $null,
        [int]$FixupObject = 2,
        [int]$FixupFlags = 0,
        [object]$StraddleService = $null,
        [int]$CodePages = 1,
        [int]$CodePageType = 0,
        [int]$ImportModules = 0
    )
    $le = 0x80
    $pageSize = 0x1000
    $dataPages = 0x400
    $nPages = $CodePages + 1
    $img = New-Object byte[] ($dataPages + $nPages * $pageSize)
    Set-Ascii $img 0 "MZ"
    Set-U32 $img 0x3C $le
    Set-Ascii $img $le "LE"
    Set-U16 $img ($le + 0x08) 2          # 80386
    Set-U16 $img ($le + 0x0A) 4          # Windows 386
    Set-U32 $img ($le + 0x14) $nPages
    Set-U32 $img ($le + 0x28) $pageSize
    Set-U32 $img ($le + 0x2C) $pageSize  # bytes on the last page
    $objTab = 0xC4
    Set-U32 $img ($le + 0x40) $objTab
    Set-U32 $img ($le + 0x44) 2
    $pageMap = $objTab + 48
    Set-U32 $img ($le + 0x48) $pageMap
    $fixPages = $pageMap + 4 * $nPages
    $fixRecs = $fixPages + 4 * ($nPages + 1)
    Set-U32 $img ($le + 0x68) $fixPages
    Set-U32 $img ($le + 0x6C) $fixRecs
    Set-U32 $img ($le + 0x74) $ImportModules
    Set-U32 $img ($le + 0x80) $dataPages

    # The objects: code at 1 (pages 1 to CodePages), data at 2 (the last).
    $o = $le + $objTab
    Set-U32 $img $o ($CodePages * $pageSize); Set-U32 $img ($o + 8) 0x2005; Set-U32 $img ($o + 12) 1; Set-U32 $img ($o + 16) $CodePages
    $o += 24
    Set-U32 $img $o $pageSize; Set-U32 $img ($o + 8) 0x2003; Set-U32 $img ($o + 12) $nPages; Set-U32 $img ($o + 16) 1
    # The page map: page n is data page n.
    $m = $le + $pageMap
    for ($p = 1; $p -le $nPages; $p++) { $img[$m + 4 * ($p - 1) + 2] = [byte]$p }
    $img[$m + 3] = [byte]$CodePageType

    $put = {
        param([int]$At, $Svc)
        $img[$At] = 0xCD; $img[$At + 1] = 0x20
        $word = [long]$Svc.Service
        if ($Svc.ContainsKey("Jump") -and $Svc.Jump) { $word = $word -bor 0x8000 }
        Set-U16 $img ($At + 2) $word
        Set-U16 $img ($At + 4) ([long]$Svc.Device)
    }
    $code = $dataPages
    $at = $code
    foreach ($s in $Services) { & $put $at $s; $at += 6 }
    $img[$at] = 0xC3; $at++
    $fixups = @()
    if ($null -ne $FixedService) {
        & $put $at $FixedService
        # A 32-bit offset fixup (type 7) at the dword, to offset 0 of
        # -FixupObject.
        $off = $at + 2 - $code
        $fixups += [byte[]](0x07, ($FixupFlags -band 0xFF), ($off -band 0xFF), (($off -shr 8) -band 0xFF), ($FixupObject -band 0xFF), 0x00, 0x00)
        $at += 6
    }
    if ($null -ne $StraddleService) { & $put ($code + $pageSize - 3) $StraddleService }
    $at = $code + $CodePages * $pageSize
    foreach ($s in $DataServices) { & $put $at $s; $at += 6 }

    # The fixups are all on the first page.
    $recs = @()
    foreach ($f in $fixups) { $recs += $f }
    Set-U32 $img ($le + $fixPages) 0
    for ($p = 1; $p -le $nPages; $p++) { Set-U32 $img ($le + $fixPages + 4 * $p) $recs.Count }
    for ($i = 0; $i -lt $recs.Count; $i++) { $img[$le + $fixRecs + $i] = $recs[$i] }
    if ($le + $fixRecs + $recs.Count -gt $dataPages) { throw "fixture LE tables overflow" }
    return ,$img
}

function New-NeFixture {
    # A 16-bit Windows (NE) image: an MZ stub, the NE header, one segment that
    # carries relocations, and its relocation records, one per import, each
    # @{ Module = "KERNEL"; Ordinal = 3 } or @{ Module = "USER"; Name = "X" }.
    # With no imports, an NE header alone. -CutAt cuts the image to that many
    # bytes (a truncated image).
    param([object[]]$Imports = @(), [int]$CutAt = 0)
    if ($Imports.Count -eq 0) {
        $img = New-Object byte[] 0x100
        Set-Ascii $img 0 "MZ"
        Set-U32 $img 0x3C 0x40
        Set-Ascii $img 0x40 "NE"
        return ,$img
    }
    $mods = @()
    foreach ($i in $Imports) { if ($mods -notcontains $i.Module) { $mods += $i.Module } }
    $img = New-Object byte[] 0x400
    Set-Ascii $img 0 "MZ"
    Set-U32 $img 0x3C 0x40
    $ne = 0x40
    Set-Ascii $img $ne "NE"
    Set-U16 $img ($ne + 0x1C) 1                 # one segment
    Set-U16 $img ($ne + 0x1E) $mods.Count       # modules referenced
    Set-U16 $img ($ne + 0x22) 0x40              # the segment table
    Set-U16 $img ($ne + 0x28) 0x48              # the module-reference table
    Set-U16 $img ($ne + 0x2A) 0x60              # the imported-names table
    Set-U16 $img ($ne + 0x32) 4                 # sectors of 16 bytes
    $img[$ne + 0x36] = 2                        # Windows
    # The imported-names table: a zero byte, then length-prefixed names.
    $at = 1
    $names = @{}
    foreach ($m in $mods + @($Imports | Where-Object { $_.ContainsKey("Name") } | ForEach-Object { $_.Name })) {
        if (-not $names.ContainsKey($m)) {
            $names[$m] = $at
            $img[$ne + 0x60 + $at] = [byte]$m.Length
            Set-Ascii $img ($ne + 0x60 + $at + 1) $m
            $at += 1 + $m.Length
        }
    }
    for ($k = 0; $k -lt $mods.Count; $k++) { Set-U16 $img ($ne + 0x48 + 2 * $k) $names[$mods[$k]] }
    # The segment: 16 bytes of data at 0x200 (sector 0x20), with relocations.
    Set-U16 $img ($ne + 0x40) 0x20
    Set-U16 $img ($ne + 0x42) 0x10
    Set-U16 $img ($ne + 0x44) 0x0100
    Set-U16 $img ($ne + 0x46) 0x10
    $r = 0x210
    Set-U16 $img $r $Imports.Count
    $r += 2
    foreach ($i in $Imports) {
        $img[$r] = 3                            # a far pointer
        $mi = [Array]::IndexOf($mods, $i.Module) + 1
        if ($i.ContainsKey("Name")) {
            $img[$r + 1] = 2
            Set-U16 $img ($r + 4) $mi
            Set-U16 $img ($r + 6) $names[$i.Name]
        } else {
            $img[$r + 1] = 1
            Set-U16 $img ($r + 4) $mi
            Set-U16 $img ($r + 6) $i.Ordinal
        }
        $r += 8
    }
    if ($CutAt -gt 0) {
        $cut = New-Object byte[] $CutAt
        [Array]::Copy($img, $cut, $CutAt)
        return ,$cut
    }
    return ,$img
}

Export-ModuleMember -Function Set-U16, Set-U32, Set-Ascii, New-PeFixture, Set-PeSectionField, New-LeFixture, New-NeFixture
