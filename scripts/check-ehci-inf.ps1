# Hold the source or staged rdcuehci.inf to design record 0015.
[CmdletBinding()]
param(
    [string]$Path = ""
)

$ErrorActionPreference = "Stop"
if ($Path -eq "") { $Path = Join-Path $PSScriptRoot "..\src\wdm\ehci\rdcuehci.inf" }
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force

$sections = @{}
$section = ""
$pciIds = @()
foreach ($l in [System.IO.File]::ReadAllLines((Resolve-Path -LiteralPath $Path).Path)) {
    $t = ($l -replace ";.*$", "").Trim()
    if ($t -match "^\[(.+)\]$") {
        $section = $Matches[1].Trim()
        if (-not $sections.ContainsKey($section)) { $sections[$section] = @() }
        continue
    }
    if ($t -eq "" -or $section -eq "") { continue }
    $sections[$section] += $t
    foreach ($m in [regex]::Matches($t, '(?i)PCI\\[A-Z0-9_&]+')) { $pciIds += $m.Value }
}

$failed = $false
function Fail([string]$Message) {
    Write-Err ("{0}: {1}" -f $Path, $Message)
    $script:failed = $true
}

$interrupts = @(@($sections["Ehci.Settings.AddReg"]) -match '^(?:HKR|HKLM)\s*,[^,]*,\s*"?RdcUsbInterruptMode"?\s*(,|$)')
if ($interrupts.Count -ne 1 -or $interrupts[0] -notmatch '^HKR\s*,\s*,\s*"?RdcUsbInterruptMode"?\s*,\s*0x00010003\s*,\s*0$') {
    Fail "[Ehci.Settings.AddReg] must write RdcUsbInterruptMode once as DWORD 0"
}

if ((@($sections["Manufacturer"]) -match '^%Mfg%\s*=\s*EhciModels\s*,\s*NTx86\.5\.1\s*,\s*NTx86\.6\.0$').Count -eq 0) {
    Fail "[Manufacturer] must name the undecorated, XP and Vista models"
}
if (-not $sections.ContainsKey("EhciModels.NTx86.6.0") -or $sections["EhciModels.NTx86.6.0"].Count -ne 0) {
    Fail "[EhciModels.NTx86.6.0] must be present and empty"
}
foreach ($models in @("EhciModels", "EhciModels.NTx86.5.1")) {
    if ((@($sections[$models]) -match '^%EhciDesc%\s*=\s*Ehci\.Dev\s*,\s*PCI\\CC_0C0320$').Count -eq 0) {
        Fail "[$models] must match the EHCI PCI class to Ehci.Dev"
    }
}
$otherPci = @($pciIds | Where-Object { $_ -ne "PCI\CC_0C0320" } | Sort-Object -Unique)
if ($otherPci.Count -gt 0) {
    Fail "PCI\CC_0C0320 is the only PCI id allowed (found $($otherPci -join ', '))"
}

$layout = @(@($sections["Version"]) -match '^LayoutFile\s*=')
$dest = @(@($sections["DestinationDirs"]) -match '^Ehci\.CopyOS\s*=')
if ($layout.Count -ne 1 -or $layout[0] -notmatch '^LayoutFile\s*=\s*layout\.inf$' -or
    $dest.Count -ne 1 -or $dest[0] -notmatch '^Ehci\.CopyOS\s*=\s*10\s*,\s*System32\\Drivers$') {
    Fail "Ehci.CopyOS must use layout.inf and target System32\Drivers"
}
$copyOS = $sections["Ehci.CopyOS"]
if ($null -eq $copyOS -or $copyOS.Count -ne 1 -or
    $copyOS[0] -notmatch '^usbd\.sys\s*,\s*,\s*,\s*(?:0*16|0x0*10)$') {
    Fail "[Ehci.CopyOS] must copy only usbd.sys with COPYFLG_NO_OVERWRITE"
}

$controllerSections = @("Ehci.Dev", "Ehci.Dev.NTx86")
foreach ($controller in $controllerSections) {
    $copyLines = @(@($sections[$controller]) -match '^CopyFiles\s*=')
    if ($copyLines.Count -eq 1) {
        $copyLists = @(($copyLines[0] -split '=', 2)[1] -split ',' | ForEach-Object { $_.Trim() -replace '^"([^"]+)"$', '$1' })
        if ($copyLists.Count -eq 2 -and $copyLists -contains "Ehci.CopyFiles" -and
            $copyLists -contains "Ehci.CopyOS") { continue }
    }
    Fail "[$controller] must queue both driver and Windows files"
}
foreach ($name in $sections.Keys) {
    foreach ($line in $sections[$name]) {
        if ($controllerSections -notcontains $name -and $line -match '^CopyFiles\s*=(.*)$') {
            $copyLists = @($Matches[1] -split ',' | ForEach-Object { $_.Trim() -replace '^"([^"]+)"$', '$1' })
            if ($copyLists -contains "Ehci.CopyOS") {
                Fail "[$name] queues Ehci.CopyOS outside the controller install sections"
            }
        }
        if ($name -match '^SourceDisksFiles(?:\.|$)' -and $line -match '^"?usbd\.sys"?\s*=') {
            Fail "[$name] lists usbd.sys as a package file"
        }
    }
}
if ($failed) { exit 1 }
Write-Ok ("{0}: EHCI models and Windows-source usbd.sys copy rules hold" -f $Path)
exit 0
