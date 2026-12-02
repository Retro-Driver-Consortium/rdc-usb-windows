# build-mark.ps1 - the build of src\wdm\mark: the safe-removal mark service,
# RDCUMARK.EXE for 32-bit Windows 2000 to 10 and RDCUMK64.EXE for XP x64 and
# 64-bit Vista to 10 (design record 0017, sections 3.6 and 3.9; roadmap task
# 9.7).
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build-mark.ps1
#       [-Root <tree>] [-Arch x86,amd64] [-CoreDir <dir>] [-Msvc6 <dir>] [-Wdk <dir>]
#
# Run by scripts\build-wdm.ps1, and on its own. As xHCI98's xhcimark\build.cmd
# builds it: MSVC 6.0 for RDCUMARK.EXE, WDK 7.1's amd64 compiler for
# RDCUMK64.EXE, /W3 /WX /O2 /MT (the service has a second thread, so the
# multithreaded C runtime, linked statically), its resource, advapi32.lib, a
# console subsystem; the sources the service itself, its pure half
# (src\wdm\rdcu_mark_core.c) and the installer's rdcu_inst_core.c and
# rdcu_inst_bootp.c, and with them rdcu_inst_safe.c and rdcu_inst_safew.c,
# whose inst_sys_load rdcu_inst_bootp.c loads its libraries by here (design
# record 0002, change set 11; xHCI98's build.cmd has no such file). Staged as the installer's programs are (build-programs.psm1,
# New-ProgramStage), the service's files in mark\ beside wdm\ and installer\,
# so that every #include arrives as it stands.
#
# Each image is then held to xHCI98's selftest.cmd: -selftest prints its
# "<n> checks, 0 failures" line and exits 0, and an unknown switch and
# -selftest with another switch are each refused with exit 1; none of them
# reads a device, a service or the registry. RDCUMK64.EXE is run only on
# 64-bit Windows. The import check (scripts\check-imports.ps1) holds both to
# their lists, KERNEL32 and ADVAPI32 alone.
#
# -Arch: x86 for RDCUMARK.EXE, amd64 for RDCUMK64.EXE, both by default.
#
# Kits: -Msvc6, else RDCU_MSVC6, else tools\MSVC600; -Wdk, else RDCU_WDK71,
# else tools\WinDDK71. -CoreDir: rdc-usb-core's checkout, its root, for the
# stage's include folder (common.psm1, Resolve-CoreRoot).
#
# Output: out\wdm\mark\x86\RDCUMARK.EXE and out\wdm\mark\amd64\RDCUMK64.EXE.
# Exit 0 when each asked for passed, 1 otherwise; an image that fails is not left.
#
# Adapted from xHCI98 3.6.0.0 (https://github.com/yeokm1/xhci98),
# xhcimark/build.cmd and xhcimark/selftest.cmd; see docs/legal-provenance.md.

[CmdletBinding()]
param(
    [string]$Root = "",
    [ValidateSet("x86", "amd64")]
    [string[]]$Arch = @("x86", "amd64"),
    [string]$CoreDir = "",
    [string]$Msvc6 = "",
    [string]$Wdk = "",
    [switch]$IndependentArch
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
Import-Module (Join-Path $PSScriptRoot "build-programs.psm1") -Force
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path
$CoreDir = Resolve-CoreRoot $Root $CoreDir
if (-not (Test-Path -LiteralPath $CoreDir -PathType Container)) { Write-Err "no core checkout at $CoreDir (-CoreDir)"; exit 1 }
$CoreDir = (Resolve-Path -LiteralPath $CoreDir).Path
$kits = Get-Kits $Root $Msvc6 $Wdk

$legs = @(
    @{ Arch = "x86"; Tool = "msvc6"; Image = "RDCUMARK.EXE"; Res = "rdcumark.res"; Rc = "rc /fo rdcumark.res rdcumark.rc"; Link = "/SUBSYSTEM:CONSOLE,4.0" },
    @{ Arch = "amd64"; Tool = "wdk71"; Image = "RDCUMK64.EXE"; Res = "rdcumk64.res"; Rc = "rc /i ""$($kits.Wdk)\inc\api"" /fo rdcumk64.res rdcumark.rc"; Link = "/SUBSYSTEM:CONSOLE,5.02 /MACHINE:X64" }
) | Where-Object { $Arch -contains $_.Arch }
$clean = $true
foreach ($l in $legs) {
    $dest = Join-Path $Root "out\wdm\mark\$($l.Arch)"
    if (-not (Start-BuildOutput $dest "rdcumark" @($l.Image))) { $clean = $false }
}
if (-not $clean) { exit 1 }
foreach ($l in $legs) {
    $why = Test-ToolKit $kits $l.Tool
    if ($null -ne $why) { Write-Err "$($l.Image): $why"; exit 1 }
}

$stageName = if ($IndependentArch -and $Arch.Count -eq 1) { "stage-$($Arch[0])" } else { "stage" }
$stage = Join-Path $Root "out\wdm\mark\$stageName"
try { New-ProgramStage $Root $stage $CoreDir } catch { Write-Err "$_"; exit 1 }
$mk = Join-Path $stage "mark"
[void](New-Item -ItemType Directory -Path $mk -Force)
foreach ($f in @(Get-ChildItem -LiteralPath (Join-Path $Root "src\wdm\mark") -File | Where-Object { $_.Extension -in @(".c", ".rc", ".manifest") })) {
    Copy-NamedSource $f $mk
}
# The pure half beside the service, where its #include "rdcu_mark_core.h" reads it.
Copy-Item -LiteralPath (Join-Path $Root "src\wdm\rdcu_mark_core.h") -Destination $mk
$x64 = ($env:PROCESSOR_ARCHITECTURE -ieq "AMD64" -or $env:PROCESSOR_ARCHITEW6432 -ieq "AMD64")

$failed = 0
foreach ($l in $legs) {
    Write-Step "src\wdm\mark: $($l.Image) ($($l.Arch))"
    $srcs = "rdcumark.c ..\wdm\rdcu_mark_core.c ..\installer\rdcu_inst_core.c ..\installer\rdcu_inst_bootp.c ..\installer\rdcu_inst_safe.c ..\installer\rdcu_inst_safew.c"
    $log = Join-Path $mk "build-$($l.Arch).log"
    $r = Invoke-ToolCmd $kits $l.Tool $mk $l.Rc
    Set-Content -LiteralPath $log -Encoding ASCII -Value (@($l.Rc) + @($r.Output))
    if ($r.Code -ne 0) { $r.Output | ForEach-Object { Write-Host "  $_" }; Write-Err "$($l.Image): its resource did not compile"; $failed = 1; continue }
    $exe = Join-Path $mk $l.Image
    if (Test-Path -LiteralPath $exe) { Remove-Item -LiteralPath $exe -Force }
    $r = Invoke-ToolCmd $kits $l.Tool $mk "cl /nologo /W3 /WX /O2 /MT /Fe$($l.Image) $srcs $($l.Res) advapi32.lib /link $($l.Link)"
    if ($r.Code -ne 0 -or -not (Test-Path -LiteralPath $exe)) { $r.Output | ForEach-Object { Write-Host "  $_" }; Write-Err "$($l.Image): the build failed"; $failed = 1; continue }
    Add-Content -LiteralPath $log -Encoding ASCII -Value @($r.Output)
    & (Join-Path $PSScriptRoot "check-build-warnings.ps1") -Log $log -IncludeLinker
    if ($LASTEXITCODE -ne 0) { Write-Err "$($l.Image): the build must be warning-free (above)"; $failed = 1; continue }
    if ($l.Arch -eq "x86" -or $x64) {
        $o = @(& $exe -selftest 2>&1 | ForEach-Object { "$_" })
        $rc = $LASTEXITCODE
        $sum = @($o | Where-Object { $_ -match '^\d+ checks, 0 failures$' })
        if ($rc -ne 0 -or $sum.Count -ne 1) {
            $o | Select-Object -Last 20 | ForEach-Object { Write-Host "  $_" }
            Write-Err "$($l.Image): -selftest exited $rc, or printed no clean summary line"
            Remove-Item -LiteralPath $exe -Force; $failed = 1; continue
        }
        Write-Host "  $($l.Image) -selftest: $($sum[0])"
        foreach ($sw in @(@("-frobnicate"), @("-selftest", "-once"))) {
            & $exe @sw *> $null
            if ($LASTEXITCODE -ne 1) { Write-Err "$($l.Image) $($sw -join ' ') was not refused with exit 1"; Remove-Item -LiteralPath $exe -Force; $failed = 1; break }
        }
        if (-not (Test-Path -LiteralPath $exe)) { continue }
    } else {
        Write-Host "  $($l.Image) not run: this is not 64-bit Windows"
    }
    $dest = Join-Path $Root "out\wdm\mark\$($l.Arch)"
    Move-Item -LiteralPath $exe -Destination (Join-Path $dest $l.Image) -Force
    Write-Ok "$($l.Image): out\wdm\mark\$($l.Arch)\$($l.Image), $((Get-Item -LiteralPath (Join-Path $dest $l.Image)).Length) bytes, 0 warnings"
}
if ($failed) {
    foreach ($l in $legs) {
        $q = Join-Path $Root "out\wdm\mark\$($l.Arch)\$($l.Image)"
        if (Test-Path -LiteralPath $q) { Remove-Item -LiteralPath $q -Force }
    }
    exit 1
}
foreach ($l in $legs) {
    if (-not (Complete-BuildOutput (Join-Path $Root "out\wdm\mark\$($l.Arch)") "rdcumark")) { exit 1 }
}
exit 0
