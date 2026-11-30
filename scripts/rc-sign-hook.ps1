# rc-sign-hook.ps1 - the release candidate's signing hook, called by
# scripts\build-rc.ps1 once, after out\rc is collected and before its
# manifest is made:
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\rc-sign-hook.ps1
#       -Rc <out\rc> [-Root <tree>] [-PasswordFile <file>] [-Pfx <file>]
#       [-Wdk <WDK 7.1 folder>]
#
# With no -PasswordFile it signs nothing and says so. With one, it makes
# <Rc>\pkg64\release and <Rc>\pkg64\qemu as copies of <Rc>\release and
# <Rc>\qemu, and runs scripts\sign-test.ps1 over each copy with the test key
# (-Pfx, else RDCU_TESTSIGN_PFX) and -PasswordFile, which gives each copy its
# signed nt-x64\ (cm\ and cm\tbnet\ folders too) and its 64-bit F6 floppy.
# It passes -Release so the candidate's RDCU_DRIVERVER_DATE is required.
# The unsigned folders are left as built. The key and the password file are
# outside the repository, as sign-test.ps1 requires; nothing of either is
# printed. It prints a line starting "SIGNED:" for each package signed, which
# the manifest reads to say the candidate is signed.

[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Rc,
    [string]$Root = "",
    [string]$PasswordFile = "",
    [string]$Pfx = "",
    [string]$Wdk = ""
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
if ($PasswordFile -eq "") {
    Write-Output "rc-sign-hook: nothing signed (no -PasswordFile); $Rc is as built"
    exit 0
}
if ($Root -eq "") { $Root = Split-Path -Parent $PSScriptRoot }
$signTest = Join-Path $PSScriptRoot "sign-test.ps1"
if (-not (Test-Path -LiteralPath $signTest -PathType Leaf)) { Write-Error "scripts\sign-test.ps1 is not there"; exit 1 }
if (-not (Select-String -LiteralPath $signTest -Pattern '\$PasswordFile' -Quiet)) { Write-Error "scripts\sign-test.ps1 has no -PasswordFile: the test signing is not in this tree"; exit 1 }
$powershell = (Get-Process -Id $PID).Path
foreach ($fl in @("release", "qemu")) {
    $src = Join-Path $Rc $fl
    $dst = Join-Path $Rc "pkg64\$fl"
    New-Item -ItemType Directory -Path $dst -Force | Out-Null
    Copy-Item -Path (Join-Path $src "*") -Destination $dst -Recurse -Force
    $args2 = @("-Package", $dst, "-PasswordFile", $PasswordFile, "-Release")
    if ($Pfx -ne "") { $args2 += @("-Pfx", $Pfx) }
    if ($Wdk -ne "") { $args2 += @("-Wdk", $Wdk) }
    & $powershell -NoProfile -ExecutionPolicy Bypass -File $signTest @args2 | ForEach-Object { Write-Output "sign-test: $_" }
    if ($LASTEXITCODE -ne 0) { Write-Error "scripts\sign-test.ps1 failed over $dst (exit $LASTEXITCODE)"; exit 1 }
    Write-Output "SIGNED: pkg64\$fl"
}
exit 0
