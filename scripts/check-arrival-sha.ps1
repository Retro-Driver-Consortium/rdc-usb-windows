# check-arrival-sha.ps1 - the arrival manifests' hash check (roadmap
# question 540): every row of every arrival manifest, ARRIVAL*.tsv anywhere
# in the tree, names a file that is there, and its sha256_here column is
# that file's SHA-256 as the working tree holds it.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\check-arrival-sha.ps1 [-Root <tree>]
#
# A file changed by hand after its row was made (comments rewritten, a fix,
# a region added) leaves its row's SHA-256 behind; this check fails then,
# naming the manifest and the file, so that the row is brought up to date in
# the commit that changes the file, by scripts\refresh-arrival-sha.ps1. The
# hash says which working-tree bytes the row describes. The build also
# verifies first-arrival Git blobs and SHA-256s with check-arrival-evidence.py.
# That script checks that four local msi4nt records agree with the release
# commit constant. Upstream release identity requires a separate check.
#
# A manifest that cannot be read as the scheme has it (arrival-sha.psm1) fails
# too: a byte outside ASCII, an ending other than CRLF, a header without
# exactly one file_here and one sha256_here or naming any column twice, a row
# with another count of columns, a path that is not from the root of the
# tree, a file listed twice, and a manifest or listed file reached through a
# reparse point (a junction or a link), which could lead outside the tree, and
# a folder that is a reparse point whose contents cannot be verified (it cannot
# be opened, or git does not list through it), anywhere in the tree.
# The containment checks assume a checkout that nothing changes while the
# script runs: a path is checked when the manifest is read and opened again
# to hash or write it, so a link put in between is not caught. They are not
# a defence against concurrent tampering.
#
# Exit 0 when every row holds, 1 otherwise.

[CmdletBinding()]
param(
    # The tree to check. The self-tests point it at a scratch copy.
    [string]$Root = ""
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
Import-Module (Join-Path $PSScriptRoot "arrival-sha.psm1") -Force
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path

$manifests = Get-ArrivalManifests $Root
$bad = New-Object System.Collections.Generic.List[string]
$staleIn = New-Object System.Collections.Generic.List[string]
$rowsRead = 0
foreach ($f in (Get-UnverifiableReparsePoints $Root)) { $bad.Add($f) }
foreach ($man in $manifests) {
    $m = Read-ArrivalManifest $Root $man
    foreach ($f in $m.Faults) { $bad.Add("  $f") }
    foreach ($row in $m.Rows) {
        $rowsRead++
        $full = Join-Path $Root $row.File
        if (-not (Test-Path -LiteralPath $full -PathType Leaf)) {
            $bad.Add("  ${man}: lists $($row.File), which is not there")
            continue
        }
        $sha = Get-Sha256Hex ([System.IO.File]::ReadAllBytes($full))
        if ($sha -ne $row.Sha) {
            $bad.Add("  ${man}: the row of $($row.File) has SHA-256 $($row.Sha); the file's is $sha")
            if (-not $staleIn.Contains($man)) { $staleIn.Add($man) }
        }
    }
}
if ($bad.Count -gt 0) {
    Write-Err "arrival manifest check: a row does not describe the file it names, or a manifest cannot be read:"
    foreach ($entry in $bad) { Write-Host $entry }
    if ($staleIn.Count -gt 0) {
        Write-Host ("Stale SHA-256 in {0}: a file changed after its row was made. Run scripts\refresh-arrival-sha.ps1 and commit the rows it changes with the change to the file." -f ($staleIn -join ", "))
    }
    exit 1
}
if ($manifests.Count -eq 0) {
    Write-Ok "arrival manifest check: no arrival manifest in the tree"
} else {
    Write-Ok ("arrival manifest check: {0} manifest(s), {1} row(s), each SHA-256 its file's" -f $manifests.Count, $rowsRead)
}
exit 0
