# Build the installed-system USB boot converter (design record 0002, 9.8).
[CmdletBinding()]
param(
    [string]$Root = "",
    [string]$Out = "",
    [string]$Msvc6 = "",
    [string]$Wdk = "",
    [ValidateSet("full", "98-up")]
    [string]$ReleaseScope = "full"
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
Import-Module (Join-Path $PSScriptRoot "build-programs.psm1") -Force
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path
if ($Out -eq "") {
    $Out = Join-Path $Root "obj\bootconv"
    if ($ReleaseScope -eq "98-up") { $Out = Join-Path $Out "98-up" }
}
if (![IO.Path]::IsPathRooted($Out)) { $Out = Join-Path $Root $Out }
$Out = [IO.Path]::GetFullPath($Out)
$kits = Get-Kits $Root $Msvc6 $Wdk
$src = Join-Path $Root "src\bootconv"
$check = Join-Path $Root "scripts\check-imports.ps1"
$imports = Join-Path $Root "scripts\imports"
# The BOOT package builder binds this same provenance row before bundling WDMHOST.
$provenance = Join-Path $Root "docs\legal-provenance.md"
$hostPins = @()
$scopeDefine = if ($ReleaseScope -eq "98-up") { "/DRDCU_SCOPE_98UP" } else { "" }
if ($ReleaseScope -eq "full") {
    $hostPins = @(Select-String -LiteralPath $provenance -CaseSensitive -Pattern (
        '^\| BOOT WDMHOST \| https://[^ |]+/rdc-winwdm \| `[0-9a-f]{40}` ' +
        '\| (?:`WDMHOST\.SYS`|WDMHOST\.SYS) \| `([0-9a-f]{64})` \| ' +
        '(?<quote>`?)[A-Za-z0-9._-]+\k<quote> \| `[0-9a-f]{64}` \|' +
        '(?: `[A-Za-z0-9.+-]+` \|)?$'))
    $hostRows = @(Select-String -LiteralPath $provenance -Pattern '^\s*\|\s*BOOT\s+WDMHOST\b')
    if ($hostRows.Count -ne $hostPins.Count -or $hostPins.Count -gt 1) {
        throw "Malformed or duplicate BOOT WDMHOST provenance pin"
    }
}

$targets = @(
    @{ Path = "CONVERT"; Name = "RDCUBOOT.EXE"; Tool = "msvc6"; Arch = "x86";
       Machine = 0x014c; Major = 3; Minor = 10; Define = "/DRDCUB_FRONT_NT"; Lists = $imports },
    @{ Path = "CONVERT\X86"; Name = "RDCUBOOT.EXE"; Tool = "msvc6"; Arch = "x86";
       Machine = 0x014c; Major = 3; Minor = 10; Define = ""; Lists = $imports },
    @{ Path = "CONVERT\X64"; Name = "RDCUBOOT.EXE"; Tool = "wdk71"; Arch = "amd64";
       Machine = 0x8664; Major = 5; Minor = 2; Define = ""; Lists = $imports },
    @{ Path = "W9X"; Name = "SETUP.EXE"; Tool = "msvc6"; Arch = "w9x";
       Machine = 0x014c; Major = 4; Minor = 0; Define = "/DRDCUB_FRONT_W9X";
       Lists = (Join-Path $imports "bootconv") }
)

function Test-ConverterHeader {
    param([string]$Image, $Target)
    $bytes = [IO.File]::ReadAllBytes($Image)
    if ($bytes.Length -lt 64 -or [BitConverter]::ToUInt16($bytes, 0) -ne 0x5a4d) {
        throw "Missing DOS header in $Image"
    }
    $pe = [BitConverter]::ToInt32($bytes, 60)
    if ($pe -lt 64 -or $pe -gt $bytes.Length - 94 -or
        [BitConverter]::ToUInt32($bytes, $pe) -ne 0x4550 -or
        [BitConverter]::ToUInt16($bytes, $pe + 4) -ne $Target.Machine -or
        [BitConverter]::ToUInt16($bytes, $pe + 92) -ne 3 -or
        [BitConverter]::ToUInt16($bytes, $pe + 72) -ne $Target.Major -or
        [BitConverter]::ToUInt16($bytes, $pe + 74) -ne $Target.Minor) {
        throw "Wrong machine, subsystem or subsystem version in $Image"
    }
}

foreach ($arch in @("x86", "amd64", "w9x")) {
    $t = $targets | Where-Object Arch -eq $arch | Select-Object -First 1
    $reason = Test-ToolKit $kits $t.Tool
    if ($reason) { throw $reason }
    & powershell -NoProfile -ExecutionPolicy Bypass -File $check -Root $Root -ListDir $t.Lists -BootConverter $arch
    if ($LASTEXITCODE -ne 0) { throw "Incomplete export evidence for the $arch converter" }
}

# Publish each binary only after all four have passed the image checks.
$stage = Join-Path $Out ("build-" + [guid]::NewGuid().ToString("N"))
[void](New-Item -ItemType Directory -Path $stage -Force)
foreach ($t in $targets) {
    $dir = Join-Path $stage $t.Path
    [void](New-Item -ItemType Directory -Path $dir -Force)
    $mt = if ($t.Arch -eq "amd64") { "/MT /GS-" } else { "" }
    foreach ($name in @("rdcuboot.c", "rdcubio.c", "rdcubio.h", "rdcubwin.h", "rdcubcp.c", "rdcubcp.h")) {
        Copy-Item -LiteralPath (Join-Path $src $name) -Destination $dir
    }
    # Keep the include from rdcubio.c relative in the private build tree.
    $ntboot = Join-Path (Split-Path -Parent $dir) "ntboot"
    [void](New-Item -ItemType Directory -Path $ntboot -Force)
    foreach ($name in @("rdcubtp.c", "rdcubtp.h")) {
        Copy-Item -LiteralPath (Join-Path $Root "src\ntboot\$name") -Destination $ntboot
    }
    if ($hostPins.Count -eq 1) {
        $hostHash = $hostPins[0].Matches[0].Groups[1].Value
        '#define RDCUB_HOST_SHA256 "' + $hostHash + '"' |
            Set-Content -LiteralPath (Join-Path $dir "rdcubpin.h") -Encoding Ascii
    } else {
        '#undef RDCUB_HOST_SHA256' |
            Set-Content -LiteralPath (Join-Path $dir "rdcubpin.h") -Encoding Ascii
    }
    $entry = "/ENTRY:main"
    $bdkDefine = ""
    $bdkSources = ""
    if ($t.Arch -eq "w9x") {
        $installer = Join-Path (Split-Path -Parent $dir) "installer"
        [void](New-Item -ItemType Directory -Path $installer -Force)
        foreach ($name in @("rdcu_inst_bdk.c", "rdcu_inst_bdk.h", "rdcu_inst_bdkw.c", "rdcu_inst_bdkw.h",
                            "rdcu_inst_core.c", "rdcu_inst_core.h", "rdcu_inst_board.h",
                            "rdcu_inst_nusb.c", "rdcu_inst_nusb.h", "rdcu_scope.h")) {
            Copy-Item -LiteralPath (Join-Path $Root "src\installer\$name") -Destination $installer
        }
        # rdcu_inst_core.h includes di/rdcu_di_core.h (types only; the device-install job code is not linked here).
        [void](New-Item -ItemType Directory -Path (Join-Path $installer "di") -Force)
        Copy-Item -LiteralPath (Join-Path $Root "src\installer\di\rdcu_di_core.h") -Destination (Join-Path $installer "di")
        # The shared installer classifier uses the initialized C runtime.
        $entry = ""
        $bdkDefine = "/DRDCUB_BDK_READER /Gy"
        $bdkSources = "..\installer\rdcu_inst_bdk.c ..\installer\rdcu_inst_bdkw.c " +
                      "..\installer\rdcu_inst_core.c ..\installer\rdcu_inst_nusb.c"
    }
    $subsystem = "{0}.{1:00}" -f $t.Major, $t.Minor
    $cmd = "cl /nologo /W3 /WX /O2 $mt /DRDCUB_WINDOWS_IO /DRDCUB_BUILD_PIN $scopeDefine $($t.Define) $bdkDefine /Fe$($t.Name) " +
           "rdcuboot.c rdcubio.c rdcubcp.c ..\ntboot\rdcubtp.c $bdkSources kernel32.lib advapi32.lib " +
           "/link $entry /SUBSYSTEM:CONSOLE,$subsystem /INCREMENTAL:NO"
    $result = Invoke-ToolCmd $kits $t.Tool $dir $cmd
    $result.Output | Write-Host
    if ($result.Code -ne 0) { throw "Converter build failed in $dir" }
    $image = Join-Path $dir $t.Name
    Test-ConverterHeader $image $t
    & powershell -NoProfile -ExecutionPolicy Bypass -File $check -Root $Root -ListDir $t.Lists -Path $image -BootConverter $t.Arch
    if ($LASTEXITCODE -ne 0) { throw "Import check failed for $image" }
}
foreach ($t in $targets) {
    $to = Join-Path $Out $t.Path
    [void](New-Item -ItemType Directory -Path $to -Force)
    Copy-Item -LiteralPath (Join-Path (Join-Path $stage $t.Path) $t.Name) -Destination $to
}
