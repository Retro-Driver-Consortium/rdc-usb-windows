# refresh-arrival-sha.ps1 - recompute the sha256_here column of every arrival
# manifest, ARRIVAL*.tsv anywhere in the tree, from the files as the working
# tree holds them (roadmap question 540).
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\refresh-arrival-sha.ps1
#       [-Root <tree>] [-Manifest <path from the root> ...]
#
# Run it after changing an arrived file by hand, when the arrival manifest
# check (scripts\check-arrival-sha.ps1) reports a stale row, and commit the
# rows it changes with the change to the file. Only the sha256_here column is
# written; every other column, the order of the rows and the header stay as
# they are, and the file stays ASCII with CRLF endings. A manifest whose rows
# all hold is not written.
#
# Nothing is written when anything is wrong: a manifest that cannot be read as
# the scheme has it (arrival-sha.psm1), or a row whose file is not there. A
# row is not dropped for a missing file. The refresh stops and says which.
#
# A manifest or listed file reached through a reparse point (a junction or a
# link) is refused too (arrival-sha.psm1).
# The containment checks assume a checkout that nothing changes while the
# script runs: a path is checked when the manifest is read and opened again
# to hash or write it, so a link put in between is not caught. They are not
# a defence against concurrent tampering.
#
# Each row changed is printed as <manifest>: <file> <old> -> <new>.
#
# Exit 0 when every manifest was read and written as needed, 1 otherwise.

[CmdletBinding()]
param(
    [string]$Root = "",
    # Only these manifests, by path from the root of the tree; default every
    # arrival manifest in the tree.
    [string[]]$Manifest = @()
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
Import-Module (Join-Path $PSScriptRoot "arrival-sha.psm1") -Force
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path

$all = Get-ArrivalManifests $Root
$chosen = @()
if ($Manifest.Count -eq 0) {
    $chosen = $all
} else {
    foreach ($m in $Manifest) {
        $rel = $m.Replace("\", "/")
        if ($all -notcontains $rel) {
            Write-Err "refresh: $m is not an arrival manifest of the tree (ARRIVAL*.tsv among its source files)"
            exit 1
        }
        $chosen += $rel
    }
}

$faults = New-Object System.Collections.Generic.List[string]
$writes = @()
$changes = New-Object System.Collections.Generic.List[string]
$rowsRead = 0
foreach ($f in (Get-UnverifiableReparsePoints $Root)) { $faults.Add($f) }
foreach ($man in $chosen) {
    $m = Read-ArrivalManifest $Root $man
    foreach ($f in $m.Faults) { $faults.Add("  $f") }
    if ($m.Faults.Count -gt 0) { continue }
    $changed = $false
    foreach ($row in $m.Rows) {
        $rowsRead++
        $full = Join-Path $Root $row.File
        if (-not (Test-Path -LiteralPath $full -PathType Leaf)) {
            $faults.Add("  ${man}: lists $($row.File), which is not there")
            continue
        }
        $sha = Get-Sha256Hex ([System.IO.File]::ReadAllBytes($full))
        if ($sha -eq $row.Sha) { continue }
        $row.Fields[$m.ShaCol] = $sha
        $m.Lines[$row.Line] = $row.Fields -join "`t"
        $changed = $true
        $changes.Add("${man}: $($row.File) $($row.Sha) -> $sha")
    }
    if ($changed) { $writes += ,@{ Rel = $man; Text = $m.Lines -join "`r`n" } }
}

if ($faults.Count -gt 0) {
    Write-Err "refresh: nothing written:"
    foreach ($f in $faults) { Write-Host $f }
    exit 1
}
foreach ($w in $writes) {
    $path = Join-Path $Root $w.Rel
    [System.IO.File]::WriteAllBytes($path, [System.Text.Encoding]::ASCII.GetBytes($w.Text))
}
foreach ($c in $changes) { Write-Host $c }
Write-Ok ("refresh: {0} manifest(s), {1} row(s) read; {2} row(s) refreshed in {3} manifest(s)" -f $chosen.Count, $rowsRead, $changes.Count, $writes.Count)
exit 0
