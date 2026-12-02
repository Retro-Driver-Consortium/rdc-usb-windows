# check-paths.ps1 - the path check: no image carries the folder it was built in
# (docs\build-and-test.md, "No build path in an image").
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\check-paths.ps1
#       [-Root <tree>] [-CoreDir <dir>] [-Path <binary> ...] [-Allow <list>]
#
# With no -Path, every binary under out\ but those of a stage (a folder named
# stage, or obj), hidden ones included: the extensions the import check reads.
# Each is read by scripts\pe-paths.py, whose head says what a build path is:
# the tree's root, the core's checkout (-CoreDir, its root, found as
# common.psm1's Resolve-CoreRoot finds it) and the user's profile folder,
# whatever follows, and any path with a drive letter that ends as a source, a
# header, an object, a library or a .pdb does; narrow and wide, any case.
#
# The list (-Allow, default scripts\paths\kept.allow) names the ones let
# through, each with its reason; a row for a release image is refused, and in
# a full scan a row that lets nothing through fails.
#
# pe-paths.py's own cases run first, on every invocation. Python 3: RDCU_PYTHON,
# else python on PATH.
#
# Exit 0 when no image carries a build path, 1 otherwise.

[CmdletBinding()]
param(
    [string]$Root = "",
    [string]$CoreDir = "",
    [string[]]$Path = @(),
    [string]$Allow = ""
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path
if ($Allow -eq "") { $Allow = Join-Path $Root "scripts\paths\kept.allow" }
$python = if ($env:RDCU_PYTHON) { $env:RDCU_PYTHON } else { "python" }
$tool = Join-Path $PSScriptRoot "pe-paths.py"
$binaryExt = @(".sys", ".exe", ".dll", ".vxd", ".386", ".drv", ".cpl", ".mpd", ".pdr")

& $python "-I" $tool "--self-test"
if ($LASTEXITCODE -ne 0) { Write-Err "path check: pe-paths.py's self-test failed, so a clean scan would prove nothing"; exit 1 }

if (-not (Test-Path -LiteralPath $Allow -PathType Leaf)) { Write-Err "path check: no list at $Allow"; exit 1 }
foreach ($l in [System.IO.File]::ReadAllLines($Allow)) {
    if ($l.Trim() -eq "" -or $l.Trim().StartsWith("#")) { continue }
    if (@($l -split "\|").Count -ge 2 -and @($l -split "\|")[1].Trim() -ne "qemu") {
        Write-Err "path check: $Allow lets a path through in an image of no test build: $l"
        exit 1
    }
}

$full = ($Path.Count -eq 0)
if ($full) {
    $out = Join-Path $Root "out"
    if (Test-Path -LiteralPath $out -PathType Container) {
        $Path = @(Get-ChildItem -LiteralPath $out -Recurse -File -Force |
            Where-Object { $binaryExt -contains $_.Extension.ToLowerInvariant() -and
                           $_.FullName.Substring($out.Length) -notmatch '(?i)\\(stage(?:-x86|-amd64|-win16)?|obj)\\' } |
            ForEach-Object { $_.FullName })
    }
}
$toolArgs = @("-I", $tool, "check", "--allow", $Allow, "--root", $Root)
$core = Resolve-CoreRoot $Root $CoreDir
if (Test-Path -LiteralPath $core -PathType Container) { $toolArgs += @("--root", (Resolve-Path -LiteralPath $core).Path) }
if ($env:USERPROFILE) { $toolArgs += @("--root", $env:USERPROFILE) }
if ($full) { $toolArgs += "--full" }
# The images by a list file: their paths may be longer than a command line.
$list = [System.IO.Path]::GetTempFileName()
try {
    [System.IO.File]::WriteAllLines($list, [string[]]$Path, (New-Object System.Text.UTF8Encoding($false)))
    $o = @(& $python @($toolArgs + @("--list", $list)))
    $rc = $LASTEXITCODE
} finally {
    Remove-Item -LiteralPath $list -Force
}
if ($rc -ne 0) {
    $o | ForEach-Object { Write-Host "  $_" }
    Write-Err "path check: an image carries the folder it was built in"
    exit 1
}
$o | ForEach-Object { Write-Ok ($_ -replace '^pe-paths: ', 'path check: ') }
exit 0
