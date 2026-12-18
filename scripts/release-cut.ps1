# Cut a detached candidate. The release password is never passed to a child.
[CmdletBinding()]
param(
    [string]$Tag = "",
    [string]$Commit = "",
    [switch]$DryRun,
    [switch]$WholeCheckSuite,
    [switch]$AllowScopeStrip,
    [string]$ScopeStripReason = "",
    [string]$Version = "",
    [Parameter(Mandatory=$true)][string]$ReleaseDate,
    [ValidateSet("98-up", "noboot", "full")][string]$ReleaseScope = "98-up",
    [Parameter(Mandatory=$true)][string]$Out,
    [Parameter(Mandatory=$true)][string]$CacheDir,
    [ValidateRange(1, 1024)][int]$Jobs = [Environment]::ProcessorCount,
    [string]$GateEvidence = "",
    [string]$Previous = "",
    [string]$Readme = "",
    [string]$CoreDir = $env:RDCU_CORE_ROOT,
    [string]$ClassDir = $env:RDCU_FUNCTION_DIR,
    [string]$BootInputs = $env:RDCU_BOOT_INPUTS,
    [ValidateSet("Release", "Test", "None")][string]$Sign = "None",
    [ValidatePattern('\A[0-9a-fA-F]{40}\z')][string]$SignerThumbprint,
    [string]$ReleaseKeyDir = "D:/OneDrive/git-projects/rdc-admin-release-sign-keys/rdc-usb-windows",
    [string]$TestPfx = $env:RDCU_TESTSIGN_PFX,
    [string]$TestPasswordFile = $env:RDCU_TESTSIGN_PASSWORD_FILE
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
. (Join-Path $PSScriptRoot "release-signing.ps1")

function Absolute([string]$Path) {
    $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Path)
}

if ($DryRun -and $Sign -eq "Release") { throw "Release signing is refused with -DryRun" }
if ([bool]$Tag -eq [bool]$Commit) { throw "Specify exactly one of -Tag and -Commit" }
if ($Commit -and (-not $DryRun -or $Commit -notmatch '\A[0-9a-fA-F]{40}\z')) {
    throw "-Commit requires 40 hexadecimal digits and -DryRun"
}
$day = [DateTime]::ParseExact($ReleaseDate, "yyyy-MM-dd", [Globalization.CultureInfo]::InvariantCulture)
if ($day.Year -lt 1980 -or $day.Year -gt 2049) { throw "Release date is outside the ZIP and CTL date range" }
if ($ReleaseScope -eq "full" -and -not $BootInputs) { throw "Full scope requires -BootInputs" }
if ($Sign -eq "Test" -and -not $SignerThumbprint) {
    throw "Test signing requires -SignerThumbprint with the test certificate's SHA-1 thumbprint"
}
if ($Sign -eq "Test" -and (-not $TestPfx -or -not $TestPasswordFile)) {
    throw "Test signing requires -TestPfx and -TestPasswordFile (or their RDCU variables)"
}
$Out = Absolute $Out
$CacheDir = Absolute $CacheDir
if ($CacheDir.TrimEnd('\') -eq $Out.TrimEnd('\') -or
    $CacheDir.StartsWith($Out.TrimEnd('\') + '\', [StringComparison]::OrdinalIgnoreCase)) {
    throw "-CacheDir must be outside -Out"
}
if (Test-Path -LiteralPath $Out) {
    if (-not (Test-Path -LiteralPath $Out -PathType Container) -or
        (Get-ChildItem -LiteralPath $Out -Force | Select-Object -First 1)) {
        throw "-Out must be absent or empty"
    }
}
$launcher = Split-Path -Parent $PSScriptRoot
if (-not $CoreDir) { $CoreDir = Join-Path $launcher "..\rdc-usb-core" }
if (-not $ClassDir) { $ClassDir = Join-Path $launcher "..\rdc-usb-function-drivers" }
$python = if ($env:RDCU_PYTHON) { $env:RDCU_PYTHON } else { "python" }
$cut = Join-Path $PSScriptRoot "release-cut.py"
$Sign = @{"Release"="Release"; "Test"="Test"; "None"="None"}[$Sign]
$prepareArgs = @("prepare", "--out", $Out, "--launcher", $launcher, "--core", (Absolute $CoreDir),
    "--function", (Absolute $ClassDir), "--cache", $CacheDir,
    "--date", $ReleaseDate, "--scope", $ReleaseScope, "--jobs", "$Jobs", "--sign", $Sign)
if ($DryRun) { $prepareArgs += "--dry-run" }
if ($WholeCheckSuite) { $prepareArgs += "--whole-check-suite" }
if ($AllowScopeStrip) { $prepareArgs += "--allow-scope-strip" }
if ($Tag) { $prepareArgs += "--tag=$Tag" }
if ($Commit) { $prepareArgs += "--commit=$Commit" }
if ($Version) { $prepareArgs += "--version=$Version" }
foreach ($arg in @(
    @("--gate-evidence", $GateEvidence), @("--previous", $Previous),
    @("--readme", $Readme), @("--boot-inputs", $BootInputs)
)) {
    if ($arg[1]) { $prepareArgs += @($arg[0], (Absolute $arg[1])) }
}

$releasePassword = $null
$savedDriverDate = $env:RDCU_DRIVERVER_DATE
$total = [Diagnostics.Stopwatch]::StartNew()
$hadReport = $false
$success = $false
try {
    if ($Sign -eq "Release") {
        # Fail before the long build when the key is missing; the password is asked later,
        # when the checks and the build have passed and signing is the next step.
        $ReleaseKeyDir = Absolute $ReleaseKeyDir
        $keyBase = Join-Path $ReleaseKeyDir "rdc-usb-windows-sha1-test-20000101-to-20391231"
        foreach ($keyFile in @("$keyBase.pfx", "$keyBase.cer")) {
            if (-not (Test-Path -LiteralPath $keyFile -PathType Leaf)) { throw "Release key file missing: $keyFile" }
        }
    }
    # The interpreter receives paths and release metadata only.
    [void][IO.Directory]::CreateDirectory($Out)
    $claim = [IO.File]::Open((Join-Path $Out ".cut"), [IO.FileMode]::CreateNew, [IO.FileAccess]::Write)
    $claim.Dispose()
    [void][IO.Directory]::CreateDirectory((Join-Path $Out "logs"))
    $report = Join-Path $Out "CUT-REPORT.txt"
    [IO.File]::WriteAllText($report, "", [Text.Encoding]::ASCII)
    $hadReport = $true
    # The reason travels in the environment, so quotes in it survive the PS 5.1 argument
    # split; both variables are put back as they were, whatever the cut does.
    $savedReason = $env:RDCU_SCOPE_STRIP_REASON
    $savedMarker = $env:RDCU_SCOPE_STRIP_FROM_WRAPPER
    try {
        if ($AllowScopeStrip) {
            $env:RDCU_SCOPE_STRIP_REASON = $ScopeStripReason
            $env:RDCU_SCOPE_STRIP_FROM_WRAPPER = "1"
        }
        & $python -I -B $cut @prepareArgs
    } finally {
        $env:RDCU_SCOPE_STRIP_REASON = $savedReason
        $env:RDCU_SCOPE_STRIP_FROM_WRAPPER = $savedMarker
    }
    if ($LASTEXITCODE -ne 0) { throw "Release preparation failed. See $report" }

    $metadata = Get-Content -LiteralPath (Join-Path $Out "cut.json") -Raw | ConvertFrom-Json
    if ($Sign -eq "Release") {
        # The cut stops here and asks: signing is the maintainers' step.
        Write-Host "Checks and build passed. Signing is the maintainers' step."
        $releasePassword = Read-Host "Password for the Windows release key" -AsSecureString
        if ($null -eq $releasePassword -or $releasePassword.Length -eq 0) { throw "An empty password is refused" }
        $releasePassword.MakeReadOnly()
    }
    $log = Join-Path $Out "logs\sign.log"
    $elapsed = [Diagnostics.Stopwatch]::StartNew()
    $signed = $false
    try {
        $stage = Join-Path $Out "signed-base"
        if (-not $metadata.PSObject.Properties["unsigned"] -or
            -not (Test-Path -LiteralPath $stage -PathType Container)) {
            throw "The unsigned signing stage is missing."
        }
        $expected = @($metadata.unsigned.PSObject.Properties | ForEach-Object { $_.Name })
        $files = @(Get-ChildItem -LiteralPath $stage -Recurse -File |
            Where-Object { $_.FullName -ne (Join-Path $stage "SHA256.TXT") })
        $actual = @($files | ForEach-Object { $_.FullName.Substring($stage.Length + 1).Replace('\', '/') })
        if (-not $expected.Count -or -not $actual.Count -or
            @(Compare-Object $expected $actual -CaseSensitive).Count -or
            @($files | Where-Object Length -eq 0).Count) {
            throw "The signing stage differs from the unsigned inventory."
        }
        if ($Sign -eq "None") {
            [IO.File]::WriteAllLines($log, [string[]]@("Sign None selected."), [Text.Encoding]::ASCII)
        } else {
            $env:RDCU_DRIVERVER_DATE = $day.ToString("MM/dd/yyyy", [Globalization.CultureInfo]::InvariantCulture)
            $parameters = @{
                Package = Join-Path $Out "signed-base"
                CutPlan = Join-Path $Out "signing-plan.json"
                Release = $true
            }
            $signer = Join-Path $metadata.tooling "sign-test.ps1"
            if ($Sign -eq "Release") {
                $key = Join-Path $ReleaseKeyDir "rdc-usb-windows-sha1-test-20000101-to-20391231"
                $parameters.Pfx = "$key.pfx"
                $parameters.ReleaseCertificate = "$key.cer"
                Invoke-ReleaseCutSigning $signer $parameters $log $releasePassword
            } else {
                $parameters.Pfx = Absolute $TestPfx
                $parameters.PasswordFile = Absolute $TestPasswordFile
                Invoke-ReleaseCutSigning $signer $parameters $log
            }
        }
        $signed = $true
    } catch {
        if (-not $DryRun) { throw }
        if (-not (Test-Path -LiteralPath $log)) {
            [IO.File]::WriteAllText($log, "Signing failed before invoking the signer.", [Text.Encoding]::ASCII)
        }
    } finally {
        $state = if ($signed) { "PASS" } else { "FAIL" }
        Add-Content -LiteralPath $report -Encoding ASCII -Value ("sign {0} {1:F1}s {2}" -f $state,$elapsed.Elapsed.TotalSeconds,$log)
        if ($null -ne $releasePassword) { $releasePassword.Dispose(); $releasePassword = $null }
    }

    $verifySigner = @()
    if ($PSBoundParameters.ContainsKey("SignerThumbprint")) {
        $verifySigner = @("--signer-thumbprint", $SignerThumbprint)
    }
    & $python -I -B $cut finish --out $Out @verifySigner
    if ($LASTEXITCODE -ne 0) { throw "Release verification or record failed. See $report" }
    $success = -not (Select-String -LiteralPath $report -Pattern '^[a-z][a-z0-9-]* FAIL ' -CaseSensitive -Quiet)
} finally {
    if ($null -ne $releasePassword) { $releasePassword.Dispose() }
    $env:RDCU_DRIVERVER_DATE = $savedDriverDate
    if ($hadReport) {
        $state = if ($success) { "PASS" } else { "FAIL" }
        $fail = @(Select-String -LiteralPath $report -Pattern '^[a-z][a-z0-9-]* FAIL ' -CaseSensitive).Count
        $warn = @(Select-String -LiteralPath $report -Pattern '^[a-z][a-z0-9-]* WARN ' -CaseSensitive).Count
        Add-Content -LiteralPath $report -Encoding ASCII -Value ("TOTAL {0} {1:F1}s {2} FAIL {3} WARN {4}" -f $state,$total.Elapsed.TotalSeconds,$report,$fail,$warn)
    }
}
if (-not $success) {
    Write-Host "Release cut finished with failures. See $report"
    exit 1
}
Write-Host "Release cut completed. See $report"
exit 0
