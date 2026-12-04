[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$WindowsDir,
    [Parameter(Mandatory=$true)][string]$CoreDir,
    [Parameter(Mandatory=$true)][string]$ClassDir,
    [Parameter(Mandatory=$true)][string]$Out,
    [Parameter(Mandatory=$true)][string]$CacheDir,
    [Parameter(Mandatory=$true)][string]$WorktreeParent,
    [Parameter(Mandatory=$true)][string]$HeavyLock,
    [string]$Lane = "release-cut-$PID",
    [string]$Branch = "0.1.3.0",
    [string]$ReleaseDate = (Get-Date -Format "yyyy-MM-dd"),
    [string]$Commit,
    [string]$Readme,
    [string]$FillSignWin,
    [switch]$DryRun,
    [switch]$KeepCandidate,
    [switch]$BumpClassPin,
    [switch]$BumpCorePins
)

$ErrorActionPreference = "Stop"
$pythonName = if ($env:RDCU_PYTHON) { $env:RDCU_PYTHON } else { "python" }
$python = Get-Command -Name $pythonName -CommandType Application | Select-Object -First 1
$argsForRun = @("--windows", $WindowsDir, "--core", $CoreDir, "--function", $ClassDir,
    "--out", $Out, "--cache", $CacheDir, "--worktree-parent", $WorktreeParent,
    "--heavy-lock", $HeavyLock, "--lane", $Lane, "--branch", $Branch, "--date", $ReleaseDate)
if ($Commit) { $argsForRun += "--commit=$Commit" }
if ($Readme) { $argsForRun += "--readme=$Readme" }
if ($FillSignWin) { $argsForRun += "--fill-sign-win=$FillSignWin" }
if ($DryRun) { $argsForRun += "--dry-run" }
if ($KeepCandidate) { $argsForRun += "--keep-candidate" }
if ($BumpClassPin) { $argsForRun += "--bump-class-pin" }
if ($BumpCorePins) { $argsForRun += "--bump-core-pins" }
& $python.Source -I -B (Join-Path $PSScriptRoot "cut-run.py") @argsForRun
exit $LASTEXITCODE
