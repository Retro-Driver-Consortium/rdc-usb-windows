# Build the NT NDIS 3.0 image with the miniport and framing cores.
# -LookupOnly compiles its standalone x86 object for the NT 3.1 export check.
[CmdletBinding()]
param(
    [string]$Root,
    [string]$CoreDir,
    [string]$Ddk,
    [string]$Msvc,
    [switch]$LookupOnly,
    [string]$StageDir,
    [ValidateSet("release", "qemu")][string]$Flavour = "release"
)
$ErrorActionPreference = 'Stop'
if (!$Root) { $Root = Split-Path $PSScriptRoot -Parent }
$Root = (Resolve-Path -LiteralPath $Root).Path
if (!$CoreDir) {
    $CoreDir = if ($env:RDCU_CORE_ROOT) { $env:RDCU_CORE_ROOT }
               else { Join-Path (Split-Path $Root -Parent) 'rdc-usb-core' }
}
$CoreDir = (Resolve-Path -LiteralPath $CoreDir).Path
if (!$Msvc) {
    $kit = if ($env:RDCU_MSVC6) { $env:RDCU_MSVC6 }
           else { Join-Path $Root 'tools\MSVC600' }
    $Msvc = Join-Path $kit 'VC98'
}
$Msvc = (Resolve-Path -LiteralPath $Msvc).Path

if (!$Ddk) {
    $Ddk = @(
        $env:RDCU_W2KDDK
        (Join-Path $Root 'tools\ntddk')
    ) | Where-Object {
        $_ -and (Test-Path (Join-Path $_ 'libfre\i386\ndis.lib')) -and
        (Test-Path (Join-Path $_ 'inc\ddk\ndis.h')) -and
        (Select-String -Quiet -LiteralPath (Join-Path $_ 'inc\ddk\ndis.h') -Pattern 'NDIS30_MINIPORT')
    } | Select-Object -First 1
}
if (!$Ddk) { throw 'No local DDK with the NDIS 3.0 headers and x86 library' }

$Ddk = (Resolve-Path -LiteralPath $Ddk).Path
$stage = if ($StageDir) { $StageDir } else { Join-Path $Root 'out\rdcunet-nt' }
$staged = Join-Path $stage 'src\wdm\net\ndisn'
$wdm = Join-Path $stage 'src\wdm'
$include = Join-Path $stage 'src\include'
New-Item -ItemType Directory -Force -Path $staged, $include | Out-Null
$edge = Join-Path $Root 'src\wdm\net\ndisn'
$net = Split-Path $staged -Parent
if ($LookupOnly) {
    Copy-Item -LiteralPath (Join-Path $edge 'rdcu_nc_lookup_nt.c'),
        (Join-Path $edge 'rdcu_nc_lookup.h'), (Join-Path $edge 'rdcu_nc.h') -Destination $staged
} else {
    $sources = Get-Content -Raw -LiteralPath (Join-Path $edge 'sources')
    $names = [regex]::Matches(($sources -split '(?m)^SOURCES=', 2)[1], '[^\s]+\.c\b') |
        ForEach-Object { $_.Value }
    $localNames = $names | Where-Object { $_ -notlike '..*' }
    Copy-Item -LiteralPath ($localNames + @('rdcu_nt.h', 'rdcu_nc.h', 'rdcu_nc_lookup.h',
        'rdcu_nc_priv.h', 'rdcu_nc_oid.h', 'rdcunet.rc', 'sources', 'makefile') |
        ForEach-Object { Join-Path $edge $_ }) -Destination $staged
    Copy-Item -LiteralPath (Join-Path $Root 'src\include\rdcu_version.h') -Destination $include
    Copy-Item -LiteralPath (Join-Path $CoreDir 'src\usb4\net_frame.c'),
        (Join-Path $CoreDir 'src\usb4\net_frame.h') -Destination $net
}
Copy-Item -LiteralPath (Join-Path $Root 'src\wdm\rdcu_cmnet.h') -Destination $wdm
Copy-Item -LiteralPath (Join-Path $CoreDir 'src\xhci\xhci_types.h'),
    (Join-Path $CoreDir 'src\include\rdcutypes.h') -Destination $staged

. (Join-Path $PSScriptRoot 'release-command.ps1')

# Supply the DDK environment explicitly so setenv's vccheck cannot write
# to the kit or user settings.
$previousTemp = $env:TEMP
$previousTmp = $env:TMP
$previousPath = $env:PATH
$env:TEMP = $staged
$env:TMP = $staged
$env:PATH = "$Msvc\bin;$Msvc\..\Common\MSDev98\Bin;$Ddk\bin;$previousPath"
$inc = Join-Path $Ddk 'inc'
$lib = Join-Path $Ddk 'libfre\i386'
Write-Host "DDK $Ddk"
Write-Host "MSVC $Msvc"
Push-Location $staged
try {
    $flags = @('/nologo', '/c', '/O2', '/Oi', '/Oy-', '/Gz', '/W3', '/WX', '/Zl',
               '/D_X86_=1', '/DWIN32=1', '/DNDIS_MINIPORT_DRIVER=1',
               '/DNDIS30_MINIPORT=1', '/DNDIS_WDM=1', '/DUSE_KLOCKS=1', '/I.', "/I$net", "/I$inc", "/I$inc\ddk",
               "/I$Msvc\include")
    if ($Flavour -eq "qemu") { $flags += '/DXHCI_FLAVOUR_QEMU' }
    if ($LookupOnly) {
        # The NT 3.1 full MAC's lookup: that build does not define the miniport.
        $flags = $flags | Where-Object { $_ -ne '/DNDIS30_MINIPORT=1' }
        Invoke-ReleaseTool "compile-lookup" "$Msvc\bin\cl.exe" ($flags + @('/Fordcu_nc_lookup_nt.gate.obj', 'rdcu_nc_lookup_nt.c'))
        Write-Host "Built $staged\rdcu_nc_lookup_nt.gate.obj"
        return
    }
    if (Test-Path -LiteralPath 'rdcunet.sys') { Remove-Item -LiteralPath 'rdcunet.sys' }
    Invoke-ReleaseTool "compile-nt" "$Msvc\bin\cl.exe" ($flags + $names)
    Invoke-ReleaseTool "resource-nt" "$Ddk\bin\rc.exe" @('/r', '/i', $inc, '/i', "$Msvc\include", 'rdcunet.rc')
    $objects = $names | ForEach-Object { (Split-Path $_ -Leaf) -replace '\.c$', '.obj' }
    Invoke-ReleaseTool "link-nt" "$Msvc\bin\link.exe" (@('/nologo', '/machine:ix86', '/driver',
        '/subsystem:native,3.50', '/osversion:3.50', '/entry:DriverEntry@8',
        '/nodefaultlib', '/incremental:no', '/debug:none', '/release',
        '/out:rdcunet.sys') + $objects + @('rdcunet.res',
        "$lib\ndis.lib", "$lib\ntoskrnl.lib", "$lib\hal.lib"))
    . (Join-Path $PSScriptRoot 'pe-imports.ps1')
    $pe = Read-PeImports ([IO.File]::ReadAllBytes((Join-Path $staged 'rdcunet.sys')))
    if ($pe.Imports -ccontains 'ndis.sys!NdisWriteConfiguration') {
        throw "rdcunet.sys $Flavour imports NdisWriteConfiguration"
    }
    $expectsTrace = $Flavour -eq 'qemu'
    if (($pe.Imports -ccontains 'ntoskrnl.exe!RtlWriteRegistryValue') -ne $expectsTrace -or
        ($pe.Imports -ccontains 'ntoskrnl.exe!RtlCreateRegistryKey') -ne $expectsTrace) {
        throw "rdcunet.sys $Flavour has unexpected Initialize recording import state"
    }
    Write-Host "Built $staged\rdcunet.sys"
} finally {
    Pop-Location
    $env:TEMP = $previousTemp
    $env:TMP = $previousTmp
    $env:PATH = $previousPath
}
