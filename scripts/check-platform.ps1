# check-platform.ps1 - the platform check (design record 0025, section 8): no
# driver asks the WDM version for what it does not say. Every mention of
# IoIsWdmVersionAvailable in the C sources and headers under src\ is a row of
# scripts\platform\wdm-version.allow, by its file, its arguments and how often.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\check-platform.ps1
#       [-Root <tree>] [-Allow <list>]
#
# Why: the answer is a level, not a kernel and not a version of Windows.
# rdc-winwdm's hosts answer 1.10 on NT 3.1 to 4.0 and 1.0 on Windows 95, and
# may be told to answer less; a driver that takes (1, 0x10) for Windows 2000
# or for the NT kernel is then misled. Which kernel is asked of rdcuplat.h
# (RdcuPlatIsVmm, RdcuPlatIsNt); what a system offers, of the thing itself.
# The uses that were here before are listed, each to go when its image is
# converted (the record's section 9), so a new use fails and a use taken out
# must leave the list with it.
#
# How a file is read: lines spliced as the compiler splices them, comments
# left out, then every identifier IoIsWdmVersionAvailable. One followed by
# an argument list is keyed by it, spaces left out, as (1,0x10); one that is
# not (a pointer taken, a macro made of it) is keyed "named"; a string that
# holds the name (a lookup by it), literals next to each other joined and
# numeric escapes decoded first, is keyed "string". Another spelling of the
# same arguments is another key, so it is not in the list either.
#
# A row:  <file> | <key> | <count> | <class> | <what is asked>
# the file relative to the tree with forward slashes; the class one of
#   platform  which kernel: goes to rdcuplat.h
#   which     which Windows, where the kernel is NT already
#   service   whether a service or a behaviour is there: the thing to be asked
#   verbatim  another project's file carried unchanged
# '#' starts a comment line. No list is an empty list.
#
# The detector's cases run first at every invocation: each must be read as
# said, or the check stops before reading the tree.
#
# Exit 0 when the list says what the sources hold, 1 otherwise.
#
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (c) 2026 Retro Driver Consortium. Original author: Yeo Kheng Meng.

[CmdletBinding()]
param(
    [string]$Root = "",
    [string]$Allow = ""
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path
if ($Allow -eq "") { $Allow = Join-Path $Root "scripts\platform\wdm-version.allow" }

$name = "IoIsWdmVersionAvailable"
$classes = @("platform", "which", "service", "verbatim")
$token = New-Object System.Text.RegularExpressions.Regex ('/\*[\s\S]*?(?:\*/|\z)|//[^\n]*|"(?:\\[\s\S]|[^"\\\n])*"|''(?:\\[\s\S]|[^''\\\n])*''')

function Get-Spelled {
    # A literal's text with the numeric escapes of printable ASCII decoded,
    # as the compiler reads them; any other escape is left as it is.
    param([string]$S)
    if ($S.IndexOf("\", [StringComparison]::Ordinal) -lt 0) { return $S }
    $s1 = [regex]::Replace($S, '\\x([0-9A-Fa-f]{1,4})|\\([0-7]{1,3})|\\[\s\S]', [System.Text.RegularExpressions.MatchEvaluator]{
        param($m)
        $v = 0
        if ($m.Groups[1].Success) { $v = [Convert]::ToInt32($m.Groups[1].Value, 16) }
        elseif ($m.Groups[2].Success) { $v = [Convert]::ToInt32($m.Groups[2].Value, 8) }
        if ($v -ge 0x20 -and $v -lt 0x7F) { return [string][char]$v }
        return $m.Value
    })
    return $s1
}

function Get-Uses {
    # The keys of a source text, each with its count.
    param([string]$Text)
    $uses = @{}
    $t = [regex]::Replace($Text, "\r\n?", "`n")
    $t = [regex]::Replace($t, "\\[ \t]*\n", "")
    # A quick way past a file that can hold neither the name nor a literal
    # made of parts of it: no letter run of it without the splices.
    if ($t.IndexOf("IoIs", [StringComparison]::Ordinal) -lt 0 -and $t.IndexOf("Wdm", [StringComparison]::Ordinal) -lt 0 -and $t.IndexOf("Available", [StringComparison]::Ordinal) -lt 0 -and $t.IndexOf('"', [StringComparison]::Ordinal) -lt 0) { return $uses }
    $code = New-Object System.Text.StringBuilder
    # The literals next to each other, joined as the compiler joins them:
    # what is between two is white space, comments and a prefix L.
    $joined = New-Object System.Text.StringBuilder
    $at = 0
    foreach ($m in $token.Matches($t)) {
        $between = $t.Substring($at, $m.Index - $at)
        [void]$code.Append($between)
        if ($m.Value[0] -eq [char]'"') {
            if ($between -notmatch '^\s*L?$') {
                $uses["string"] = [int]$uses["string"] + [regex]::Matches($joined.ToString(), $name).Count
                [void]$joined.Clear()
            }
            [void]$joined.Append((Get-Spelled $m.Value.Substring(1, $m.Value.Length - 2)))
            [void]$code.Append(' "" ')
        } else {
            if ($m.Value[0] -eq [char]"'" -or $between.Trim() -ne "") {
                $uses["string"] = [int]$uses["string"] + [regex]::Matches($joined.ToString(), $name).Count
                [void]$joined.Clear()
            }
            [void]$code.Append(' ')
        }
        $at = $m.Index + $m.Length
    }
    $uses["string"] = [int]$uses["string"] + [regex]::Matches($joined.ToString(), $name).Count
    if ($uses["string"] -eq 0) { $uses.Remove("string") }
    [void]$code.Append($t.Substring($at))
    foreach ($m in [regex]::Matches($code.ToString(), "(?<![A-Za-z0-9_])$name(?![A-Za-z0-9_])\s*(\([^()]*\))?")) {
        $key = "named"
        if ($m.Groups[1].Success) { $key = [regex]::Replace($m.Groups[1].Value, "\s+", "") }
        $uses[$key] = 1 + [int]$uses[$key]
    }
    return $uses
}

# ---- the detector's own cases ----------------------------------------------------

$cases = @(
    @{ T = "if (IoIsWdmVersionAvailable(1, 0x10)) { }"; W = "(1,0x10)=1" },
    @{ T = "x = IoIsWdmVersionAvailable ( 1 ,`r`n 0x10 ) && !IoIsWdmVersionAvailable(1,0x20);"; W = "(1,0x10)=1 (1,0x20)=1" },
    @{ T = "IoIsWdmVersion\`r`nAvailable(6, 0);"; W = "(6,0)=1" },
    @{ T = "IoIsWdmVersionAvailable /* c */ (6, /* d */ 0);"; W = "(6,0)=1" },
    @{ T = "/* IoIsWdmVersionAvailable(1, 0x10) */ // IoIsWdmVersionAvailable(1, 0x10)`r`nint a;"; W = "" },
    @{ T = "// a comment \`r`nIoIsWdmVersionAvailable(1, 0x10)`r`nint a;"; W = "" },
    @{ T = "char *s = `"/*`"; IoIsWdmVersionAvailable(1, 0x10); /* */"; W = "(1,0x10)=1" },
    @{ T = "char c = '`"'; IoIsWdmVersionAvailable(1, 0x10); char d = '`"';"; W = "(1,0x10)=1" },
    @{ T = "char *s = `"a\`"IoIsWdm`"; f = IoIsWdmVersionAvailable;"; W = "named=1" },
    @{ T = "#define IS_NT IoIsWdmVersionAvailable(1, 0x10)"; W = "(1,0x10)=1" },
    @{ T = "#define ASK IoIsWdmVersionAvailable"; W = "named=1" },
    @{ T = "RtlInitUnicodeString(&n, L`"IoIsWdmVersionAvailable`");"; W = "string=1" },
    @{ T = "RwIoIsWdmVersionAvailable(1, 0x10); IoIsWdmVersionAvailableEx(1, 0x10);"; W = "" },
    @{ T = "IoIsW\`r`ndmVersion\`r`nAvailable(1, 0x10);"; W = "(1,0x10)=1" },
    @{ T = "IoI\`r`nsWd\`r`nmVersionAvail\`r`nable(1, 0x10);"; W = "(1,0x10)=1" },
    @{ T = "f(L`"IoIsWdm`" L`"VersionAvailable`");"; W = "string=1" },
    @{ T = "f(`"IoIs`" /* c */ `"Wdm`" // d`r`n `"VersionAvailable`");"; W = "string=1" },
    @{ T = "f(`"IoIsW\x64mVersionAvailable`");"; W = "string=1" },
    @{ T = "f(`"IoIsWdm`", `"VersionAvailable`"); g(`"IoIsWdm`" + L + `"VersionAvailable`");"; W = "" },
    @{ T = "f(`"IoIsWdmVersionAvailable`"); f(`"IoIsWdmVersionAvailable`");"; W = "string=2" },
    @{ T = "IoIsWdmVersionAvailable(1, 16);"; W = "(1,16)=1" })
foreach ($c in $cases) {
    $u = Get-Uses $c.T
    $got = (@($u.Keys | Sort-Object | ForEach-Object { "$_=$($u[$_])" }) -join " ")
    if ($got -ne $c.W) { Write-Err "platform check: its own case is misread: '$($c.T)' gave '$got', not '$($c.W)'"; exit 1 }
}

# ---- the list --------------------------------------------------------------------

$errors = @()
$rows = @{}
if (Test-Path -LiteralPath $Allow -PathType Leaf) {
    $n = 0
    foreach ($line in [System.IO.File]::ReadAllLines($Allow)) {
        $n++
        if ($line.Trim() -eq "" -or $line.Trim().StartsWith("#")) { continue }
        $f = @($line.Split("|") | ForEach-Object { $_.Trim() })
        if ($f.Count -ne 5 -or $f[4] -eq "" -or $f[2] -notmatch '^[1-9][0-9]*$') { $errors += "line ${n}: not <file> | <key> | <count> | <class> | <what is asked>"; continue }
        if ($classes -notcontains $f[3]) { $errors += "line ${n}: the class '$($f[3])' is none of $($classes -join ', ')"; continue }
        $k = "$($f[0]) | $($f[1])"
        if ($rows.ContainsKey($k)) { $errors += "line ${n}: $k is listed twice"; continue }
        $rows[$k] = [int]$f[2]
    }
}

# ---- the tree --------------------------------------------------------------------

$found = @{}
$files = 0
$src = Join-Path $Root "src"
if (Test-Path -LiteralPath $src -PathType Container) {
    foreach ($f in (Get-ChildItem -LiteralPath $src -Recurse -File -Force | Where-Object { @(".c", ".h", ".cpp", ".hpp", ".cxx", ".inl", ".inc") -contains $_.Extension.ToLowerInvariant() })) {
        $files++
        $u = Get-Uses ([System.IO.File]::ReadAllText($f.FullName))
        $rel = $f.FullName.Substring($Root.TrimEnd("\").Length + 1).Replace("\", "/")
        foreach ($key in $u.Keys) { $found["$rel | $key"] = $u[$key] }
    }
}
foreach ($k in ($found.Keys | Sort-Object)) {
    if (-not $rows.ContainsKey($k)) { $errors += "${k}: $($found[$k]) use(s) of $name that the list does not have. Which kernel: ask rdcuplat.h; what is there: ask for it (design record 0025, section 3)" }
    elseif ($found[$k] -gt $rows[$k]) { $errors += "${k}: $($found[$k]) uses, the list has $($rows[$k]): a new use" }
    elseif ($found[$k] -lt $rows[$k]) { $errors += "${k}: $($found[$k]) uses, the list has $($rows[$k]): a use taken out leaves the list with it" }
}
foreach ($k in ($rows.Keys | Sort-Object)) {
    if (-not $found.ContainsKey($k)) { $errors += "${k}: listed, and no such use is there: the row goes" }
}

if ($errors.Count -gt 0) {
    Write-Err "platform check: $($errors.Count) problem(s), scripts\platform\wdm-version.allow:"
    foreach ($e in $errors) { Write-Host "  $e" }
    exit 1
}
$total = 0
foreach ($k in $found.Keys) { $total += $found[$k] }
Write-Ok "platform check: $files C files, $total use(s) of $name, each listed"
exit 0
