# The one release script (roadmap tasks 13.15, 13.17 and 13.18).
# Cut a tagged candidate (checks, installer and driver build in parallel, release checks,
# signing, repack, verification, release record), then run the guest stress, upgrade and
# install suites on the signed ZIP and record them. Signing is the maintainers' step: with
# -Sign Release the cut stops after the checks and the build and asks for the key password.
# With -DryRun it cuts a commit unsigned or test-signed and only plans the guest suites.
[CmdletBinding()]
param(
    [string]$Tag = "",
    [string]$Commit = "",
    [switch]$DryRun,
    [Parameter(Mandatory=$true)][string]$ReleaseDate,
    [Parameter(Mandatory=$true)][string]$Out,
    [Parameter(Mandatory=$true)][string]$CacheDir,
    [Parameter(Mandatory=$true)][string]$Site,
    [Parameter(Mandatory=$true)][string]$Queue,
    [string]$Readme = "",
    [string]$Previous = "",
    [string]$PreviousZip = "",
    [ValidateSet("98-up", "noboot", "full")][string]$ReleaseScope = "98-up",
    [ValidateRange(1, 1024)][int]$Jobs = [Environment]::ProcessorCount,
    [ValidateSet("Release", "Test", "None")][string]$Sign = "Release",
    [ValidatePattern('\A[0-9a-fA-F]{40}\z')][string]$SignerThumbprint,
    [string]$ReleaseKeyDir = "D:/OneDrive/git-projects/rdc-admin-release-sign-keys/rdc-usb-windows",
    [string]$TestPfx = $env:RDCU_TESTSIGN_PFX,
    [string]$TestPasswordFile = $env:RDCU_TESTSIGN_PASSWORD_FILE,
    [string]$CoreDir = $env:RDCU_CORE_ROOT,
    [string]$ClassDir = $env:RDCU_FUNCTION_DIR,
    [string]$BootInputs = $env:RDCU_BOOT_INPUTS,
    [switch]$AllowScopeStrip,
    [string]$ScopeStripReason = "",
    [string]$Owner = "relgates",
    [double]$MaxHours = 12,
    [string[]]$Place = @()
)

$ErrorActionPreference = "Stop"
$python = if ($env:RDCU_PYTHON) { $env:RDCU_PYTHON } else { "python" }
$total = [Diagnostics.Stopwatch]::StartNew()
$phases = New-Object System.Collections.Generic.List[string]
function Absolute([string]$Path) { $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Path) }
$Out = Absolute $Out
if (-not $DryRun -and $Sign -eq "None") { throw "A real cut is signed: use -Sign Release or -Sign Test, or -DryRun" }

$cutArgs = @{ ReleaseDate = $ReleaseDate; Out = $Out; CacheDir = $CacheDir; Jobs = $Jobs; Sign = $Sign
              ReleaseScope = $ReleaseScope; ReleaseKeyDir = $ReleaseKeyDir }
if ($Tag) { $cutArgs.Tag = $Tag }
if ($Commit) { $cutArgs.Commit = $Commit }
if ($DryRun) { $cutArgs.DryRun = $true }
if ($AllowScopeStrip) { $cutArgs.AllowScopeStrip = $true }
if ($ScopeStripReason) { $cutArgs.ScopeStripReason = $ScopeStripReason }
if ($PSBoundParameters.ContainsKey("SignerThumbprint")) { $cutArgs.SignerThumbprint = $SignerThumbprint }
foreach ($pair in @(@("Readme", $Readme), @("Previous", $Previous), @("TestPfx", $TestPfx),
        @("TestPasswordFile", $TestPasswordFile), @("CoreDir", $CoreDir), @("ClassDir", $ClassDir),
        @("BootInputs", $BootInputs))) {
    if ($pair[1]) { $cutArgs[$pair[0]] = $pair[1] }
}

$phase = [Diagnostics.Stopwatch]::StartNew()
& (Join-Path $PSScriptRoot "release-cut.ps1") @cutArgs
$cutExit = $LASTEXITCODE
$phases.Add(("cut {0} {1:F0}s" -f $(if ($cutExit -eq 0) { "PASS" } else { "FAIL" }), $phase.Elapsed.TotalSeconds))
$gateExit = 0
if ($cutExit -eq 0) {
    $phase.Restart()
    $gateArgs = @("-I", "-B", (Join-Path $PSScriptRoot "release-guest-gates.py"), "--out", $Out,
                  "--site", $Site, "--queue", $Queue, "--owner", $Owner, "--max-hours", "$MaxHours")
    if ($PreviousZip) { $gateArgs += @("--previous", $PreviousZip) }
    foreach ($leg in $Place) { $gateArgs += @("--place", $leg) }
    if ($DryRun) { $gateArgs += "--plan-only" }
    & $python @gateArgs
    $gateExit = $LASTEXITCODE
    $phases.Add(("guest-gates {0} {1:F0}s" -f $(if ($gateExit -eq 0) { "PASS" } else { "FAIL" }), $phase.Elapsed.TotalSeconds))
}
$state = if ($cutExit -eq 0 -and $gateExit -eq 0) { "PASS" } else { "FAIL" }
$phases.Add(("TOTAL {0} {1:F0}s" -f $state, $total.Elapsed.TotalSeconds))
if (Test-Path -LiteralPath $Out -PathType Container) {
    [IO.File]::WriteAllLines((Join-Path $Out "RELEASE-RUN-REPORT.txt"), [string[]]$phases, [Text.Encoding]::ASCII)
}
$phases | ForEach-Object { Write-Host $_ }
if ($state -ne "PASS") { exit 1 }
exit 0
