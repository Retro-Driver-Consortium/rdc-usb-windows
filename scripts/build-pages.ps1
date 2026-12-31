# The Windows 95 Device Manager provider (design record 0095).
[CmdletBinding()]
param(
    [string]$Root = "",
    [string]$Watcom = "",
    [string]$Ddk95 = "",
    [string]$Out = ""
)

$ErrorActionPreference = "Stop"
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
Import-Module (Join-Path $PSScriptRoot "build-programs.psm1") -Force
if (!$Root) { $Root = Get-RepoRoot }
if (!$Out) { $Out = Join-Path $Root "out\pages\win16" }
if (!$Ddk95) { $Ddk95 = if ($env:RDCU_W95DDK) { $env:RDCU_W95DDK } else { Join-Path $Root "tools\win95ddk" } }
$Ddk95 = (Resolve-Path -LiteralPath $Ddk95).Path
if (Test-Path -LiteralPath (Join-Path $Ddk95 "tree\inc16") -PathType Container) {
    $Ddk95 = Join-Path $Ddk95 "tree"
}
$kits = Get-Kits $Root "" "" $Watcom

$stage = Join-Path $Out "stage"
[void](New-Item -ItemType Directory -Path $stage -Force)
Copy-Item -Path (Join-Path $Root "src\wdm\pages\*") -Destination $stage -Force
Copy-Item -LiteralPath (Join-Path $Root "src\wdm\rdcu_perf.h"),(Join-Path $Root "src\include\rdcu_version.h") -Destination $stage -Force
Copy-Item -LiteralPath (Join-Path $Ddk95 "lib\setupx.lib"),(Join-Path $Ddk95 "lib\commctrl.lib") -Destination $stage -Force
$target = Join-Path $Out "rdcupg.dll"
if (Test-Path -LiteralPath $target) { Remove-Item -LiteralPath $target -Force }
$flags = "-bt=windows -ml -zW -zu -s -wx -we -zq -oas -i=""$Ddk95\inc16"""
$program = @{
    Name = "rdcupg.dll"; Tool = "watcom"; Dir = "stage"; Output = "rdcupg.dll"; Held = @{}
    Units = @(@{ File = "rdcupg.c"; Flags = $flags })
    Steps = @(
        @{ Command = "wcc $flags rdcupg.c"; Reads = @("rdcupg.c", "rdcupg.h", "rdcu_perf.h") }
        @{ Command = "wlink system windows_dll option quiet name rdcupg.dll file rdcupg.obj export WEP.1 resident library setupx.lib,commctrl.lib"; Reads = @() }
        @{ Command = "wrc -q -bt=windows -i=""$Ddk95\inc16"" rdcupg.rc rdcupg.dll"; Reads = @("rdcupg.rc", "rdcupg.ver") }
    )
}
$why = New-Win16Version $kits $stage "rdcupg"
if ($null -ne $why) { Write-Err "rdcupg.dll: not built: $why"; exit 1 }
$r = Invoke-Program $kits $Out $program
$r.Report | Write-Host
if (!$r.Built) { exit 1 }
Move-Item -LiteralPath $r.Image -Destination $target
