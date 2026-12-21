# arrival-sha.psm1 - what scripts\check-arrival-sha.ps1 and
# scripts\refresh-arrival-sha.ps1 share: the arrival manifests found, each
# read into its rows, and a file's SHA-256 (roadmap question 540).
#
# An arrival manifest is a tracked file named ARRIVAL*.tsv anywhere in the
# tree (src\wdm\ARRIVAL.tsv, src\wdm\ARRIVAL-mark.tsv, src\wdm\cm\ARRIVAL.tsv
# and the others the arrival scripts write): ASCII, CRLF, TAB-separated, a
# header line first naming the columns. Two columns are read here, file_here
# (the file's path from the root of the tree, with forward slashes) and
# sha256_here (its SHA-256, 64 lower-case hex digits); every other column is
# the arrival's record and is carried as it is.
#
# Containment: a manifest and every file it lists are read, and a manifest
# is written, only through ordinary folders and files of the tree. A path
# with an empty, "." or ".." part, a rooted path or a backslash is refused,
# and so is a path any part of which, from the root of the tree down, is a
# reparse point (a junction, a symbolic link or another): git and .NET both
# follow one, so a junction inside the tree could otherwise have a file
# outside it read, hashed or written over.
#
# Fail-safe: every folder that is a reparse point (a junction, a symbolic
# link or a mount point), .gitignore'd ones apart, fails the check, wherever
# it is in the tree and whatever git lists through it or this session can
# open. A session Windows does not trust to follow mount points (a program
# started by the ssh service, for one) can neither open such a folder nor
# have git list through it, so a manifest or file planted behind it would go
# unseen; Get-UnverifiableReparsePoints names each one, and the check and the
# refresh stop on it, the same on every machine.

Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1")

function Get-ArrivalManifests {
    # The manifests among the source files (common.psm1, Get-SourceFiles), so
    # that one not yet added is read too and one .gitignore excludes is not.
    param([string]$Root)
    $out = New-Object System.Collections.Generic.List[string]
    foreach ($rel in (Get-SourceFiles $Root)) {
        $leaf = $rel.Substring($rel.LastIndexOf("/") + 1)
        if ($leaf -like "ARRIVAL*.tsv") { $out.Add($rel) }
    }
    $a = $out.ToArray()
    [System.Array]::Sort($a, [System.StringComparer]::Ordinal)
    return ,$a
}

function Get-UnverifiableReparsePoints {
    # The folders of the tree that are reparse points (a junction, a symbolic
    # link or a mount point), one fault line each. Every one fails, whatever
    # git lists or this session can open: a session Windows does not trust to
    # follow mount points can neither open one nor have git list through it,
    # and a link can hold another. The repository uses none. A reparse point
    # that .gitignore excludes is not a fault (Get-SourceFiles skips it too).
    # The .git folder is not walked and a reparse point is not entered.
    param([string]$Root)
    $faults = New-Object System.Collections.Generic.List[string]
    $stack = New-Object System.Collections.Generic.Stack[string]
    $stack.Push($Root)
    while ($stack.Count -gt 0) {
        $dir = $stack.Pop()
        try {
            $subs = @([System.IO.Directory]::GetDirectories($dir))
        } catch {
            $rel = $dir.Substring($Root.Length).TrimStart("\", "/").Replace("\", "/")
            $faults.Add("  ${rel}: a folder that cannot be opened ($($_.Exception.Message)); it cannot be verified")
            continue
        }
        foreach ($sub in $subs) {
            $name = [System.IO.Path]::GetFileName($sub)
            if ($dir -eq $Root -and $name -eq ".git") { continue }
            $rel = $sub.Substring($Root.Length).TrimStart("\", "/").Replace("\", "/")
            $attr = [System.IO.File]::GetAttributes($sub)
            if (($attr -band [System.IO.FileAttributes]::ReparsePoint) -eq 0) {
                $stack.Push($sub)
                continue
            }
            & git -C $Root check-ignore -q -- $rel 2>$null
            if ($LASTEXITCODE -eq 0) { continue }
            $faults.Add("  ${rel}: a reparse point (a junction or a link); what is behind it cannot be verified, so the tree is refused")
        }
    }
    return ,$faults.ToArray()
}

function Get-Sha256Hex {
    param([byte[]]$Bytes)
    $sha = [System.Security.Cryptography.SHA256]::Create()
    try {
        return (($sha.ComputeHash($Bytes) | ForEach-Object { $_.ToString("x2") }) -join "")
    } finally {
        $sha.Dispose()
    }
}

function Get-PathFault {
    # Why $Rel, a path from the root of the tree with forward slashes, is not
    # one that stays inside it through ordinary folders, or "" when it is.
    # Parts not yet there are not judged: a missing file is the caller's.
    param([string]$Root, [string]$Rel)
    if ($Rel -eq "" -or [System.IO.Path]::IsPathRooted($Rel) -or $Rel.Contains("\") -or $Rel.Contains(":")) {
        return "'$Rel' is not a path from the root of the tree with forward slashes"
    }
    $parts = $Rel -split "/"
    foreach ($p in $parts) {
        if ($p -eq "" -or $p -eq "." -or $p -eq "..") {
            return "'$Rel' is not a path from the root of the tree with forward slashes (an empty, '.' or '..' part)"
        }
    }
    $at = $Root
    $seenParts = @()
    foreach ($p in $parts) {
        $at = Join-Path $at $p
        $seenParts += $p
        if (-not (Test-Path -LiteralPath $at)) { return "" }
        $attr = [System.IO.File]::GetAttributes($at)
        if (($attr -band [System.IO.FileAttributes]::ReparsePoint) -ne 0) {
            return "'$Rel' passes through a reparse point (a junction or a link) at '$($seenParts -join '/')'; a path is read and written only through ordinary folders inside the tree"
        }
    }
    return ""
}

function Read-ArrivalManifest {
    # Returns @{ Lines; Header; FileCol; ShaCol; Rows; Faults }: Lines the
    # file split at CRLF (the last an empty string after the final CRLF),
    # Rows one entry per row, @{ Line (index into Lines); Fields; File; Sha }.
    # A manifest that cannot be read as the scheme has it gives Faults and no
    # Rows, so that nothing is checked or written from a misread file.
    param([string]$Root, [string]$Rel)
    $r = @{ Lines = @(); Header = @(); FileCol = -1; ShaCol = -1; Rows = @(); Faults = @() }
    $pf = Get-PathFault $Root $Rel
    if ($pf -ne "") { $r.Faults += "${Rel}: the manifest: $pf"; return $r }
    $bytes = [System.IO.File]::ReadAllBytes((Join-Path $Root $Rel))
    foreach ($b in $bytes) {
        if ($b -ge 0x80) { $r.Faults += "${Rel}: a byte of 0x80 or above; a manifest is ASCII"; return $r }
    }
    $text = [System.Text.Encoding]::ASCII.GetString($bytes)
    if ($text -match '(?<!\r)\n' -or $text -match '\r(?!\n)') {
        $r.Faults += "${Rel}: a line ending other than CRLF; a manifest is CRLF"
        return $r
    }
    if (-not $text.EndsWith("`r`n")) {
        $r.Faults += "${Rel}: does not end with CRLF"
        return $r
    }
    $r.Lines = $text -split "`r`n"
    $r.Header = $r.Lines[0] -split "`t"
    # Each column named once: with two of a name, which one is the file or
    # its hash would be a guess.
    $names = @{}
    foreach ($h in $r.Header) {
        if ($names.ContainsKey($h)) {
            $r.Faults += "${Rel}: its header names the column '$h' more than once"
            return $r
        }
        $names[$h] = $true
    }
    $r.FileCol = [array]::IndexOf($r.Header, "file_here")
    $r.ShaCol = [array]::IndexOf($r.Header, "sha256_here")
    if ($r.FileCol -lt 0 -or $r.ShaCol -lt 0) {
        $r.Faults += "${Rel}: its header names no file_here or no sha256_here column"
        return $r
    }
    $rows = @()
    $seen = @{}
    # The last element is the empty string after the final CRLF.
    for ($i = 1; $i -lt $r.Lines.Count - 1; $i++) {
        $line = $r.Lines[$i]
        if ($line -eq "") { $r.Faults += "${Rel}: line $($i + 1) is empty"; continue }
        $fields = $line -split "`t"
        if ($fields.Count -ne $r.Header.Count) {
            $r.Faults += "${Rel}: line $($i + 1) has $($fields.Count) columns, the header $($r.Header.Count)"
            continue
        }
        $file = $fields[$r.FileCol]
        $pf = Get-PathFault $Root $file
        if ($pf -ne "") {
            $r.Faults += "${Rel}: line $($i + 1): $pf"
            continue
        }
        if ($seen.ContainsKey($file)) {
            $r.Faults += "${Rel}: $file is listed twice (lines $($seen[$file] + 1) and $($i + 1))"
            continue
        }
        $seen[$file] = $i
        $rows += ,@{ Line = $i; Fields = $fields; File = $file; Sha = $fields[$r.ShaCol] }
    }
    if ($r.Faults.Count -eq 0) { $r.Rows = $rows }
    return $r
}

Export-ModuleMember -Function Get-ArrivalManifests, Get-UnverifiableReparsePoints, Get-Sha256Hex, Read-ArrivalManifest
