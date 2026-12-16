# check-draft-markers.ps1 - refuse inline wording status in release text.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\check-draft-markers.ps1
#       [-Root <tree>] [-Readme <file>] [-PackageDir <staged payload>]
#
# Exit 0 when the documents are clean, 1 on a marker or a read error.

[CmdletBinding()]
param(
    [string]$Root = (Join-Path $PSScriptRoot ".."),
    [string]$Readme = "",
    [string]$PackageDir = ""
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
$Root = (Resolve-Path -LiteralPath $Root).Path
$files = @(
    Get-Item -LiteralPath (Join-Path $Root "README.md"), (Join-Path $Root "src/installer/README.TXT")
    Get-ChildItem -LiteralPath (Join-Path $Root "docs/using") -File -Recurse -Force
    foreach ($rel in @("LICENSE", "LICENSE-docs.md", "src/installer/INSTALL.BAT",
            "src/installer/rdcuson.bat", "src/installer/rdcusoff.bat", "src/tree/README.TXT",
            "src/wdm/mark/README.TXT", "src/bootconv/README.TXT", "src/bootconv/README-98UP.TXT")) {
        $path = Join-Path $Root $rel
        if (Test-Path -LiteralPath $path -PathType Leaf) { Get-Item -LiteralPath $path }
    }
    if ($Readme -ne "") { Get-Item -LiteralPath $Readme }
    if ($PackageDir -ne "") {
        # Include extensionless and newly added text files in the payload.
        $binary = @(".cat", ".cer", ".dll", ".exe", ".img", ".pdr", ".sys", ".sy_", ".vxd")
        Get-ChildItem -LiteralPath $PackageDir -File -Recurse -Force |
            Where-Object { $_.Extension -notin $binary }
    }
)

$marker = "draft, not approved"
$hits = 0
foreach ($file in $files) {
    $lineNo = 0
    foreach ($line in [IO.File]::ReadLines($file.FullName)) {
        $lineNo++
        if ($line.IndexOf($marker, [StringComparison]::OrdinalIgnoreCase) -ge 0) {
            Write-Output ("{0}:{1}: found inline wording status '{2}'" -f $file.FullName, $lineNo, $marker)
            $hits++
        }
    }
}
if ($hits) { exit 1 }
Write-Output "OK: draft marker check: $($files.Count) text file(s)"
exit 0
