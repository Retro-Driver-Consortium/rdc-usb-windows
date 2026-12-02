# build-pfwsys.ps1 - the build of src\wdm\pfw: RDCUPFW.SYS, x86, the driver
# that closes PCI bridges' prefetchable windows lying wholly above 4 GB on
# Windows 2000 to the 32-bit 10 (design record 0017, section 3.5; roadmap task
# 9.9), the release image and the test build's.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build-pfwsys.ps1
#       [-Root <tree>] [-Flavour release,qemu] [-Ddk <dir>]
#
# Run by scripts\build-wdm.ps1, and on its own: it takes nothing of
# rdc-usb-core. As xHCI98 builds it: the Windows 2000 DDK and MSVC 6.0, the
# kit's free environment for both flavours, BUILD_ALT_DIR fre or fre_qemu set
# after setenv, then `build -cZ`. XHCI_EXTRA_DEFINES and DDKROOT are cleared
# first. x86 alone.
#
# The stage, out\wdm\stage\x86-<flavour>-pfw, keeps xHCI98's layout, so that
# every #include and source path arrives as it stands: the version header at
# its top, in pfw\ the step (src\vxd\pfw's rdcu_pfw_scan.c and .h, read from
# there by path: question 285) and the decision (rdcu_pfw_ntdec.c and .h), in
# pfw\nt\ the driver.
#
# Each C file is staged with its name alone in a #line, since the kit's remove
# lock macros put __FILE__ into the image, and the .pdb's name in the image
# loses its folder (common.psm1, Copy-NamedSource and Set-ImagePdbName): the
# image does not follow the folder it was built in.
#
# Each image is held to scripts\pfw\check-pfwsys.ps1 and put in
# out\wdm\x86\<flavour>\pfw\rdcupfw.sys only when it passes, with its .pdb;
# when any flavour asked for fails, none is left there.
#
# Kit: -Ddk, else RDCU_W2KDDK, else tools\ntddk. No path may hold a space:
# setenv.bat takes its root unquoted.
#
# Adapted from xHCI98 3.6.0.0 (https://github.com/yeokm1/xhci98),
# src/pfw/nt/build.cmd; see
# docs/legal-provenance.md.
#
# Exit 0 when every image asked for passed, 1 otherwise.

[CmdletBinding()]
param(
    [string]$Root = "",
    [ValidateSet("release", "qemu")]
    [string[]]$Flavour = @("release", "qemu"),
    [string]$Ddk = ""
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
. (Join-Path $PSScriptRoot "release-command.ps1")
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path
if ($Ddk -eq "") { $Ddk = if ($env:RDCU_W2KDDK) { $env:RDCU_W2KDDK } else { Join-Path $Root "tools\ntddk" } }

# The images of an earlier run go first: whatever fails below, none is left.
foreach ($fl in $Flavour) {
    $old = Join-Path $Root "out\wdm\x86\$fl\pfw"
    if (Test-Path -LiteralPath $old) { Remove-Item -LiteralPath $old -Recurse -Force }
}
if (-not (Test-Path -LiteralPath (Join-Path $Ddk "bin\setenv.bat"))) {
    Write-Err "no Windows 2000 DDK at $Ddk (bin\setenv.bat; -Ddk or RDCU_W2KDDK)"
    exit 1
}
$Ddk = (Resolve-Path -LiteralPath $Ddk).Path
foreach ($p in @($Root, $Ddk)) {
    if ($p -match " ") { Write-Err "a path holds a space, which setenv.bat cannot take: $p"; exit 1 }
}
$pfw = Join-Path $Root "src\wdm\pfw"
$vxd = Join-Path $Root "src\vxd\pfw"
$shared = @((Join-Path $vxd "rdcu_pfw_scan.c"), (Join-Path $vxd "rdcu_pfw_scan.h"),
            (Join-Path $pfw "rdcu_pfw_ntdec.c"), (Join-Path $pfw "rdcu_pfw_ntdec.h"))
$own = @("rdcu_pfw_nt.c", "rdcupfw.rc", "sources", "makefile") | ForEach-Object { Join-Path $pfw $_ }
foreach ($f in $shared + $own) {
    if (-not (Test-Path -LiteralPath $f -PathType Leaf)) { Write-Err "no $f"; exit 1 }
}
$known = @($shared + $own | ForEach-Object { [System.IO.Path]::GetFileName($_).ToLowerInvariant() })
foreach ($f in (Get-ChildItem -LiteralPath $pfw -File | Where-Object { $_.Extension -in @(".c", ".h", ".rc") })) {
    if ($known -notcontains $f.Name.ToLowerInvariant()) { Write-Err "src\wdm\pfw\$($f.Name) is not one of the files this build takes"; exit 1 }
}
$powershell = (Get-Process -Id $PID).Path

# Every flavour asked for is published, or none: a failure after one passed
# takes it back.
$done = $false
try {
foreach ($fl in $Flavour) {
    $alt = if ($fl -eq "release") { "fre" } else { "fre_qemu" }
    Write-Step "src\wdm\pfw: rdcupfw.sys, x86 $fl"
    $stage = Join-Path $Root "out\wdm\stage\x86-$fl-pfw"
    if (Test-Path -LiteralPath $stage) { Remove-Item -LiteralPath $stage -Recurse -Force }
    $mid = Join-Path $stage "pfw"
    $nt = Join-Path $mid "nt"
    [void](New-Item -ItemType Directory -Path $nt -Force)
    Copy-Item -LiteralPath (Join-Path $Root "src\include\rdcu_version.h") -Destination $stage
    foreach ($f in $shared) { Copy-NamedSource (Get-Item -LiteralPath $f) $mid }
    foreach ($f in $own) { Copy-NamedSource (Get-Item -LiteralPath $f) $nt }
    $cmdFile = Join-Path $stage "rdcu-build.cmd"
    $cmd = @(
        "@echo off",
        "set ""XHCI_EXTRA_DEFINES=""",
        "set ""DDKROOT=""",
        "call ""$Ddk\bin\setenv.bat"" $Ddk free w2k x86",
        "set ""BUILD_ALT_DIR=$alt""",
        "cd /d ""$nt""",
        $(if ($env:RDCU_RELEASE_BUILD -eq "1") {
            'powershell.exe -NoProfile -ExecutionPolicy Bypass -File "{0}\invoke-kit-build.ps1"' -f $PSScriptRoot
        } else { "build -cZ" })
    )
    [System.IO.File]::WriteAllText($cmdFile, (($cmd -join "`r`n") + "`r`n"), [System.Text.Encoding]::ASCII)
    Assert-ReleaseBatch $cmdFile
    if ($env:RDCU_RELEASE_BUILD -eq "1") { & cmd /c "`"$cmdFile`"" | Out-Host }
    else { & cmd /c "`"$cmdFile`"" | Out-Null }
    if ($env:RDCU_RELEASE_BUILD -eq "1" -and $LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    $image = Join-Path $nt "obj$alt\i386\rdcupfw.sys"
    $err = Join-Path $nt "build$alt.err"
    if ((Test-Path -LiteralPath $err) -or -not (Test-Path -LiteralPath $image)) {
        $why = if (Test-Path -LiteralPath $err) { "see $err" } else { "no image; see $(Join-Path $nt "build$alt.log")" }
        if (Test-Path -LiteralPath $image) { Remove-Item -LiteralPath $image -Force }
        Write-Err "rdcupfw.sys x86 ${fl}: the build failed ($why)"
        exit 1
    }
    & (Join-Path $PSScriptRoot "check-build-warnings.ps1") -Log (Join-Path $nt "build$alt.log") -IncludeLinker
    if ($LASTEXITCODE -ne 0) { Write-Err "rdcupfw.sys x86 ${fl}: the build must be warning-free (above)"; exit 1 }
    if (-not (Set-ImagePdbName $image)) {
        Remove-Item -LiteralPath $image -Force
        Write-Err "rdcupfw.sys x86 ${fl}: the .pdb's name in the image could not be set (above)"
        exit 1
    }
    $checkArgs = @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", (Join-Path $PSScriptRoot "pfw\check-pfwsys.ps1"), $image, "-Root", $Root)
    if ($fl -eq "qemu") { $checkArgs += "-Qemu" }
    & $powershell @checkArgs
    if ($LASTEXITCODE -ne 0) {
        Remove-Item -LiteralPath $image -Force
        Write-Err "rdcupfw.sys x86 ${fl}: the image fails its check (above)"
        exit 1
    }
    $dest = Join-Path $Root "out\wdm\x86\$fl\pfw"
    [void](New-Item -ItemType Directory -Path $dest -Force)
    Move-Item -LiteralPath $image -Destination $dest
    $pdb = Join-Path $nt "obj$alt\i386\rdcupfw.pdb"
    if (Test-Path -LiteralPath $pdb) { Copy-Item -LiteralPath $pdb -Destination $dest }
    $size = (Get-Item -LiteralPath (Join-Path $dest "rdcupfw.sys")).Length
    Write-Ok "rdcupfw.sys x86 ${fl}: out\wdm\x86\$fl\pfw\rdcupfw.sys, $size bytes, 0 compiler or linker warning line(s)"
}
$done = $true
} finally {
    if (-not $done) {
        foreach ($fl in $Flavour) {
            $q = Join-Path $Root "out\wdm\x86\$fl\pfw"
            if (Test-Path -LiteralPath $q) { Remove-Item -LiteralPath $q -Recurse -Force }
        }
    }
}
exit 0
