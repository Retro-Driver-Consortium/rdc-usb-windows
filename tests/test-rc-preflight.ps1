# test-rc-preflight.ps1 - certificate-free host checks of build-rc.ps1.
# Uses scratch scripts and child-process exits, as tests/test-checks.ps1
# does for check-helper-build.ps1. Also checks a missing NT 4.0 DDK
# after a mocked successful preflight. No kits, build or real certificates.
# Run: powershell -NoProfile -ExecutionPolicy Bypass -File tests\test-rc-preflight.ps1

$ErrorActionPreference = "Stop"
$powershell = (Get-Process -Id $PID).Path
$build = (Resolve-Path (Join-Path $PSScriptRoot "..\scripts\build-rc.ps1")).Path
$scratch = Join-Path ([IO.Path]::GetTempPath()) ("rdcu-rc-preflight-" + [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Path $scratch | Out-Null
$wrapper = Join-Path $scratch "mock.ps1"
$mock = @'
param([string]$Mode, [string]$Build)
$ErrorActionPreference = "Stop"
$global:created = $false
$global:removed = @{}
$global:subject = $null
$base = "CN=rdcu-nt guest reading throwaway test certificate"
function Get-ChildItem {
    param([string]$Path)
    if ($Mode -eq "store-fail" -or ($Mode -eq "enumeration-fail" -and $global:created)) { throw "store access denied" }
    if ($Path -notin @("Cert:\CurrentUser\My", "Cert:\CurrentUser\CA")) { throw "unexpected store" }
    # An earlier certificate of the guest packager, which the preflight must keep.
    [pscustomobject]@{ Thumbprint = "EXISTING"; Subject = $base }
    # Another run's preflight certificate, made after this run's snapshot.
    if ($Mode -eq "concurrent" -and $global:created) {
        [pscustomobject]@{ Thumbprint = "OTHERRUN"; Subject = "$base preflight 0123456789abcdef0123456789abcdef" }
    }
    if ($global:created -and -not ($Mode -eq "no-ca" -and $Path -eq "Cert:\CurrentUser\CA") -and -not $global:removed.ContainsKey("$Path\THROWAWAY")) {
        [pscustomobject]@{ Thumbprint = "THROWAWAY"; Subject = $global:subject }
    }
}
function New-SelfSignedCertificate {
    param($Type, $Subject, $KeyAlgorithm, $KeyLength, $HashAlgorithm, $KeySpec,
          $Provider, $KeyExportPolicy, $CertStoreLocation, $NotBefore, $NotAfter)
    if ($Type -ne "CodeSigningCert" -or $Subject -notmatch "^CN=rdcu-nt guest reading throwaway test certificate preflight [0-9a-f]{32}$" -or
        $KeyAlgorithm -ne "RSA" -or $KeyLength -ne 2048 -or $HashAlgorithm -ne "SHA1" -or
        $KeySpec -ne "Signature" -or $Provider -ne "Microsoft Enhanced Cryptographic Provider v1.0" -or
        $KeyExportPolicy -ne "NonExportable" -or $CertStoreLocation -ne "Cert:\CurrentUser\My" -or
        [Math]::Abs(($NotBefore - (Get-Date).AddYears(-3)).TotalSeconds) -gt 10 -or
        [Math]::Abs(($NotAfter - (Get-Date).AddYears(2)).TotalSeconds) -gt 10) { throw "wrong certificate parameters" }
    if ($Mode -eq "denied") { throw "access denied`r`nremote session" }
    $global:created = $true
    $global:subject = $Subject
    # Creation throws after creating the certificate: cleanup must still run.
    if ($Mode -in @("creation-throws", "both-fail")) { throw "creation throws after creating the certificate" }
    [pscustomobject]@{ Thumbprint = "THROWAWAY" }
}
function Test-Path {
    param([string]$LiteralPath)
    if ($Mode -eq "missing-nt4" -and $LiteralPath -notlike "Cert:*") {
        if ($LiteralPath -in @((Join-Path $PSScriptRoot "msvc\VC98\BIN\CL.EXE"),
                              (Join-Path $PSScriptRoot "w2kddk\libfre\i386\usbd.lib"),
                              (Join-Path $PSScriptRoot "wdk\bin\x86\amd64\cl.exe"))) { return $true }
        return (Microsoft.PowerShell.Management\Test-Path -LiteralPath $LiteralPath)
    }
    if (-not $global:created -or $LiteralPath -notmatch '^Cert:\\CurrentUser\\(CA|My)\\THROWAWAY$') {
        throw "unexpected certificate path"
    }
    if ($Mode -eq "no-ca" -and $LiteralPath -eq "Cert:\CurrentUser\CA\THROWAWAY") { return $false }
    return (-not $global:removed.ContainsKey($LiteralPath))
}
function Remove-Item {
    param([string]$LiteralPath, [switch]$DeleteKey)
    $store = if ($LiteralPath -eq "Cert:\CurrentUser\My\THROWAWAY") { "My" } else { "CA" }
    if (($store -eq "My") -ne [bool]$DeleteKey) { throw "wrong DeleteKey" }
    if ($Mode -eq "no-ca" -and $store -eq "CA") { throw "removing a certificate the store does not hold" }
    Write-Host "cleanup $store"
    if ($Mode -in @("ca-fail", "both-fail") -and $store -eq "CA") { throw "CA removal denied" }
    if ($Mode -eq "my-fail" -and $store -eq "My") { throw "My removal denied" }
    if ($Mode -ne "lingers") { $global:removed[$LiteralPath] = $true }
}
if ($Mode -eq "missing-nt4") {
    & $Build -Root $PSScriptRoot -Msvc (Join-Path $PSScriptRoot "msvc") -Nt4Ddk (Join-Path $PSScriptRoot "nt4ddk") `
        -W2kDdk (Join-Path $PSScriptRoot "w2kddk") -Wdk (Join-Path $PSScriptRoot "wdk")
} else {
    & $Build -PreflightOnly -Root "missing-root" -Msvc "missing-kit"
}
exit $LASTEXITCODE
'@
[IO.File]::WriteAllText($wrapper, ($mock -replace "`r?`n", "`r`n") + "`r`n", [Text.Encoding]::ASCII)
$failed = 0
$cases = @(
    @{ Mode = "missing-nt4"; Code = 1; Has = @("cleanup CA", "cleanup My", "kit NT 4.0 DDK is not there", "nt4ddk\lib\i386\free\USER32.LIB"); Lines = 3 },
    @{ Mode = "pass"; Code = 0; Has = @("cleanup CA", "cleanup My", "OK: Certificate preflight passed"); Lines = 3 },
    @{ Mode = "denied"; Code = 1; Has = @("access denied remote session"); Lines = 1 },
    @{ Mode = "store-fail"; Code = 1; Has = @("store access denied"); Lines = 1 },
    @{ Mode = "enumeration-fail"; Code = 1; Has = @("cleanup CA", "cleanup My", "store access denied"); Lines = 3 },
    @{ Mode = "no-ca"; Code = 0; Has = @("cleanup My", "OK: Certificate preflight passed"); Lines = 2 },
    @{ Mode = "ca-fail"; Code = 1; Has = @("cleanup CA", "cleanup My", "CA removal denied"); Lines = 3 },
    @{ Mode = "my-fail"; Code = 1; Has = @("cleanup CA", "cleanup My", "My removal denied"); Lines = 3 },
    @{ Mode = "lingers"; Code = 1; Has = @("still in the store CA", "still in the store My"); Lines = 3 },
    @{ Mode = "creation-throws"; Code = 1; Has = @("cleanup CA", "cleanup My", "creation throws after creating the certificate"); Lines = 3 },
    @{ Mode = "both-fail"; Code = 1; Has = @("cleanup CA", "cleanup My", "creation throws after creating the certificate", "CA removal denied"); Lines = 3 },
    @{ Mode = "concurrent"; Code = 0; Has = @("cleanup CA", "cleanup My", "OK: Certificate preflight passed"); Lines = 3 }
)
$oldDate = $env:RDCU_DRIVERVER_DATE
try {
    foreach ($case in $cases) {
        $env:RDCU_DRIVERVER_DATE = if ($case.Mode -eq "missing-nt4") { "02/03/2031" } else { $null }
        $output = @(& $powershell -NoProfile -ExecutionPolicy Bypass -File $wrapper -Mode $case.Mode -Build $build)
        $code = $LASTEXITCODE
        $text = $output -join "`n"
        $ok = $code -eq $case.Code -and $output.Count -eq $case.Lines
        foreach ($part in $case.Has) { if (-not $text.Contains($part)) { $ok = $false } }
        if ($case.Code -eq 1 -and $case.Mode -ne "missing-nt4") {
            if (@($output | Where-Object { $_ -like "ERROR: Certificate preflight failed:*" }).Count -ne 1 -or
                -not $text.Contains("Run the -Rc step in an interactive session.")) { $ok = $false }
        }
        if ($ok) { Write-Host "PASS $($case.Mode) (exit $code)" }
        else { $failed++; Write-Host "FAIL $($case.Mode) (exit $code): $text" }
    }
} finally {
    $env:RDCU_DRIVERVER_DATE = $oldDate
    # Only this run's new folder under TEMP is removed.
    Remove-Item -LiteralPath $scratch -Recurse -Force
}
Write-Host "$($cases.Count - $failed) of $($cases.Count) cases passed"
if ($failed -gt 0) { exit 1 }
exit 0
