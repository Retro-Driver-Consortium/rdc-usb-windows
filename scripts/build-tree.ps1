# build-tree.ps1 - the build of src\tree: xHCI98's USB Tree as it arrived
# (src\tree\README.md), with xHCI98's toolchains for it (roadmap task 0.1),
# its steps those of xHCI98's xhcitr\build.cmd.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build-tree.ps1
#       [-Root <tree>] [-Arch x86,amd64] [-CoreDir <dir>] [-Msvc6 <dir>] [-Wdk <dir>]
#       [-ReleaseScope full|98-up|noboot] [-OutDir <dir>]
#
# The programs, under the names xHCI98 gave them, since theirs are not decided
# (src\tree\README.md, "Names"): RDCUTR32.EXE, x86, MSVC 6.0,
# /SUBSYSTEM:WINDOWS,4.0; RDCUTR64.EXE, amd64, WDK 7.1, /MT,
# /SUBSYSTEM:WINDOWS,5.02. Full scope also builds RDCUTR31.EXE at
# subsystem and OS version 3.10. Flags as xHCI98's: /W3 /WX /O2; the core's
# xhci_psw.c and xhci_pirq.c and the Tree's rdcu_tr_pswt.c compiled with
# XHCI_HOST_TEST; the installer's rdcu_inst_core.c, rdcu_inst_silent.c and rdcu_inst_ej9x.c
# linked in, as xHCI98's Tree links them; in RDCUTR32.EXE also the runtime
# unit for NT 3.1 (design record 0057, section 13: rdcu_rt31.c, rdcu_rt31w.c
# and tr_rt31.obj, the object of its import names, which the build writes).
#
# Each image goes to out\tree\<arch>\. A program that needs a part held back
# (src\tree\README.md, "What is held back") is not built, and what it lacks is
# said by name; every C file it compiles is compiled on its own too, so what
# compiles is reported unit by unit. Nothing is stubbed
# (scripts\build-programs.psm1).
#
# Kits: -Msvc6, else RDCU_MSVC6, else tools\MSVC600; -Wdk, else RDCU_WDK71,
# else tools\WinDDK71 (docs\build-and-test.md). -CoreDir, the root of
# rdc-usb-core's checkout, else as scripts\build-wdm.ps1 finds it
# (common.psm1, Resolve-CoreRoot).
#
# RDCU_DRIVERVER_DATE (MM/dd/yyyy) embeds that day at midnight in the
# build stamp. Without it the Tree embeds the compiler's __DATE__/__TIME__.
#
# Exit 0 when every program asked for was built; 1 otherwise.

[CmdletBinding()]
param(
    [string]$Root = "",
    [ValidateSet("x86", "amd64")]
    [string[]]$Arch = @("x86", "amd64"),
    [string]$CoreDir = "",
    [string]$Msvc6 = "",
    [string]$Wdk = "",
    [switch]$IndependentArch,
    [ValidateSet("full", "98-up", "noboot")]
    [string]$ReleaseScope = "full",
    [string]$OutDir = ""
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
Import-Module (Join-Path $PSScriptRoot "build-programs.psm1") -Force
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path
$resources = @((Join-Path $Root "src\tree\rdcutree.rc")) +
    @(Get-ChildItem -LiteralPath (Join-Path $Root "src\installer") -Filter "*.rc" -File | ForEach-Object FullName)
& (Join-Path $PSScriptRoot "check-resource-strings.ps1") -Path $resources
if ($LASTEXITCODE -ne 0) { exit 1 }
$CoreDir = Resolve-CoreRoot $Root $CoreDir
if (-not (Test-Path -LiteralPath $CoreDir -PathType Container)) { Write-Err "no core checkout at $CoreDir (-CoreDir, the root of rdc-usb-core's checkout)"; exit 1 }
$CoreDir = (Resolve-Path -LiteralPath $CoreDir).Path
$kits = Get-Kits $Root $Msvc6 $Wdk

$held = @{
}
$cmHeaders = @("..\include\cm_status.h", "..\include\rdcu_cm_query.h", "..\include\rdcu_cm_ejask.h", "..\include\rdcu_cm_snap.h", "..\include\rdcu_cm_qnet.h", "..\wdm\rdcu_mark_core.h")

. (Join-Path $PSScriptRoot "driverver.ps1")
$releaseDay = Get-PinnedReleaseDay
$stampFlag = ""
if ($null -ne $releaseDay) {
    $isoDay = $releaseDay.ToString("yyyy-MM-dd", [Globalization.CultureInfo]::InvariantCulture)
    $stampFlag = '/DRDCU_BUILD_STAMP="\"' + $isoDay + ' 00:00:00\""'
}

$w3 = "/nologo /W3 /WX /O2"
$libs = "user32.lib gdi32.lib advapi32.lib shell32.lib comctl32.lib comdlg32.lib"
$trUnits = @("rdcutree.c", "rdcu_tr_core.c", "rdcu_tr_set.c", "rdcu_tr_red.c", "rdcu_tr_log.c", "rdcu_tr_lgx.c", "rdcu_tr_pci.c", "rdcu_tr_net.c", "rdcu_tr_netw.c", "rdcu_tr_diag.c",
    "rdcu_tr_acpi.c", "rdcu_tr_pop.c", "rdcu_tr_popw.c", "rdcu_tr_snap.c", "rdcu_tr_cms.c", "rdcu_tr_cmsw.c", "rdcu_tr_ctx.c", "rdcu_tr_reg.c", "rdcu_tr_regw.c", "rdcu_tr_rst.c",
    "rdcu_tr_wcm.c", "rdcu_tr_wcmw.c")
$instUnits = @("..\installer\rdcu_inst_core.c", "..\installer\rdcu_inst_silent.c", "..\installer\rdcu_inst_ej9x.c", "..\installer\rdcu_inst_safe.c", "..\installer\rdcu_inst_safew.c",
    "..\installer\rdcu_inst_trkey.c", "..\installer\rdcu_inst_trkeyw.c")

$failed = 0
if ($IndependentArch -and $Arch.Count -ne 1) { throw "-IndependentArch requires one architecture" }
$stageName = if ($IndependentArch) { "stage-$($Arch[0])" } else { "stage" }
$outTree = if ($OutDir -eq "") { Join-Path $Root "out\tree" } else { $OutDir }
$outTree = [IO.Path]::GetFullPath($outTree)
$stage = Join-Path $outTree $stageName
Write-Step "src\tree: staging src\installer, src\tree, src\include and the core's files"
try { New-ProgramStage $Root $stage $CoreDir } catch { Write-Err "$_"; exit 1 }
# Generate the Tree icons from the tracked pixel map.
& (Join-Path $PSScriptRoot "make-icons.ps1") -OutDir (Join-Path $stage "tree")
$images = @(foreach ($a in $Arch) {
    @{ Arch = $a; Early = $false }
    if ($a -eq "x86" -and $ReleaseScope -ne "98-up") {
        @{ Arch = $a; Early = $true }
    }
})
if ($ReleaseScope -eq "98-up" -and $Arch -contains "x86") {
    $staleEarly = Join-Path $outTree "x86\RDCUTR31.EXE"
    if (Test-Path -LiteralPath $staleEarly -PathType Leaf) {
        Remove-Item -LiteralPath $staleEarly -Force
    }
}
foreach ($image in $images) {
    $a = $image.Arch
    $x64 = ($a -eq "amd64")
    $variant = if ($image.Early) { "/DRDCU_TREE_EARLY" } else { "" }
    $tool = if ($x64) { "wdk71" } else { "msvc6" }
    $mt = if ($x64) { "/MT" } else { "" }
    $rcI = if ($x64) { "/i ""$($kits.Wdk)\inc\api"" " } else { "" }
    $sub = if ($x64) { "5.02 /MACHINE:X64" } elseif ($image.Early) { "3.10 /OSVERSION:3.10" } else { "4.0" }
    $name = if ($x64) { "RDCUTR64.EXE" } elseif ($image.Early) { "RDCUTR31.EXE" } else { "RDCUTR32.EXE" }
    $res = if ($x64) { "rdcutr64.res" } elseif ($image.Early) { "rdcutr31.res" } else { "rdcutree.res" }
    # The runtime unit for NT 3.1 (design record 0057, section 13), x86
    # alone: its two C files, and the object of its import names, which the
    # build writes (New-Rt31Object), linked before the libraries.
    $rt = if ($x64) { @() } else { @("..\installer\rdcu_rt31.c", "..\installer\rdcu_rt31w.c") }
    $rtObj = if ($x64) { "" } else { "tr_rt31.obj" }
    if (-not $x64) { New-Rt31Object (Join-Path $stage "tree\tr_rt31.obj") }
    $units = @($trUnits + $instUnits + $rt + @("..\wdm\rdcu_mark_core.c") | ForEach-Object { @{ File = $_; Flags = "$w3 $mt $stampFlag $variant" } })
    $p = @{
        Name = $name; Tool = $tool; Dir = "tree"; Output = $name; Held = $held; Units = $units
        Steps = @(
            @{ Command = "rc $variant $rcI/fo $res rdcutree.rc"; Reads = @("rdcutree.rc", "rdcutree.manifest", "rdcu_tr_res.h", "rdcutree.ico", "rdcutree-f.ico", "..\installer\rdcusil.reg", "..\include\rdcu_version.h") },
            @{ Command = "cl $w3 $mt /DXHCI_HOST_TEST /c /Fotr_psw.obj ..\include\xhci_psw.c"; Reads = @("..\include\xhci_psw.c") },
            @{ Command = "cl $w3 $mt /DXHCI_HOST_TEST /c /Fotr_pswt.obj rdcu_tr_pswt.c"; Reads = @("rdcu_tr_pswt.c") },
            @{ Command = "cl $w3 $mt /DXHCI_HOST_TEST /c /Fotr_pirq.obj ..\include\xhci_pirq.c"; Reads = @("..\include\xhci_pirq.c") },
            @{ Command = "cl $w3 $mt $stampFlag $variant /Fe$name $($trUnits -join ' ') $($instUnits -join ' ') ..\wdm\rdcu_mark_core.c $($rt -join ' ') tr_psw.obj tr_pswt.obj tr_pirq.obj $rtObj $res $libs /link /SUBSYSTEM:WINDOWS,$sub"
               Reads = $trUnits + $instUnits + $rt + @("..\wdm\rdcu_mark_core.c") + $cmHeaders })
    }
    Write-Step "src\tree: $name ($a)"
    $r = Invoke-Program $kits $stage $p
    foreach ($l in $r.Report) { Write-Host $l }
    if (-not $r.Built) { $failed = 1; continue }
    $dest = Join-Path $outTree $a
    [void](New-Item -ItemType Directory -Path $dest -Force)
    Copy-Item -LiteralPath $r.Image -Destination (Join-Path $dest $name) -Force
    # out\ holds each image once: the import check reads every binary under it.
    Remove-Item -LiteralPath $r.Image -Force
    Write-Ok "${name}: $dest\$name, $((Get-Item -LiteralPath (Join-Path $dest $name)).Length) bytes"
}
if ($failed) { Write-Err "src\tree: not every program was built (above)"; exit 1 }
exit 0
