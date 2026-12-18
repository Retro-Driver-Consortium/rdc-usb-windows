# Text check of the native Windows 95 network INF: it copies nothing, because Setup stages the image in SYSTEM.
# Binding and loading the staged image are guest outcomes, not read here.
[CmdletBinding()]
param([string]$Root = "")

$ErrorActionPreference = "Stop"
if ($Root -eq "") { $Root = Join-Path $PSScriptRoot "../.." }
$path = Join-Path $Root "src/wdm/net/ndisn/rdcun95.inf"
$lines = Get-Content -LiteralPath $path

$sections = @{}
$current = ""
foreach ($line in $lines) {
    $text = ($line -replace ';.*$', '').Trim()
    if ($text -eq "") { continue }
    if ($text -match '^\[(.+)\]$') {
        $current = $Matches[1].ToLowerInvariant()
        if (-not $sections.ContainsKey($current)) { $sections[$current] = New-Object System.Collections.ArrayList }
    } elseif ($current -ne "") {
        [void]$sections[$current].Add($text)
    }
}

$faults = New-Object System.Collections.ArrayList
foreach ($name in $sections.Keys) {
    if ($name -match '^(sourcedisksnames|sourcedisksfiles|destinationdirs)(\.|$)' -or $name -match 'copyfiles') {
        [void]$faults.Add("unexpected section [$name]")
    }
    foreach ($text in $sections[$name]) {
        if ($text -match '^CopyFiles\s*=') { [void]$faults.Add("unexpected $text in [$name]") }
    }
}
function Need([string]$section, [string]$entry) {
    if (-not $sections.ContainsKey($section) -or $sections[$section] -notcontains $entry) {
        [void]$faults.Add("missing $entry in [$section]")
    }
}
Need "version" "Class=Net"
Need "version" "Provider=%RDC%"
Need "version" "DriverVer=@DRIVERVER_DATE@,@RDCU_WINDOWS_VERSION@"
Need "version" 'Signature="$CHICAGO$"'
Need "manufacturer" '%RDC%=RDC'
Need "rdc" '%NetDesc%=Net.Install,RDCUCM\TBNET'
Need "net.install" "AddReg=Net.Reg"
Need "net.reg" 'HKR,,DeviceVxDs,,rdcun95.sys'
Need "net.reg" 'HKR,,DevLoader,,*ndis'
Need "net.reg" 'HKR,,EnumPropPages,,"netdi.dll,EnumPropPages"'
Need "net.reg" 'HKR,NDIS,LogDriverName,,RDCUN95'
Need "net.reg" 'HKR,NDIS,MajorNdisVersion,1,03'
Need "net.reg" 'HKR,NDIS,MinorNdisVersion,1,0A'
Need "net.reg" 'HKR,,RdcUsbNetWaitSeconds,0x00000002,"30"'
Need "net.reg" 'HKR,Ndi,DeviceID,,"RDCUCM\TBNET"'
Need "net.reg" 'HKR,Ndi\Install,ndis3,,Net.Ndis3'
Need "net.reg" 'HKR,Ndi\Interfaces,DefUpper,,ndis3'
Need "net.reg" 'HKR,Ndi\Interfaces,DefLower,,ethernet'
Need "net.reg" 'HKR,Ndi\Interfaces,UpperRange,,ndis3'
Need "net.reg" 'HKR,Ndi\Interfaces,LowerRange,,ethernet'
Need "strings" 'RDC="Retro Driver Consortium"'
Need "strings" 'NetDesc="USB4 and Thunderbolt Network (RDC)"'
function Get-DuplicateKeyFaults([hashtable]$sections) {
    # A second row for the same registry value can overwrite the binding.
    $registryKeys = foreach ($text in $sections["net.reg"]) {
        $fields = $text -split ',(?=(?:[^"]*"[^"]*")*[^"]*$)', 4
        if ($fields.Count -ge 3) {
            ($fields[0..2] | ForEach-Object { $_.Replace('"', '').Trim() }) -join ','
        }
    }
    foreach ($key in @(
        "HKR,,DeviceVxDs", "HKR,,DevLoader", "HKR,Ndi,DeviceID", "HKR,NDIS,LogDriverName", "HKR,Ndi\Install,ndis3",
        "HKR,NDIS,MajorNdisVersion",
        "HKR,NDIS,MinorNdisVersion",
        "HKR,Ndi\Interfaces,DefUpper",
        "HKR,Ndi\Interfaces,DefLower",
        "HKR,Ndi\Interfaces,UpperRange",
        "HKR,Ndi\Interfaces,LowerRange"
    )) {
        $rows = @($registryKeys | Where-Object { $_ -eq $key })
        if ($rows.Count -ne 1) { "[net.reg] has $($rows.Count) rows for $key" }
    }
    foreach ($key in @("Class", "Provider", "DriverVer", "Signature")) {
        $pattern = '^' + [regex]::Escape($key) + '\s*='
        $rows = @($sections["version"] | Where-Object { $_ -match $pattern })
        if ($rows.Count -ne 1) { "[version] has $($rows.Count) rows for $key" }
    }
}
foreach ($fault in (Get-DuplicateKeyFaults $sections)) { [void]$faults.Add($fault) }
if (-not $sections.ContainsKey("net.ndis3")) { [void]$faults.Add("missing section [net.ndis3]") }
elseif ($sections["net.ndis3"].Count -ne 0) { [void]$faults.Add("[net.ndis3] is not empty") }
if ($faults.Count -ne 0) {
    throw ("rdcun95.inf: " + ($faults -join "; "))
}
foreach ($case in @(
    @{ Section = 'net.reg'; Entry = 'HKR, , DeviceVxDs,0,other.sys'; Fault = '[net.reg] has 2 rows for HKR,,DeviceVxDs' },
    @{ Section = 'net.reg'; Entry = 'HKR,NDIS,MajorNdisVersion,1,05'; Fault = '[net.reg] has 2 rows for HKR,NDIS,MajorNdisVersion' },
    @{ Section = 'net.reg'; Entry = 'HKR,NDIS,MinorNdisVersion,1,00'; Fault = '[net.reg] has 2 rows for HKR,NDIS,MinorNdisVersion' },
    @{ Section = 'net.reg'; Entry = 'HKR,Ndi\Interfaces,DefUpper,,other'; Fault = '[net.reg] has 2 rows for HKR,Ndi\Interfaces,DefUpper' },
    @{ Section = 'net.reg'; Entry = 'HKR,Ndi\Interfaces,DefLower,,other'; Fault = '[net.reg] has 2 rows for HKR,Ndi\Interfaces,DefLower' },
    @{ Section = 'net.reg'; Entry = 'HKR,Ndi\Interfaces,UpperRange,,other'; Fault = '[net.reg] has 2 rows for HKR,Ndi\Interfaces,UpperRange' },
    @{ Section = 'net.reg'; Entry = 'HKR,Ndi\Interfaces,LowerRange,,other'; Fault = '[net.reg] has 2 rows for HKR,Ndi\Interfaces,LowerRange' },
    @{ Section = 'version'; Entry = 'Class = Other'; Fault = '[version] has 2 rows for Class' }
)) {
    $mutated = $sections.Clone()
    $mutated[$case.Section] = @($sections[$case.Section]) + $case.Entry
    if (@(Get-DuplicateKeyFaults $mutated) -notcontains $case.Fault) {
        throw "rdcun95.inf self-test missed duplicate: $($case.Entry)"
    }
}
Write-Host "OK: rdcun95.inf text: no copy of files, no source disk, no destination directory; the manufacturer, model, binding and interface rows are in their sections."
