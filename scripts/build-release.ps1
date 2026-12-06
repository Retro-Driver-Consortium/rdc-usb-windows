# Build and package the shipped variants from a clean Windows checkout.
[CmdletBinding()]
param(
    [string]$Root = (Split-Path -Parent $PSScriptRoot),
    [string]$CoreDir = $env:RDCU_CORE_ROOT,
    [string]$ClassDir = $env:RDCU_FUNCTION_DIR,
    [string]$BootInputs = $env:RDCU_BOOT_INPUTS,
    [ValidateSet("98-up", "noboot", "full")][string]$ReleaseScope = "98-up",
    [Parameter(Mandatory=$true)][string]$CacheDir,
    [ValidateRange(1, 1024)][int]$Jobs = [Environment]::ProcessorCount
)
$ErrorActionPreference = "Stop"
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
. (Join-Path $PSScriptRoot "driverver.ps1")
$Root = (Resolve-Path -LiteralPath $Root).Path
if (-not (Get-PinnedReleaseDay)) { throw "Set RDCU_DRIVERVER_DATE to the cut date before building" }

function Clean-Tree([string]$Path) {
    $resolved = (Resolve-Path -LiteralPath $Path).Path
    $dirty = Invoke-Git $resolved @("status", "--porcelain=v1", "--untracked-files=all")
    if ($dirty) { throw "$resolved is a dirty checkout" }
    return $resolved
}
$Root = Clean-Tree $Root
$CoreDir = Resolve-CoreRoot $Root $CoreDir
if (-not $ClassDir) { $ClassDir = Join-Path $Root "..\rdc-usb-function-drivers" }
$core = Clean-Tree (Get-PinnedCheckout $Root (Join-Path $Root "src\wdm\core.commit") $CoreDir)
$ehci = Clean-Tree (Get-PinnedCheckout $Root (Join-Path $Root "src\wdm\ehci\core.commit") $CoreDir)
$fd = Clean-Tree (Get-PinnedCheckout $Root (Join-Path $Root "src\wdm\class.commit") $ClassDir)
$powershell = (Get-Process -Id $PID).Path
$python = if ($env:RDCU_PYTHON) { $env:RDCU_PYTHON } else { "python" }
$CacheDir = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($CacheDir)
$run = Join-Path $Root ("obj\release-build-" + [guid]::NewGuid().ToString("N"))
$arguments = @("--root", $Root, "--core", $core, "--ehci", $ehci, "--function", $fd,
    "--scope", $ReleaseScope, "--logs", $run, "--cache", $CacheDir, "--jobs", "$Jobs")
if ($BootInputs) { $arguments += @("--boot-inputs", (Resolve-Path -LiteralPath $BootInputs).Path) }
& $python -I -B (Join-Path $PSScriptRoot "build-release.py") @arguments
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
& $powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "check-imports.ps1") -Root $Root -Flavour release -ReleaseScope $ReleaseScope
exit $LASTEXITCODE
