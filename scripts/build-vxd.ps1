# build-vxd.ps1 - builds RDCUPFW.VXD (src\vxd\pfw) for Windows 98 SE and ME.
# The Windows 95 host, RDCUHCD.VXD, was retired from this folder (roadmap
# question 493, task 25.9); Windows 95 is served by this project's WDM drivers
# on rdc-winwdm.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build-vxd.ps1
#       [-Root <tree>] [-Watcom <dir>] [-W98Ddk <dir>]
#
# build-pfw.ps1 uses Open Watcom 2 and the Windows 98 SE DDK linker.
# -Watcom and -W98Ddk are passed through when given.
#
# Output: out\vxd\x86\RDCUPFW.VXD and its test build under out\vxd\x86\qemu.
# The build clears out\vxd from an earlier run first.

[CmdletBinding()]
param(
    [string]$Root = "",
    [string]$Watcom = "",
    [string]$W98Ddk = "",
    [switch]$Shipped
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path

$out = Join-Path $Root "out\vxd"
if (Test-Path -LiteralPath $out) { Remove-Item -Recurse -Force -LiteralPath $out }

$kits = @()
if ($Shipped) { $kits += "-Shipped" }
if ($Watcom -ne "") { $kits += @("-Watcom", $Watcom) }
if ($W98Ddk -ne "") { $kits += @("-W98Ddk", $W98Ddk) }

# src\vxd\pfw: RDCUPFW.VXD of Windows 98 SE and ME, in its own script.
& (Get-Process -Id $PID).Path -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "build-pfw.ps1") -Root $Root @kits
if ($LASTEXITCODE -ne 0) { Write-Err "build-pfw.ps1 failed ($LASTEXITCODE)"; exit 1 }
exit 0
