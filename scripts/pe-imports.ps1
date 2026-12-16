# Shared image readers for check-imports.ps1 and check-no-winwdm-ndis.ps1.

# ---- reading bytes ------------------------------------------------------------

function Read-U8 { param([byte[]]$B, [long]$O) if ($O -lt 0 -or $O + 1 -gt $B.Length) { throw "read past the end of the file at offset $O" }; return [long]$B[[int]$O] }
function Read-U16 { param([byte[]]$B, [long]$O) if ($O -lt 0 -or $O + 2 -gt $B.Length) { throw "read past the end of the file at offset $O" }; return [long][BitConverter]::ToUInt16($B, [int]$O) }
function Read-S16 { param([byte[]]$B, [long]$O) if ($O -lt 0 -or $O + 2 -gt $B.Length) { throw "read past the end of the file at offset $O" }; return [long][BitConverter]::ToInt16($B, [int]$O) }
function Read-U32 { param([byte[]]$B, [long]$O) if ($O -lt 0 -or $O + 4 -gt $B.Length) { throw "read past the end of the file at offset $O" }; return [long][BitConverter]::ToUInt32($B, [int]$O) }
function Read-U64 { param([byte[]]$B, [long]$O) return (Read-U32 $B $O) + (Read-U32 $B ($O + 4)) * [long]4294967296 }

function Get-ImageKind {
    # The signature at e_lfanew names the format. Anything without an MZ
    # header, or with a signature not listed, is "unknown" and fails.
    param([byte[]]$Bytes)
    if ($Bytes.Length -lt 0x40 -or $Bytes[0] -ne 0x4D -or $Bytes[1] -ne 0x5A) { return "unknown" }
    $lfanew = Read-U32 $Bytes 0x3C
    if ($lfanew + 4 -gt $Bytes.Length) { return "unknown" }
    $s0 = $Bytes[$lfanew]; $s1 = $Bytes[$lfanew + 1]
    if ($s0 -eq 0x50 -and $s1 -eq 0x45 -and $Bytes[$lfanew + 2] -eq 0 -and $Bytes[$lfanew + 3] -eq 0) { return "PE" }
    if ($s0 -eq 0x4C -and $s1 -eq 0x45) { return "LE" }
    if ($s0 -eq 0x4C -and $s1 -eq 0x58) { return "LX" }
    if ($s0 -eq 0x4E -and $s1 -eq 0x45) { return "NE" }
    return "unknown"
}

# ---- the PE reader ------------------------------------------------------------

function Read-PeImports {
    # Imports holds "module!symbol" strings, with
    # the module in lower case (the loader matches it without case) and the
    # symbol as written (the loader matches it exactly); an import by ordinal
    # is "module!#n". Delay-loaded imports are read as well, so they are no
    # way around the list.
    #
    # Every value is read by its RVA through the map of what the loader maps:
    # the headers as far as SizeOfHeaders, and each section's file-backed
    # bytes. A table is walked entry by entry through that map, never by
    # adding to a file offset, because two sections adjacent in memory need
    # not be adjacent in the file. A read that leaves the mapped bytes, or
    # lands in a section's zero-filled tail, throws.
    param([byte[]]$Bytes)

    $pe = Read-U32 $Bytes 0x3C
    $coff = $pe + 4
    $machine = Read-U16 $Bytes $coff
    $nSections = Read-U16 $Bytes ($coff + 2)
    $optSize = Read-U16 $Bytes ($coff + 16)
    $opt = $coff + 20
    $magic = Read-U16 $Bytes $opt

    switch ($machine) {
        0x014C { $arch = "x86" }
        0x8664 { $arch = "amd64" }
        default { throw ("machine 0x{0:X4} is neither x86 (0x014C) nor amd64 (0x8664)" -f $machine) }
    }
    if ($magic -eq 0x10B) {
        $wide = $false; $imageBase = Read-U32 $Bytes ($opt + 28); $nDirOff = 92
    } elseif ($magic -eq 0x20B) {
        $wide = $true; $imageBase = Read-U64 $Bytes ($opt + 24); $nDirOff = 108
    } else {
        throw ("optional header magic 0x{0:X4} is neither PE32 nor PE32+" -f $magic)
    }
    # A machine field and a header width that disagree is how a dumper ends
    # up reading the wrong table, so it is refused rather than guessed at.
    if (($arch -eq "amd64") -ne $wide) { throw "machine $arch with a PE32$(if ($wide) { '+' }) optional header" }
    if ($optSize -lt $nDirOff + 4) { throw "the optional header is too short to hold its data directories" }

    $sizeOfImage = Read-U32 $Bytes ($opt + 56)
    $sizeOfHeaders = Read-U32 $Bytes ($opt + 60)
    $nDirs = [Math]::Min((Read-U32 $Bytes ($opt + $nDirOff)), 16)
    if ($nDirOff + 4 + 8 * $nDirs -gt $optSize) { throw "the data directories run past the optional header" }
    $dirBase = $opt + $nDirOff + 4
    $getDir = {
        param([int]$Index)
        if ($Index -ge $nDirs) { return @([long]0, [long]0) }
        return @((Read-U32 $Bytes ($dirBase + 8 * $Index)), (Read-U32 $Bytes ($dirBase + 8 * $Index + 4)))
    }

    $secBase = $opt + $optSize
    if ($nSections -lt 1 -or $nSections -gt 96) { throw "$nSections sections" }
    if ($sizeOfHeaders -gt $Bytes.Length) { throw "SizeOfHeaders runs past the end of the file" }
    if ($secBase + 40 * $nSections -gt $sizeOfHeaders) { throw "the section table runs past SizeOfHeaders" }

    # The regions the loader maps, in RVA order: Rva, VEnd (where the next
    # region may begin), Backed (how many bytes from Rva the file supplies),
    # Off (where in the file they are), Raw (how many bytes the header says
    # the section holds in the file). Every quantity is a [long], so no sum
    # of two 32-bit fields wraps.
    $regions = @(@{ Name = "the headers"; Rva = [long]0; VEnd = $sizeOfHeaders; Backed = $sizeOfHeaders; Off = [long]0; Raw = $sizeOfHeaders })
    $prevEnd = $sizeOfHeaders
    for ($i = 0; $i -lt $nSections; $i++) {
        $s = $secBase + 40 * $i
        $vs = Read-U32 $Bytes ($s + 8)
        $va = Read-U32 $Bytes ($s + 12)
        $raw = Read-U32 $Bytes ($s + 16)
        $ptr = Read-U32 $Bytes ($s + 20)
        $vext = if ($vs -ne 0) { $vs } else { $raw }
        $backed = [Math]::Min($raw, $vext)
        # Sections are in ascending RVA order and do not overlap, as the
        # loader requires; one out of order is refused here as an overlap.
        if ($va -lt $prevEnd) { throw ("section {0} at RVA 0x{1:X} overlaps the headers or the section before it" -f ($i + 1), $va) }
        if ($va + $vext -gt $sizeOfImage) { throw ("section {0} runs past SizeOfImage 0x{1:X}" -f ($i + 1), $sizeOfImage) }
        # The raw extent the header declares is held to the file, not only
        # the part the loader maps: a SizeOfRawData that runs past the end of
        # the file or into another section is a header that does not
        # describe the file. SizeOfRawData rounded up to FileAlignment past
        # VirtualSize, within the file, is the normal case and passes.
        if ($raw -gt 0 -and $ptr + $raw -gt $Bytes.Length) { throw ("section {0}'s raw data (0x{1:X} bytes at 0x{2:X}) runs past the end of the file" -f ($i + 1), $raw, $ptr) }
        if ($raw -gt 0 -and $ptr -lt $sizeOfHeaders) { throw ("section {0}'s raw data overlaps the headers" -f ($i + 1)) }
        foreach ($r in $regions) {
            if ($r.Off -eq 0 -or $raw -eq 0 -or $r.Raw -eq 0) { continue }
            if ($ptr -lt $r.Off + $r.Raw -and $r.Off -lt $ptr + $raw) { throw ("section {0}'s raw data overlaps {1}'s" -f ($i + 1), $r.Name) }
        }
        $regions += ,@{ Name = "section $($i + 1)"; Rva = $va; VEnd = $va + $vext; Backed = $backed; Off = $ptr; Raw = $raw }
        $prevEnd = $va + $vext
    }

    $map = {
        param([long]$Rva, [long]$Size)
        foreach ($r in $regions) {
            if ($Rva -ge $r.Rva -and $Rva -lt $r.VEnd) {
                if ($Rva + $Size -gt $r.VEnd) { throw ("{0} bytes at RVA 0x{1:X} cross the end of {2}" -f $Size, $Rva, $r.Name) }
                if ($Rva + $Size -gt $r.Rva + $r.Backed) { throw ("RVA 0x{0:X} lies in {1}'s zero-filled tail, which the file does not hold" -f $Rva, $r.Name) }
                return $r.Off + ($Rva - $r.Rva)
            }
        }
        throw ("RVA 0x{0:X} lies in no section" -f $Rva)
    }
    $rd32 = { param([long]$Rva) return Read-U32 $Bytes (& $map $Rva 4) }
    $readName = {
        param([long]$Rva)
        $sb = New-Object System.Text.StringBuilder
        for ($k = 0; ; $k++) {
            if ($k -gt 1024) { throw ("name at RVA 0x{0:X} is over 1024 bytes" -f $Rva) }
            $c = $Bytes[(& $map ($Rva + $k) 1)]
            if ($c -eq 0) { break }
            if ($c -lt 0x21 -or $c -gt 0x7E) { throw ("byte 0x{0:X2} in a name at RVA 0x{1:X}" -f $c, $Rva) }
            [void]$sb.Append([char]$c)
        }
        if ($sb.Length -eq 0) { throw ("empty name at RVA 0x{0:X}" -f $Rva) }
        return $sb.ToString()
    }
    # Every quantity is held as a [long] read from two 32-bit halves: Windows
    # PowerShell 5.1 reads a hex literal with the top bit set as a negative
    # number, so a 64-bit mask written in hex would not mean what it says.
    $bit31 = [long]2147483648
    $low31 = [long]2147483647
    $high16 = [long]4294901760
    $readThunks = {
        param([string]$Module, [long]$Rva, [long]$Bias)
        $out = @()
        $step = if ($wide) { 8 } else { 4 }
        for ($n = 0; ; $n++) {
            if ($n -gt 65535) { throw "$Module has an unterminated thunk table" }
            $at = $Rva + $n * $step
            $low = & $rd32 $at
            $high = if ($wide) { & $rd32 ($at + 4) } else { [long]0 }
            if ($low -eq 0 -and $high -eq 0) { break }
            $byOrdinal = if ($wide) { ($high -band $bit31) -ne 0 } else { ($low -band $bit31) -ne 0 }
            if ($byOrdinal) {
                # The bits between the flag and the 16-bit ordinal are
                # reserved; set, they mean the entry is not what it seems.
                $reserved = if ($wide) { ($high -band $low31) -ne 0 -or ($low -band $high16) -ne 0 } else { ($low -band $low31 -band $high16) -ne 0 }
                if ($reserved) { throw ("{0}: thunk {1} at RVA 0x{2:X} sets reserved bits of an ordinal entry" -f $Module, $n, $at) }
                $out += ("{0}!#{1}" -f $Module, ($low -band 0xFFFF))
            } else {
                if ($wide -and $Bias -eq 0 -and ($high -ne 0 -or ($low -band $bit31) -ne 0)) {
                    throw ("{0}: thunk {1} at RVA 0x{2:X} is no hint/name RVA (a bound address?)" -f $Module, $n, $at)
                }
                $hintName = ($low + $high * [long]4294967296) - $Bias
                if ($hintName -le 0) { throw ("{0}: thunk {1} at RVA 0x{2:X} points below the image" -f $Module, $n, $at) }
                [void](& $map $hintName 2)
                $out += ("{0}!{1}" -f $Module, (& $readName ($hintName + 2)))
            }
        }
        return ,$out
    }

    $imports = @()
    $modules = @()
    $imp = & $getDir 1
    if ($imp[0] -ne 0) {
        # The loader walks to the null descriptor whatever the size says; the
        # size is held to cover that walk, so a table that claims less than it
        # holds is refused rather than read short.
        if ($imp[1] -lt 20) { throw ("the import directory at RVA 0x{0:X} has a size of {1}, less than one descriptor" -f $imp[0], $imp[1]) }
        $max = [Math]::Floor($imp[1] / 20)
        for ($n = 0; ; $n++) {
            if ($n -ge $max) { throw ("the import directory's {0} bytes end before its null descriptor" -f $imp[1]) }
            $e = $imp[0] + 20 * $n
            $oft = & $rd32 $e
            $stamp = & $rd32 ($e + 4)
            $nameRva = & $rd32 ($e + 12)
            $ft = & $rd32 ($e + 16)
            if ($nameRva -eq 0) { break }
            $module = (& $readName $nameRva).ToLowerInvariant()
            $modules += $module
            if ($oft -ne 0) {
                $lookup = $oft
            } else {
                # With no OriginalFirstThunk the names are in FirstThunk alone,
                # and a bound image has written addresses over them: a nonzero
                # time stamp says it was bound (-1 the new way, through the
                # bound import directory). An address read as a thunk would
                # name an ordinal or a string nobody imports.
                if ($stamp -ne 0) { throw "$module is bound and has no OriginalFirstThunk, so the names it imports cannot be read" }
                $lookup = $ft
            }
            if ($lookup -eq 0) { throw "$module has no thunk table" }
            $imports += & $readThunks $module $lookup ([long]0)
        }
    }
    $delay = & $getDir 13
    if ($delay[0] -ne 0) {
        if ($delay[1] -lt 32) { throw ("the delay import directory at RVA 0x{0:X} has a size of {1}, less than one descriptor" -f $delay[0], $delay[1]) }
        $max = [Math]::Floor($delay[1] / 32)
        for ($n = 0; ; $n++) {
            if ($n -ge $max) { throw ("the delay import directory's {0} bytes end before its null descriptor" -f $delay[1]) }
            $e = $delay[0] + 32 * $n
            $attrs = & $rd32 $e
            $nameRva = & $rd32 ($e + 4)
            $intRva = & $rd32 ($e + 16)
            if ($nameRva -eq 0) { break }
            # Attribute bit 0 clear is the old form, whose fields are virtual
            # addresses rather than RVAs; it exists only for 32-bit images.
            if (($attrs -band 1) -eq 0) {
                if ($wide) { throw "an old-form delay import descriptor in a PE32+ image" }
                $bias = $imageBase
            } else {
                $bias = [long]0
            }
            if ($nameRva -le $bias -or $intRva -le $bias) { throw "a delay import descriptor points below the image" }
            $module = (& $readName ($nameRva - $bias)).ToLowerInvariant()
            $modules += $module
            $imports += & $readThunks $module ($intRva - $bias) $bias
        }
    }
    return @{ Arch = $arch; Imports = $imports; Modules = $modules; Notes = @();
              SectionAlignment = Read-U32 $Bytes ($opt + 32);
              FileAlignment = Read-U32 $Bytes ($opt + 36);
              OsMajor = Read-U16 $Bytes ($opt + 40);
              OsMinor = Read-U16 $Bytes ($opt + 42);
              SubsystemMajor = Read-U16 $Bytes ($opt + 48);
              SubsystemMinor = Read-U16 $Bytes ($opt + 50);
              Subsystem = Read-U16 $Bytes ($opt + 68) }
}
