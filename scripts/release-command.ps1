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
