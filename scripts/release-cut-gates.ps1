# Record the guest gates against the signed ZIP of a finished real cut (release-cut.ps1).
# Exit 0 only when both gates pass on that ZIP; any other result means recut.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$Out,
    [Parameter(Mandatory=$true)][string]$GateEvidence
)

$ErrorActionPreference = "Stop"
$python = if ($env:RDCU_PYTHON) { $env:RDCU_PYTHON } else { "python" }
$cut = Join-Path $PSScriptRoot "release-cut.py"
& $python -I -B $cut record-gates --out (Resolve-Path -LiteralPath $Out).Path --gate-evidence (Resolve-Path -LiteralPath $GateEvidence).Path
exit $LASTEXITCODE
