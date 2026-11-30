# check-build-warnings.ps1 - check one staged architecture/flavour DDK log.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Log,
    [switch]$IncludeLinker
)

$ErrorActionPreference = "Stop"
if (-not (Test-Path -LiteralPath $Log -PathType Leaf)) {
    Write-Host "ERROR: build warning check cannot read $Log"
    exit 1
}
$logFile = Get-Item -LiteralPath $Log
if ($logFile.Length -eq 0) {
    Write-Host "ERROR: build warning check found an empty log at $Log"
    exit 1
}

# C is a compiler diagnostic, D is a CL command-line diagnostic and RC is
# a resource compiler diagnostic. W is a Watcom diagnostic, and LNK is a linker diagnostic.
$codes = if ($IncludeLinker) { 'C|D|RC|W|LNK' } else { 'C|D|RC|W' }
$warnings = @(Get-Content -LiteralPath $Log |
    Where-Object { $_ -match "\bwarning!?[ \t]+(?:$codes)\d+[ \t]*:" } |
    Select-Object -Unique)
if ($warnings.Count -ne 0) {
    Write-Host "ERROR: build has $($warnings.Count) warning line(s) in $Log (expected zero)"
    $warnings | ForEach-Object { Write-Host $_ }
    exit 1
}
exit 0
