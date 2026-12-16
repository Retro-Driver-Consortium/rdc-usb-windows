# Check the tool command using the same environment as its invocation.
function Get-ReleaseAuditPython {
    if ($env:RDCU_RELEASE_AUDIT_PYTHON) { return $env:RDCU_RELEASE_AUDIT_PYTHON }
    if ($env:RDCU_PYTHON) { return $env:RDCU_PYTHON }
    return "python.exe"
}

function Get-ReleaseCommandCheck([int]$Line, [int]$WarningLevel = 3) {
    if ($env:RDCU_RELEASE_BUILD -ne "1") { return }
    $python = Get-ReleaseAuditPython
    return ('"{0}" -I -B "{1}\build-release.py" --audit-command "%~f0" {2} {3} || exit /b 1' -f $python, $PSScriptRoot, $Line, $WarningLevel)
}

function Assert-ReleaseBatch([string]$Path) {
    if ($env:RDCU_RELEASE_BUILD -ne "1") { return }
    $python = Get-ReleaseAuditPython
    & $python -I -B (Join-Path $PSScriptRoot "build-release.py") --audit-batch $Path | Out-Host
    if ($LASTEXITCODE -ne 0) { throw "Release batch audit failed" }
}

function Assert-ReleaseCommand([string]$Command, [int]$WarningLevel = 3, [switch]$Stage) {
    if ($env:RDCU_RELEASE_BUILD -ne "1") { return }
    $python = Get-ReleaseAuditPython
    $audit = Join-Path $PSScriptRoot "build-release.py"
    if ($Stage) {
        & $python -I -B $audit --audit-stage $Command | Out-Host
    } else {
        $OutputEncoding = [Text.UTF8Encoding]::new($false)
        $Command | & $python -I -B $audit --audit-stdin $WarningLevel | Out-Host
    }
    if ($LASTEXITCODE -ne 0) { throw "Release command audit failed" }
}

# Run a direct tool under the same batch and runtime audits as a kit build.
function Invoke-ReleaseTool([string]$Name, [string]$Exe, [string[]]$Arguments) {
    if ($env:RDCU_RELEASE_BUILD -eq "1") {
        $parts = @($Exe) + $Arguments
        $quoted = foreach ($part in $parts) {
            if ($part -cmatch '["%\r\n\u0080-\uFFFF]') {
                throw "Cannot encode tool argument in release batch: $part"
            }
            '"' + $part + '"'
        }
        $releaseBuildCommand = $quoted -join " "
        $batch = Join-Path (Get-Location).Path "$Name.cmd"
        $log = Join-Path (Get-Location).Path "$Name.log"
        $lines = @(
            "@echo off"
            (Get-ReleaseCommandCheck 3)
            "$releaseBuildCommand > $Name.log 2>&1 || exit /b 1"
        )
        [IO.File]::WriteAllLines($batch, $lines, [Text.Encoding]::ASCII)
        Assert-ReleaseBatch $batch
        if (Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log }
        & cmd.exe /d /v:off /c ('"{0}"' -f $batch)
        if ($LASTEXITCODE -ne 0) {
            if (Test-Path -LiteralPath $log) { Get-Content -LiteralPath $log | Out-Host }
            throw "$Exe failed (exit $LASTEXITCODE)"
        }
        if ((Get-Item -LiteralPath $log).Length -gt 0) {
            & (Join-Path $PSScriptRoot "check-build-warnings.ps1") -Log $log -IncludeLinker | Out-Host
        }
    } else {
        & $Exe @Arguments
    }
    if ($LASTEXITCODE -ne 0) { throw "$Exe failed (exit $LASTEXITCODE)" }
}
