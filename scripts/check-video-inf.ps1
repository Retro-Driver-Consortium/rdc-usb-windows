# Hold the source or staged rdcuvdu.inf to design record 0062, section 3.
[CmdletBinding()]
param(
    [string]$Path = ""
)

$ErrorActionPreference = "Stop"
if ($Path -eq "") { $Path = Join-Path $PSScriptRoot "..\src\wdm\class\rdcuvdu.inf" }
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force

$sections = @{}
$section = ""
foreach ($line in [System.IO.File]::ReadAllLines((Resolve-Path -LiteralPath $Path).Path)) {
    $line = ($line -replace ";.*$", "").Trim()
    if ($line -match '^\[(.+)\]$') {
        $section = $Matches[1].Trim()
        if (-not $sections.ContainsKey($section)) { $sections[$section] = @() }
        continue
    }
    if ($line -eq "" -or $section -eq "") { continue }
    $sections[$section] += $line
}

$failed = $false
function Fail([string]$Message) {
    Write-Err ("${Path}: $Message")
    $script:failed = $true
}

$layout = @(@($sections["Version"]) -match '^LayoutFile\s*=')
if ($layout.Count -ne 1 -or
    $layout[0] -notmatch '^LayoutFile\s*=\s*layout\.inf\s*,\s*layout1\.inf\s*,\s*layout2\.inf$') {
    Fail "[Version] must use layout.inf,layout1.inf,layout2.inf"
}
$dest = @(@($sections["DestinationDirs"]) -match '^Driver\.CopyOS\s*=')
if ($dest.Count -ne 1 -or $dest[0] -notmatch '^Driver\.CopyOS\s*=\s*10\s*,\s*System32\\Drivers$') {
    Fail "[DestinationDirs] must target System32\Drivers for Driver.CopyOS"
}
$copyOS = $sections["Driver.CopyOS"]
if ($null -eq $copyOS -or $copyOS.Count -ne 1 -or
    $copyOS[0] -notmatch '^stream\.sys\s*,\s*,\s*,\s*(?:0*16|0x0*10)$') {
    Fail "[Driver.CopyOS] must copy only stream.sys with COPYFLG_NO_OVERWRITE"
}

foreach ($name in $sections.Keys) {
    foreach ($line in $sections[$name]) {
        if ($name -match '^SourceDisksFiles(?:\.|$)' -and $line -match '^"?stream\.sys"?\s*=') {
            Fail "[$name] lists stream.sys as a package file"
        }
        if ($name -ne "Driver" -and $line -match '^CopyFiles\s*=(.*)$') {
            $copyLists = @($Matches[1] -split ',' | ForEach-Object { $_.Trim() -replace '^"([^"]+)"$', '$1' })
            if ($copyLists -contains "Driver.CopyOS" -or $copyLists -contains "@stream.sys") {
                Fail "[$name] queues the Windows-source copy outside [Driver]"
            }
        }
    }
}
$copy9x = @(@($sections["Driver"]) -match '^CopyFiles\s*=')
$copyLists = @(
    if ($copy9x.Count -eq 1) {
        ($copy9x[0] -split '=', 2)[1] -split ',' | ForEach-Object { $_.Trim() -replace '^"([^"]+)"$', '$1' }
    }
)
if ($copyLists.Count -ne 2 -or $copyLists -notcontains "Driver.Copy" -or $copyLists -notcontains "Driver.CopyOS") {
    Fail "[Driver] must queue both driver and Windows files"
}
$copyNt = @(@($sections["Driver.NT"]) -match '^CopyFiles\s*=')
if ($copyNt.Count -ne 1 -or $copyNt[0] -notmatch '^CopyFiles\s*=\s*(?:Driver\.Copy|"Driver\.Copy")$') {
    Fail "[Driver.NT] must queue only Driver.Copy"
}
$driverCopy = $sections["Driver.Copy"]
if ($null -eq $driverCopy -or $driverCopy.Count -ne 1 -or $driverCopy[0] -ne "rdcuvdu.sys") {
    Fail "[Driver.Copy] must copy only rdcuvdu.sys"
}

if ($failed) { exit 1 }
Write-Ok ("${Path}: Windows-source stream.sys copy rules hold")
exit 0
