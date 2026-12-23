# check-names.ps1 - the names check (design record 0017, section 11.1, B2):
# no string xhci98, XHCI98, xhcicm, XHCICM, xhcipf, XHCIPFW, xhcimark,
# xhcinet or XHCINET is left in an image of the connection manager's
# parts or of USB4 networking's miniports (design record 0032, section 11.1,
# B2), in one of their INFs or in a .def, outside the kept names of record 0017, section
# 5.1, each a row of scripts\names\kept.allow with its reason.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\check-names.ps1
#       [-Root <tree>] [-Path <file> ...] [-Kept <list>] [-ReleaseOnly]
#
# What is read, under src\ and out\ of the tree (hidden files included), or
# the files -Path names:
#   * the images, by file name: rdcucm.sys, rdcupfw.sys, rdcupfw.vxd,
#     rdcumark.exe and rdcumk64.exe (record 0017, B1), and
#     rdcunet.sys and rdcunet6.sys (record 0032, B1);
#   * the INFs, by file name: rdcucm.inf, rdcucm-amd64.inf, rdcucmf.inf,
#     rdcucmf-amd64.inf, the packaged rdcucmf.inx, rdcunet.inf and
#     rdcunet-amd64.inf; and every .inf, .inx and .def in the parts' source
#     folders, src\wdm\cm, src\wdm\pfw, src\vxd\pfw,
#     src\wdm\mark and src\wdm\net.
# The C sources are not read: an identifier the images do not carry (as
# IOCTL_XHCICM_QUERY, record 0017, section 5.1) stays there, and what the
# compiler keeps of a source is read in the image.
#
# The strings are matched in any case, so xHCI98 and XhciCm... are found too.
# In an image a string is a run of printable ASCII (0x20 to 0x7E) bounded by
# any other byte, read as bytes and again as UTF-16LE at both alignments, so
# that a wide string (a device name, a registry value) is found as well as a
# narrow one. In a text file a string is the line. A kept row allows one
# string exactly, case included, in files of one name: a longer run around
# it, or the same text in another image, still fails.
#
# The kept list (-Kept, default scripts\names\kept.allow): one row a line,
#   <file name> | <the whole string> | <reason>
# A string in single quotes is read without them: use it for a string with
# a space at either end.
# '#' starts a comment line. A row whose string holds none of the names, or
# with no reason, is refused. In a full scan (no -Path) a row that matches
# nothing read is refused too, whether or not a file of its name was found,
# so a kept name gone, or a row for a file that is not built, stays out of
# the list. In a scan of the files -Path names, a row is judged only when a
# file of its name was among them: a row for another file is not read.
#
# The parts arrived, and what each must have built (the table $parts below,
# the one place they are listed): a part has arrived when its marker file is
# in the tree. In a full scan every output path its row lists must be there,
# so an image a build failed to make, or a flavour left out, cannot pass by
# being absent; a part arrived whose row lists no outputs yet fails too, so
# its row is written with its arrival; and a listed output found while its
# part's marker is absent fails, since an output without its part's arrival
# is wrong either way. A scan of -Path files does not check the parts.
#
# The detector's cases run on every invocation, as the text check's do: a
# planted name in an image, narrow and wide, and in an INF line, must fail,
# and a kept string must pass, or the check stops before reading the tree.
#
# Exit 0 when nothing is left, 1 otherwise.

[CmdletBinding()]
param(
    [string]$Root = "",
    [string[]]$Path = @(),
    [string]$Kept = "",
    [switch]$ReleaseOnly
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path
if ($Kept -eq "") { $Kept = Join-Path $Root "scripts\names\kept.allow" }

$names = [regex]'(?i)xhci98|xhcicm|xhcipf|xhcimark|xhcinet'
$imageNames = @("rdcucm.sys", "rdcupfw.sys", "rdcupfw.vxd", "rdcumark.exe", "rdcumk64.exe", "rdcunet.sys", "rdcunet6.sys", "rdcun31.sys", "rdcun95.sys")
$textNames = @("rdcucm.inf", "rdcucm-amd64.inf", "rdcucmf.inf", "rdcucmf-amd64.inf", "rdcucmf.inx", "rdcunet.inf", "rdcunet-amd64.inf", "rdcun95.inf", "rdcunet95.inf", "oemsetup.inf", "oemsetup31.inf")
$partFolders = @("src\wdm\cm", "src\wdm\pfw", "src\vxd\pfw", "src\wdm\mark", "src\wdm\net")
$textExts = @(".inf", ".inx", ".def")

# The parts of record 0017's B1: the marker that says a part has arrived and
# the outputs its build must make, paths under the tree. An empty Outputs is
# a part not arrived yet; its outputs are listed when it arrives (record
# 0017, step 8).
$parts = @(
    @{ Part = "rdcucm.sys, the connection manager (src\wdm\cm)"; Marker = "src\wdm\cm\sources"
       Outputs = @("out\wdm\x86\release\cm\rdcucm.sys", "out\wdm\x86\qemu\cm\rdcucm.sys",
                   "out\wdm\amd64\release\cm\rdcucm.sys", "out\wdm\amd64\qemu\cm\rdcucm.sys") },
    @{ Part = "RDCUPFW.SYS (src\wdm\pfw)"; Marker = "src\wdm\pfw\sources"
       Outputs = @("out\wdm\x86\release\pfw\rdcupfw.sys", "out\wdm\x86\qemu\pfw\rdcupfw.sys") },
    @{ Part = "RDCUPFW.VXD (src\vxd\pfw)"; Marker = "src\vxd\pfw\rdcu_pfw.c"
       Outputs = @("out\vxd\x86\RDCUPFW.VXD", "out\vxd\x86\qemu\RDCUPFW.VXD") },
    @{ Part = "RDCUMARK.EXE and RDCUMK64.EXE (src\wdm\mark)"; Marker = "src\wdm\mark\rdcumark.c"
       Outputs = @("out\wdm\mark\x86\RDCUMARK.EXE", "out\wdm\mark\amd64\RDCUMK64.EXE") },
    @{ Part = "rdcunet.sys and rdcunet6.sys, USB4 networking (src\wdm\net)"; Marker = "src\wdm\net\ndis5\sources"
       Outputs = @("out\wdm\x86\release\net\rdcunet.sys", "out\wdm\x86\qemu\net\rdcunet.sys",
                   "out\wdm\amd64\release\net\rdcunet.sys", "out\wdm\amd64\qemu\net\rdcunet.sys",
                   "out\wdm\x86\release\net\rdcunet6.sys", "out\wdm\x86\qemu\net\rdcunet6.sys",
                   "out\wdm\amd64\release\net\rdcunet6.sys", "out\wdm\amd64\qemu\net\rdcunet6.sys") }
)

if ($ReleaseOnly) {
    if ($Path.Count -gt 0) { throw "-ReleaseOnly requires a full scan" }
    foreach ($p in $parts) { $p.Outputs = @($p.Outputs | Where-Object { $_ -notmatch '\\qemu\\' }) }
}

$latin1 = [System.Text.Encoding]::GetEncoding(28591)
$utf16 = [System.Text.Encoding]::Unicode
$printable = [regex]'[\x20-\x7E]+'

# Each string of an image that holds a name: @{ Text; Where }.
function Get-ImageHits {
    param([byte[]]$Bytes)
    $hits = New-Object System.Collections.Generic.List[object]
    $views = @(@{ Text = $latin1.GetString($Bytes); Form = "narrow"; Scale = 1; Base = 0 })
    foreach ($a in @(0, 1)) {
        if ($Bytes.Length - $a -ge 2) {
            $views += @{ Text = $utf16.GetString($Bytes, $a, ($Bytes.Length - $a) - (($Bytes.Length - $a) % 2)); Form = "wide"; Scale = 2; Base = $a }
        }
    }
    foreach ($v in $views) {
        foreach ($m in $printable.Matches($v.Text)) {
            if ($names.IsMatch($m.Value)) {
                $hits.Add(@{ Text = $m.Value; Where = ("{0} string at offset 0x{1:X}" -f $v.Form, ($v.Base + $m.Index * $v.Scale)) })
            }
        }
    }
    return $hits.ToArray()
}

# Each line of a text file that holds a name.
function Get-TextHits {
    param([byte[]]$Bytes)
    $hits = New-Object System.Collections.Generic.List[object]
    $n = 0
    foreach ($l in ($latin1.GetString($Bytes) -split "`r?`n")) {
        $n++
        if ($names.IsMatch($l)) { $hits.Add(@{ Text = $l; Where = "line $n" }) }
    }
    return $hits.ToArray()
}

# A kept row's string field: trimmed, and read without single quotes around it,
# so a string with a space at either end can be written.
function ConvertFrom-KeptText {
    param([string]$Field)
    $text = $Field.Trim()
    if ($text.Length -gt 2 -and $text.StartsWith("'") -and $text.EndsWith("'")) { $text = $text.Substring(1, $text.Length - 2) }
    return $text
}

function Assert-SelfTest {
    param([string]$What, [bool]$Condition)
    if (-not $Condition) {
        Write-Err "names check self-test failed: $What"
        Write-Host "The detector is broken, so a clean scan would prove nothing."
        exit 1
    }
}

$a = [System.Text.Encoding]::ASCII
Assert-SelfTest "a narrow xhcicm.sys planted in an image is found" `
    (@(Get-ImageHits ([byte[]](0, 1) + $a.GetBytes("xhcicm.sys") + [byte[]](0))).Count -eq 1)
Assert-SelfTest "a wide \Device\XhciCm0 planted in an image is found" `
    (@(Get-ImageHits ([byte[]](0x90) + $utf16.GetBytes("\Device\XhciCm0") + [byte[]](0, 0))).Count -eq 1)
Assert-SelfTest "a wide XHCIPFW at an odd offset is found" `
    (@(Get-ImageHits ([byte[]](7) + $utf16.GetBytes("XHCIPFW") + [byte[]](0, 0))).Count -eq 1)
Assert-SelfTest "a narrow xhcinet6 version string planted in an image is found" `
    (@(Get-ImageHits ([byte[]](0) + $a.GetBytes("xhcinet6 3.6.0.0") + [byte[]](0))).Count -eq 1)
Assert-SelfTest "an image with rdcucm.sys alone holds nothing" `
    (@(Get-ImageHits ([byte[]](0) + $a.GetBytes("rdcucm.sys") + [byte[]](0) + $utf16.GetBytes("\Device\RdcuCm0"))).Count -eq 0)
Assert-SelfTest "the string found is the whole run, so a kept string inside a longer one is not it" `
    (@(Get-ImageHits ([byte[]](0) + $a.GetBytes("xHCI98 planted") + [byte[]](0)))[0].Text -eq "xHCI98 planted")
Assert-SelfTest "an INF comment line naming xhci98.inf is found, by its line" `
    (@(Get-TextHits ($a.GetBytes("[Version]`r`n; as xhci98.inf does`r`n"))) | Where-Object { $_.Where -eq "line 2" }).Count -eq 1
Assert-SelfTest "an INF without the names holds nothing" `
    (@(Get-TextHits ($a.GetBytes("[Version]`r`nSignature=`"`$Windows NT`$`"`r`n"))).Count -eq 0)
Assert-SelfTest "a quoted kept string keeps its end space" ((ConvertFrom-KeptText " 'xHCI98 ' ") -ceq "xHCI98 ")
Assert-SelfTest "an unquoted kept string is read as written, trimmed" ((ConvertFrom-KeptText " xHCI98 USB 3 Controller ( ") -ceq "xHCI98 USB 3 Controller (")
Assert-SelfTest "two quotes alone are left as written" ((ConvertFrom-KeptText "''") -ceq "''")

# ---- the kept list ---------------------------------------------------------------
$failed = 0
function Fail { param([string]$Message) Write-Err $Message; $script:failed = 1 }

$keptRows = @()
if (Test-Path -LiteralPath $Kept -PathType Leaf) {
    $n = 0
    foreach ($l in [System.IO.File]::ReadAllLines($Kept)) {
        $n++
        if ($l.Trim() -eq "" -or $l.TrimStart().StartsWith("#")) { continue }
        $f = @($l -split '\s\|\s', 3)
        if ($f.Count -ne 3 -or $f[0].Trim() -eq "" -or $f[1].Trim() -eq "" -or $f[2].Trim() -eq "") {
            Fail "names check: $Kept line ${n}: not <file name> | <string> | <reason>"
            continue
        }
        $row = @{ File = $f[0].Trim().ToLowerInvariant(); Text = (ConvertFrom-KeptText $f[1]); Reason = $f[2].Trim(); Line = $n; Seen = $false }
        if (-not $names.IsMatch($row.Text)) {
            Fail "names check: $Kept line ${n}: the string '$($row.Text)' holds none of the names, so the row keeps nothing"
            continue
        }
        $keptRows += $row
    }
}

# ---- the files -------------------------------------------------------------------
$files = @()
if ($Path.Count -gt 0) {
    foreach ($p in $Path) { $files += (Get-Item -LiteralPath $p -Force) }
} else {
    $seen = @{}
    foreach ($top in @("src", "out")) {
        $d = Join-Path $Root $top
        if (-not (Test-Path -LiteralPath $d -PathType Container)) { continue }
        foreach ($fi in @(Get-ChildItem -LiteralPath $d -Recurse -File -Force)) {
            $leaf = $fi.Name.ToLowerInvariant()
            $rel = $fi.FullName.Substring($Root.Length).TrimStart('\')
            if ($ReleaseOnly -and $rel -match '^out\\(?:.*\\)?qemu\\') { continue }
            $inPart = $false
            foreach ($pf in $partFolders) {
                if ($rel.StartsWith($pf + "\", [System.StringComparison]::OrdinalIgnoreCase) -and
                    ($rel.Substring($pf.Length + 1) -notmatch '\\')) { $inPart = $true }
            }
            if (($imageNames -contains $leaf) -or ($textNames -contains $leaf) -or
                ($inPart -and ($textExts -contains $fi.Extension.ToLowerInvariant()))) {
                if (-not $seen.ContainsKey($fi.FullName)) { $seen[$fi.FullName] = $true; $files += $fi }
            }
        }
    }
}

$imagesRead = 0
$textsRead = 0
$keptHits = 0
$readNames = @{}
foreach ($fi in $files) {
    $leaf = $fi.Name.ToLowerInvariant()
    $readNames[$leaf] = $true
    $rel = if ($fi.FullName.StartsWith($Root, [System.StringComparison]::OrdinalIgnoreCase)) { $fi.FullName.Substring($Root.Length).TrimStart('\') } else { $fi.FullName }
    $bytes = [System.IO.File]::ReadAllBytes($fi.FullName)
    if ($imageNames -contains $leaf) { $hits = @(Get-ImageHits $bytes); $imagesRead++ } else { $hits = @(Get-TextHits $bytes); $textsRead++ }
    foreach ($h in $hits) {
        $row = @($keptRows | Where-Object { $_.File -eq $leaf -and $_.Text -ceq $h.Text })
        if ($row.Count -gt 0) {
            foreach ($r in $row) { $r.Seen = $true }
            $keptHits++
            continue
        }
        $m = $names.Match($h.Text).Value
        Fail ("names check: {0}: {1}: '{2}' names {3} (design record 0017, B2)" -f $rel, $h.Where, $h.Text, $m)
    }
}
$fullScan = ($Path.Count -eq 0)
foreach ($r in $keptRows) {
    if ($r.Seen) { continue }
    if ($readNames.ContainsKey($r.File)) {
        Fail "names check: $Kept line $($r.Line): '$($r.Text)' is kept in $($r.File), but no $($r.File) read holds it; the row is stale"
    } elseif ($fullScan) {
        Fail "names check: $Kept line $($r.Line): '$($r.Text)' is kept in $($r.File), but no $($r.File) was found to read; the row is stale"
    }
}

# Every arrived part's outputs present, in a full scan.
$arrived = 0
if ($fullScan) {
    foreach ($p in $parts) {
        if (-not (Test-Path -LiteralPath (Join-Path $Root $p.Marker) -PathType Leaf)) {
            # An output with no arrival is wrong either way (the marker lost,
            # or an output left from elsewhere): without the part its set of
            # outputs cannot be held, so none of them may stand.
            foreach ($o in $p.Outputs) {
                if (Test-Path -LiteralPath (Join-Path $Root $o) -PathType Leaf) {
                    Fail "names check: $o is there but $($p.Part) has not arrived ($($p.Marker) is missing); an output without its part's arrival is refused"
                }
            }
            continue
        }
        $arrived++
        if (@($p.Outputs).Count -eq 0) {
            Fail "names check: $($p.Part) has arrived ($($p.Marker)) but check-names.ps1 lists no output of it; list what its build makes in the table of parts"
            continue
        }
        foreach ($o in $p.Outputs) {
            if (-not (Test-Path -LiteralPath (Join-Path $Root $o) -PathType Leaf)) {
                Fail "names check: $o is missing: $($p.Part) has arrived, and B2 holds every output of it, so none may pass by being absent"
            }
        }
    }
}

if ($failed) {
    Write-Host "A name of xHCI98's parts is left where record 0017's B2 allows none, or an output it reads is missing; rename the name, keep it with a reasoned row in scripts\names\kept.allow, or build the output."
    exit 1
}
$scope = if ($fullScan) { "$arrived part(s) arrived, every output present" } else { "the files named" }
if ($files.Count -eq 0) {
    Write-Ok "names check: no image, INF or .def of the connection manager's parts to read ($scope)"
} else {
    Write-Ok ("names check: {0} image(s) and {1} INF or .def file(s), no name of xHCI98's parts left; {2} kept string(s) by {3} row(s); {4}" -f $imagesRead, $textsRead, $keptHits, $keptRows.Count, $scope)
}
exit 0
