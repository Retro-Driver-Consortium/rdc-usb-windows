# Generate the Tree and Setup icon files from the tracked pixel map.
# Use -SourceDir <xHCI98 xhcitr folder> to transform the source ICOs directly.
# Add -PixelMapOut <file> to save the transformed map for future builds.

[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$OutDir,
    [string]$SourceDir = "",
    [string]$PixelMapOut = ""
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0

$sizes = @(16, 32, 48)
$depths = @(4, 32)
$symbols = "#gcbWm"
$normal = @{ Source = "xhcitr.ico"; Output = "rdcutree.ico"; Mark = 0x00ff00
             Hash = "25b5dc0ebe9d2369d80cfc32742afb852b64c3a91491c3f6d3f8fef57b3eb5c8" }
$attention = @{ Source = "xhcitr-f.ico"; Output = "rdcutree-f.ico"; Mark = 0xff0000
                Hash = "ee586c8573d68134027b970b9fcf7f366043fd3e84e6aa2718603dfe5ee4e719" }
$icons = @($normal, $attention)

function Get-Stride([int]$Width, [int]$Depth) {
    return [int]([Math]::Ceiling($Width * $Depth / 32.0) * 4)
}

function Read-MirroredRows([byte[]]$Ico, [int]$Entry, [int]$Size, [int]$Depth, [int]$Mark) {
    # The pinned ICOs use 40-byte DIB headers, bottom-up XOR and AND planes
    # and, at 4 bits, a 16-entry BGR palette.
    $image = [int][BitConverter]::ToUInt32($Ico, $Entry + 12)
    if ($Ico[$Entry] -ne $Size -or $Ico[$Entry + 1] -ne $Size -or
        [BitConverter]::ToUInt16($Ico, $Entry + 6) -ne $Depth) {
        throw "Unexpected image at ICO directory entry $Entry"
    }
    $palette = $image + 40
    $xor = $palette
    if ($Depth -eq 4) { $xor += 16 * 4 }
    $xorStride = Get-Stride $Size $Depth
    $andStride = Get-Stride $Size 1
    $and = $xor + $xorStride * $Size

    for ($y = 0; $y -lt $Size; $y++) {
        $row = $Size - 1 - $y
        $pixels = [char[]]::new($Size)
        for ($x = 0; $x -lt $Size; $x++) {
            $mirrorX = $Size - 1 - $x
            $maskByte = $Ico[$and + $row * $andStride + ($x -shr 3)]
            if ($maskByte -band (0x80 -shr ($x % 8))) {
                $pixels[$mirrorX] = '.'
                continue
            }

            $offset = $xor + $row * $xorStride
            if ($Depth -eq 4) {
                $shift = 4 * (1 - ($x % 2))
                $index = ($Ico[$offset + ($x -shr 1)] -shr $shift) -band 15
                $offset = $palette + $index * 4
            } else {
                $offset += $x * 4
            }
            $rgb = [BitConverter]::ToUInt32($Ico, $offset) -band 0xffffff
            $pixels[$mirrorX] = switch ($rgb) {
                0x000000 { '#' }
                0x808080 { 'g' }
                0x0000ff { 'c' }
                0x00ffff { 'b' }
                0xffffff {
                    # Only the root's white pixels lie in the leftmost
                    # five columns of the source's 16-pixel grid.
                    if ($x -ge ($Size * 5 / 16)) { 'b' }
                    elseif ($Size -eq 16) { 'c' }
                    else { 'W' }
                }
                $Mark { 'm' }
                default { throw "Unexpected source colour $rgb at ($x,$y)" }
            }
        }
        -join $pixels
    }
}

function Read-SourceMap([string]$Directory) {
    $map = @{}
    foreach ($icon in $icons) {
        $path = Join-Path $Directory $icon.Source
        $bytes = [IO.File]::ReadAllBytes($path)
        $sha = [Security.Cryptography.SHA256]::Create()
        try { $hash = [BitConverter]::ToString($sha.ComputeHash($bytes)).Replace("-", "") }
        finally { $sha.Dispose() }
        if ($hash -ne $icon.Hash) { throw "$path does not match the xHCI98 3.6.0.0 source hash" }

        $entry = 6
        foreach ($depth in $depths) {
            foreach ($size in $sizes) {
                $rows = @(Read-MirroredRows $bytes $entry $size $depth $icon.Mark)
                if (-not $map.ContainsKey($size)) { $map[$size] = $rows }
                elseif (($map[$size] -join "") -cne ($rows -join "")) {
                    throw "$path has different artwork at ${size}x${size}, $depth bits"
                }
                $entry += 16
            }
        }
    }
    return $map
}

function Read-PixelMap([string]$Path) {
    $rows = @([IO.File]::ReadAllLines($Path) | Where-Object { $_ -ne "" -and -not $_.StartsWith(";") })
    if ($rows.Count -ne 96) { throw "Wrong number of pixel rows in $Path" }
    $map = @{}
    $i = 0
    foreach ($size in $sizes) {
        $map[$size] = $rows[$i..($i + $size - 1)]
        foreach ($row in $map[$size]) {
            if ($row.Length -ne $size -or $row -cmatch "[^.#gcbWm]") {
                throw "Invalid $size-pixel row in ${Path}: $row"
            }
        }
        $i += $size
    }
    return $map
}

function New-IconImage([string[]]$Rows, [int]$Depth, [int]$Mark) {
    $size = $Rows.Count
    $xorStride = Get-Stride $size $Depth
    $andStride = Get-Stride $size 1
    $xor = [byte[]]::new($xorStride * $size)
    $and = [byte[]]::new($andStride * $size)

    # The order matches $symbols. Transparency uses black XOR pixels with
    # the AND bit set. The two icon variants share every index but the mark
    # has a different colour in each palette.
    $palette = @(0x000000, 0x808080, 0x00ffff, 0x0000ff, 0xffffff, $Mark) + (@(0) * 10)
    for ($y = 0; $y -lt $size; $y++) {
        $row = $size - 1 - $y
        for ($x = 0; $x -lt $size; $x++) {
            $pixel = $Rows[$y][$x]
            if ($pixel -eq '.') {
                $i = $row * $andStride + ($x -shr 3)
                $and[$i] = $and[$i] -bor (0x80 -shr ($x % 8))
                continue
            }
            $index = $symbols.IndexOf($pixel)
            if ($Depth -eq 4) {
                $i = $row * $xorStride + ($x -shr 1)
                $xor[$i] = $xor[$i] -bor ($index -shl (4 * (1 - ($x % 2))))
            } else {
                $i = $row * $xorStride + $x * 4
                $rgb = $palette[$index]
                $xor[$i] = $rgb -band 255
                $xor[$i + 1] = ($rgb -shr 8) -band 255
                $xor[$i + 2] = $rgb -shr 16
                $xor[$i + 3] = 255
            }
        }
    }
    $colours = if ($Depth -eq 4) { 16 } else { 0 }
    $ms = [IO.MemoryStream]::new()
    $bw = [IO.BinaryWriter]::new($ms)
    try {
        $bw.Write([uint32]40)
        $bw.Write([int32]$size)
        $bw.Write([int32]($size * 2))
        $bw.Write([uint16]1)
        $bw.Write([uint16]$Depth)
        $bw.Write([uint32]0) # BI_RGB
        $bw.Write([uint32]0) # Size is implicit for BI_RGB.
        $bw.Write([int32]0)
        $bw.Write([int32]0)
        $bw.Write([uint32]$colours)
        $bw.Write([uint32]0)
        for ($i = 0; $i -lt $colours; $i++) { $bw.Write([uint32]$palette[$i]) }
        $bw.Write($xor)
        $bw.Write($and)
        $bw.Flush()
        return , $ms.ToArray()
    } finally {
        $bw.Dispose()
    }
}

function Write-Icon([string]$Path, [hashtable]$Map, [int]$Mark) {
    $images = @(foreach ($depth in $depths) {
        foreach ($size in $sizes) {
            @{ Size = $size; Depth = $depth; Data = (New-IconImage $Map[$size] $depth $Mark) }
        }
    })
    $ms = [IO.MemoryStream]::new()
    $bw = [IO.BinaryWriter]::new($ms)
    try {
        $bw.Write([uint16]0)
        $bw.Write([uint16]1)
        $bw.Write([uint16]$images.Count)
        $offset = 6 + 16 * $images.Count
        foreach ($image in $images) {
            $colours = if ($image.Depth -eq 4) { 16 } else { 0 }
            $bw.Write([byte]$image.Size)
            $bw.Write([byte]$image.Size)
            $bw.Write([byte]$colours)
            $bw.Write([byte]0)
            $bw.Write([uint16]1)
            $bw.Write([uint16]$image.Depth)
            $bw.Write([uint32]$image.Data.Length)
            $bw.Write([uint32]$offset)
            $offset += $image.Data.Length
        }
        foreach ($image in $images) { $bw.Write([byte[]]$image.Data) }
        $bw.Flush()
        [IO.File]::WriteAllBytes($Path, $ms.ToArray())
    } finally {
        $bw.Dispose()
    }
}

if ($PixelMapOut -ne "" -and $SourceDir -eq "") {
    throw "-PixelMapOut requires -SourceDir"
}
$map = if ($SourceDir -ne "") {
    Read-SourceMap (Resolve-Path -LiteralPath $SourceDir).Path
} else {
    Read-PixelMap (Join-Path $PSScriptRoot "icons\tree-icons.txt")
}
if ($PixelMapOut -ne "") {
    $lines = @(foreach ($size in $sizes) {
        "; $size x $size"
        $map[$size]
        ""
    })
    $header = "; Generated by make-icons.ps1 from xHCI98 3.6.0.0 (design record 0123).`r`n" +
              "; . transparent, # black, g grey, c cyan, b blue, W white, m mark.`r`n"
    [IO.File]::WriteAllText($ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($PixelMapOut),
        $header + ($lines -join "`r`n"), [Text.Encoding]::ASCII)
}
$OutDir = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutDir)
[void][IO.Directory]::CreateDirectory($OutDir)
foreach ($icon in $icons) {
    Write-Icon (Join-Path $OutDir $icon.Output) $map $icon.Mark
}
