# Build the Windows 95 native NDIS image (record 0267).
# Msvc6 is the installation root containing VC98; W2kDdk contains libfre.
# CoreDir is the rdc-usb-core checkout. Put all build outputs in OutDir.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$OutDir,
    [Parameter(Mandatory=$true)][string]$Msvc6,
    [Parameter(Mandatory=$true)][string]$W2kDdk,
    [Parameter(Mandatory=$true)][string]$CoreDir,
    [string]$ImportsDir = "",
    [string]$Root = "",
    [ValidateSet("release", "qemu")]
    [string]$Flavour = "release"
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
if ($Root -eq "") { $Root = Join-Path $PSScriptRoot ".." }
$Root = (Resolve-Path -LiteralPath $Root).Path
$net = Join-Path $Root "src\wdm\net\ndisn"
$msvc = (Resolve-Path -LiteralPath $Msvc6).Path
$core = (Resolve-Path -LiteralPath $CoreDir).Path
$ndis = (Resolve-Path -LiteralPath (Join-Path $W2kDdk "libfre\i386\ndis.lib")).Path
if ($ImportsDir) { $ImportsDir = (Resolve-Path -LiteralPath $ImportsDir).Path }
$out = (New-Item -ItemType Directory -Path $OutDir -Force).FullName
$tmp = (New-Item -ItemType Directory -Path (Join-Path $out "tmp") -Force).FullName
$vc = Join-Path $msvc "VC98"
$bin = Join-Path $vc "Bin"
$image = Join-Path $out "rdcun95.sys"
$settings = @{
    PATH = "$bin;$(Join-Path $msvc 'Common\MSDev98\Bin');$env:PATH"
    INCLUDE = Join-Path $vc "Include"
    LIB = Join-Path $vc "Lib"
    TMP = $tmp
    TEMP = $tmp
    CL = ""
    _CL_ = ""
    LINK = ""
}
$saved = @{}

. (Join-Path $PSScriptRoot "release-command.ps1")

Push-Location -LiteralPath $out
$passed = $false
try {
    foreach ($name in $settings.Keys) {
        $saved[$name] = [Environment]::GetEnvironmentVariable($name)
        [Environment]::SetEnvironmentVariable($name, $settings[$name])
    }
    if (Test-Path -LiteralPath $image) { Remove-Item -LiteralPath $image }
    $cl = Join-Path $bin "cl.exe"

    $description = Get-Content -LiteralPath (Join-Path $net "sources95") -Raw
    $sources = [regex]::Match($description, '(?m)^SOURCES=(?:[^\r\n]*\\\r?\n)*[^\r\n]+')
    if (!$sources.Success) { throw "sources95 has no SOURCES list" }
    $flags = @("/nologo", "/c", "/TC", "/W3", "/WX", "/O2", "/Zl", "/DNDIS30_MINIPORT=1",
        "/I$core\src\usb4", "/I$core\src\xhci", "/I$core\src\include")
    $objects = @()
    foreach ($match in [regex]::Matches($sources.Value, '[\w.\\]+\.c')) {
        $leaf = Split-Path -Leaf $match.Value
        $source = if ($leaf -eq "net_frame.c") { Join-Path $core "src\usb4\$leaf" }
                  else { Join-Path $net $match.Value }
        $obj = [IO.Path]::ChangeExtension($leaf, ".obj")
        Invoke-ReleaseTool ([IO.Path]::GetFileNameWithoutExtension($leaf)) $cl ($flags + @("/Fo$obj", $source))
        $objects += $obj
    }
    Invoke-ReleaseTool "resource-n95" (Join-Path $W2kDdk "bin\rc.exe") @("/r", "/fordcun95.res", (Join-Path $net "rdcun95.rc"))
    Invoke-ReleaseTool "link-n95" (Join-Path $bin "link.exe") (@("/nologo", "/nodefaultlib", "/driver",
        "/subsystem:native,4.00", "/entry:DriverEntry@8", "/machine:x86", "/incremental:no", "/debug:none",
        "/out:$image") + $objects + @("rdcun95.res", $ndis))

    $check = @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
        (Join-Path $PSScriptRoot "check-imports.ps1"), "-Root", $Root, "-Path", $image, "-Flavour", $Flavour)
    if ($ImportsDir) { $check += @("-ListDir", $ImportsDir) }
    & (Join-Path $PSHOME "powershell.exe") @check
    if ($LASTEXITCODE -ne 0) { throw "rdcun95.sys import check failed" }
    $passed = $true
} finally {
    if (!$passed -and (Test-Path -LiteralPath $image)) { Remove-Item -LiteralPath $image }
    foreach ($name in $saved.Keys) {
        [Environment]::SetEnvironmentVariable($name, $saved[$name])
    }
    Pop-Location
}
