# build-installer.ps1 - the build of src\installer: xHCI98's installer as it
# arrived (src\installer\README.md), with xHCI98's toolchains for it (roadmap
# task 0.1), its steps those of xHCI98's xhciinst\build.cmd and
# xhciinst\di\build.cmd.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File scripts\build-installer.ps1
#       [-Root <tree>] [-Arch x86,amd64] [-CoreDir <dir>]
#       [-Msvc6 <dir>] [-Wdk <dir>] [-Watcom <dir>] [-Ddk98 <dir>]
#       [-Defines <D>] [-Out <dir>] [-ReleaseScope full|98-up|noboot]
#
# The programs, under the names xHCI98 gave them, since theirs are not decided
# (src\installer\README.md, "Names"):
#   x86, MSVC 6.0:  RDCUINST.EXE (console), RDCUWIZ.EXE (window, /MT),
#                   RDCUWZ31.EXE (NT 3.1 and 3.5 window, full scope),
#                   RDCUSCR.EXE (the script installer, design record 0002,
#                   section 9.3),
#                   RDCUFIN.EXE (the upgrade's finishing program, design
#                   record 0002, section 6.12),
#                   SETUP.EXE (the package root's starter of the window)
#   amd64, WDK 7.1: RDCUIN64.EXE, RDCUWZ64.EXE, RDCUSC64.EXE, RDCUFN64.EXE
#   Win16, Open Watcom 2 and the Windows 98 SE DDK's setupx:
#                   RDCUDI.EXE (the 98 SE and ME device install helper)
# Flags as xHCI98's: /W3 /WX /O2, the C runtime linked statically, the
# core's xhci_psw.c and xhci_pirq.c compiled with XHCI_HOST_TEST as the
# host suites compile them; for RDCUDI.EXE -bt=windows -ml -zW -zu -s -wx
# -we -zq -oas, linked as system windows against setupx.lib.
#
# Outputs and staging go under out\installer, out\installer-98-up or out\installer-noboot,
# with images under the architecture folders (win16 for RDCUDI.EXE).
# -Out selects an absolute or repository-relative folder. A proof build
# without an explicit -Out uses out\installer-proof.
# A program that needs a part held back (src\installer\README.md, "What is
# held back") is not built, and what it lacks is said by name; every C file
# it compiles is compiled on its own too, so what compiles is reported unit by
# unit. Nothing is stubbed (scripts\build-programs.psm1).
#
# Kits: -Msvc6, else RDCU_MSVC6, else tools\MSVC600; -Wdk, else RDCU_WDK71,
# else tools\WinDDK71; -Watcom, else WATCOM, else tools\watcom; -Ddk98, else RDCU_W98DDK, else
# tools\win98ddk-extracted, whose four members RDCUDI.EXE is built against
# are held to the SHA-256 values below before they are copied into the stage
# (docs\build-and-test.md). -CoreDir, the root of rdc-usb-core's checkout,
# else as scripts\build-wdm.ps1 finds it (common.psm1, Resolve-CoreRoot:
# RDCU_CORE_ROOT, else ..\rdc-usb-core).
#
# -Programs names the programs to build (all when it names none); the build
# (scripts\build.ps1) names those that build while the connection manager's
# match is held back, and says which it leaves out.
#
# Exit 0 when every program asked for was built; 1 otherwise.

[CmdletBinding()]
param(
    [string]$Root = "",
    [ValidateSet("x86", "amd64", "win16")]
    [string[]]$Arch = @("x86", "amd64", "win16"),
    [string]$CoreDir = "",
    [string]$Msvc6 = "",
    [string]$Wdk = "",
    [string]$Watcom = "",
    [string]$Ddk98 = "",
    # A define given to every cl compile and link (as "/D<D>", e.g.
    # "RDCU_EHCI_OFFER=2"); "" gives none, the release's default of the
    # switch. A proof build's images go to a proof folder (below), never the
    # package's.
    [string]$Defines = "",
    # The images' folder under the tree, or, with
    # -Out, under that folder instead; "" with a define (a proof build)
    # takes out\installer-proof, never the package's.
    [string]$Out = "",
    # The programs to build, by their names; all of them when none is named.
    [string[]]$Programs = @(),
    [ValidateSet("full", "98-up", "noboot")]
    [string]$ReleaseScope = "full",
    [switch]$IndependentArch
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
Import-Module (Join-Path $PSScriptRoot "common.psm1") -Force
Import-Module (Join-Path $PSScriptRoot "build-programs.psm1") -Force
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path
Assert-9xOfferNames $Root
# A list given through -File arrives as one comma-separated string.
$Programs = @($Programs | ForEach-Object { $_ -split "," } | Where-Object { $_ -ne "" })
$CoreDir = Resolve-CoreRoot $Root $CoreDir
if (-not (Test-Path -LiteralPath $CoreDir -PathType Container)) { Write-Err "no core checkout at $CoreDir (-CoreDir, the root of rdc-usb-core's checkout)"; exit 1 }
$CoreDir = (Resolve-Path -LiteralPath $CoreDir).Path
$kits = Get-Kits $Root $Msvc6 $Wdk $Watcom $Ddk98
# A proof build (a define given) that names no -Out goes to its own folder,
# never the package's out\installer (design record 0002, section 8.15).
if ($Out -eq "") { $Out = if ($Defines -ne "") { "out\installer-proof" } elseif ($ReleaseScope -eq "98-up") { "out\installer-98-up" } elseif ($ReleaseScope -eq "noboot") { "out\installer-noboot" } else { "out\installer" } }
$outPath = if ([IO.Path]::IsPathRooted($Out)) { [IO.Path]::GetFullPath($Out) } else { Join-Path $Root $Out }

# Why each file a program reads may be absent (src\installer\README.md).
$cmWhy = "the connection manager's match, src\wdm\cm's cm_oscp.c and cm_oscp.h (staged as include\cm), not there"
$cmsWhy = "the match's SMBIOS half, rdc-usb-core's src\usb4\cm_oscs.c and cm_oscs.h (staged as include\cm; its design record 0064), not there"
$held = @{
    "..\include\cm\cm_oscp.c" = $cmWhy
    "..\include\cm\cm_oscp.h" = $cmWhy
    "..\include\cm\cm_oscs.c" = $cmsWhy
    "..\include\cm\cm_oscs.h" = $cmsWhy
}
# The headers a unit includes that may be held back: a unit that includes
# one is reported as reading it, so the reason is given beside the compiler's.
# The status record's layout is rdc-usb-core's src\usb4\cm_status.h, staged
# in include (its design record 0064, section 7).
$cmHeaders = @("..\include\cm_status.h", "..\include\rdcu_cm_query.h", "..\include\rdcu_cm_ejask.h")

$w3 = "/nologo /W3 /WX /O2" + $(if ($Defines -ne "") { " /D$Defines" } else { "" })
if ($ReleaseScope -eq "98-up") { $w3 += " /DRDCU_SCOPE_98UP /Gy" }
if ($ReleaseScope -eq "noboot") { $w3 += " /DRDCU_SCOPE_NOBOOT" }
$wlibs = "user32.lib gdi32.lib advapi32.lib comctl32.lib comdlg32.lib shell32.lib"
$common = @("rdcu_inst_eng.c", "rdcu_inst_silent.c", "rdcu_inst_core.c", "rdcu_inst_bootp.c", "rdcu_inst_bdk.c", "rdcu_inst_bdkw.c", "rdcu_inst_btm.c", "..\bootconv\rdcubcp.c", "..\bootconv\rdcubio.c", "..\ntboot\rdcubtp.c", "rdcu_inst_ej9x.c", "rdcu_inst_x98.c", "rdcu_inst_x98w.c", "rdcu_inst_left.c", "rdcu_inst_leftw.c", "rdcu_inst_wwdm.c", "rdcu_inst_wwdmw.c", "rdcu_inst_w95.c", "rdcu_inst_w95w.c", "rdcu_inst_nt.c", "rdcu_inst_ntw.c", "rdcu_inst_ntwf.c", "rdcu_inst_nusb.c", "rdcu_inst_stk.c", "rdcu_inst_cls.c", "rdcu_inst_vid.c", "rdcu_inst_pdr.c", "rdcu_inst_ext.c", "rdcu_inst_parts.c", "rdcu_inst_safe.c", "rdcu_inst_safew.c", "rdcu_inst_una.c", "rdcu_inst_unaw.c", "rdcu_inst_jrn.c", "rdcu_inst_jrnw.c", "rdcu_inst_unj.c", "rdcu_inst_upg.c", "rdcu_inst_upgw.c", "rdcu_inst_trkey.c", "rdcu_inst_trkeyw.c")

if ($ReleaseScope -eq "98-up") {
    $common = @($common | Where-Object { $_ -notmatch '^rdcu_inst_(w95w?|wwdmw?|ntw?|ntwf)\.c$' })
}

function New-InstallerTable {
    param([string]$A)
    $x64 = ($A -eq "amd64")
    $tool = if ($x64) { "wdk71" } else { "msvc6" }
    $mt = if ($x64) { "/MT" } else { "" }
    $sfx = if ($x64) { "64" } else { "" }
    $rcI = if ($x64) { "/i ""$($kits.Wdk)\inc\api"" " } else { "" }
    $rcScope = if ($ReleaseScope -eq "98-up") { "/d RDCU_SCOPE_98UP " } else { "" }
    $sub = if ($x64) { "5.02 /MACHINE:X64" } else { "4.0" }
    # The NT 3.1 loader refuses subsystem 4.0 before entry.
    $frontEndVersion = if ($ReleaseScope -ne "98-up") { "3.10" } else { "4.0" }
    $subC = if ($x64) { "CONSOLE,5.02 /MACHINE:X64" } else { "CONSOLE,$frontEndVersion" }
    $con = if ($x64) { "RDCUIN64.EXE" } else { "RDCUINST.EXE" }
    $win = if ($x64) { "RDCUWZ64.EXE" } else { "RDCUWIZ.EXE" }
    $scr = if ($x64) { "RDCUSC64.EXE" } else { "RDCUSCR.EXE" }
    # The upgrade's finishing program (design record 0002, section 6.12; design record 0056).
    $fin = if ($x64) { "RDCUFN64.EXE" } else { "RDCUFIN.EXE" }
    $objs = "inst_psw$sfx.obj inst_pirq$sfx.obj inst_board$sfx.obj cm_oscp$sfx.obj cm_oscs$sfx.obj"
    # The runtime unit for NT 3.1 (design record 0057, sections 5 and 13),
    # in the x86 console, script installer, window and SETUP.EXE: its two C
    # files and inst_rt31.obj, the object of its import names, linked
    # before the libraries. Not in the amd64 programs, nor in RDCUFIN.EXE,
    # which that record's table of the programs a person starts does not
    # name (its section 2).
    $rt = if ($x64) { @() } else { @("rdcu_rt31.c", "rdcu_rt31w.c") }
    $rtLink = if ($x64) { "" } else { "rdcu_rt31.c rdcu_rt31w.c inst_rt31.obj" }
    # The installer's own runtime unit for NT 3.1 (design record 0057,
    # section 13): rdcu_rt31i.c and inst_rt31i.obj, the object of its import
    # names, in the console, the script installer and the window alone.
    $rtI = if ($x64) { @() } else { @("rdcu_rt31i.c") }
    $rtILink = if ($x64) { "" } else { "rdcu_rt31i.c inst_rt31i.obj" }
    $pre = @(
        @{ Command = "cl $w3 $mt /DXHCI_HOST_TEST /c /Foinst_psw$sfx.obj ..\include\xhci_psw.c"; Reads = @("..\include\xhci_psw.c") },
        @{ Command = "cl $w3 $mt /DXHCI_HOST_TEST /c /Foinst_pirq$sfx.obj ..\include\xhci_pirq.c"; Reads = @("..\include\xhci_pirq.c") },
        @{ Command = "cl $w3 $mt /DXHCI_HOST_TEST /DCM_OSCP_RELEASE /c /Foinst_board$sfx.obj rdcu_inst_board.c"; Reads = @("rdcu_inst_board.c", "..\include\cm\cm_oscp.h", "..\include\cm\cm_oscs.h") },
        @{ Command = "cl $w3 $mt /DXHCI_HOST_TEST /DCM_OSCP_RELEASE /c /Focm_oscp$sfx.obj ..\include\cm\cm_oscp.c"; Reads = @("..\include\cm\cm_oscp.c", "..\include\cm\cm_oscs.h") },
        @{ Command = "cl $w3 $mt /DXHCI_HOST_TEST /DCM_OSCP_RELEASE /c /Focm_oscs$sfx.obj ..\include\cm\cm_oscs.c"; Reads = @("..\include\cm\cm_oscs.c", "..\include\cm\cm_oscs.h") }
    )
    # RDCUINST.EXE links LIBC (no /MT) on x86 and /MT on amd64, RDCUWIZ.EXE /MT on both.
    $conUnits = @(@{ File = "rdcuinst.c"; Flags = "$w3 $mt" }) + @($common + $rt + $rtI | ForEach-Object { @{ File = $_; Flags = "$w3 $mt" } }) +
        @(@{ File = "rdcu_inst_board.c"; Flags = "$w3 $mt /DXHCI_HOST_TEST /DCM_OSCP_RELEASE" })
    # The script installer: the console's units and flags, its own front end, the console's manifest.
    $scrUnits = @(@{ File = "rdcuscr.c"; Flags = "$w3 $mt" }) + @($conUnits | Select-Object -Skip 1)
    # The finishing program: the console's units and flags, its own WinMain, its version resource.
    $finUnits = @(@{ File = "rdcufin.c"; Flags = "$w3 $mt" }) + @($conUnits | Select-Object -Skip 1)
    $winUnits = @(@{ File = "rdcuwiz.c"; Flags = "$w3 /MT" }, @{ File = "rdcu_wiz_lay.c"; Flags = "$w3 /MT" }, @{ File = "rdcu_inst_help.c"; Flags = "$w3 /MT" }) +
        @($common + $rt + $rtI | ForEach-Object { @{ File = $_; Flags = "$w3 /MT" } })
    $preWin = @($pre | ForEach-Object { @{ Command = ($_.Command -replace "^cl $([regex]::Escape($w3)) $([regex]::Escape($mt))", "cl $w3 /MT"); Reads = $_.Reads } })
    $t = @(
        @{ Name = $con; Tool = $tool; Dir = "installer"; Output = $con; Held = $held; Units = $conUnits
           Steps = @(@{ Command = "rc $rcI/fo rdcuin$sfx.res rdcuinst.rc"; Reads = @("rdcuinst.rc", "rdcuinst.manifest", "rdcu_inst_btm.h", "rdcusil.reg", "..\wdm\txtsetup.oem", "..\include\rdcu_version.h") }) + $pre + @(
               @{ Command = "cl $w3 $mt /Fe$con rdcuinst.c $($common -join ' ') $objs $rtLink $rtILink rdcuin$sfx.res advapi32.lib /link /SUBSYSTEM:$subC"
                  Reads = @("rdcuinst.c") + $common + $rt + $rtI + $cmHeaders }) },
        @{ Name = $scr; Tool = $tool; Dir = "installer"; Output = $scr; Held = $held; Units = $scrUnits
           Steps = @(@{ Command = "rc $rcI/fo rdcusc$sfx.res rdcuinst.rc"; Reads = @("rdcuinst.rc", "rdcuinst.manifest", "rdcu_inst_btm.h", "rdcusil.reg", "..\wdm\txtsetup.oem", "..\include\rdcu_version.h") }) + $pre + @(
               @{ Command = "cl $w3 $mt /Fe$scr rdcuscr.c $($common -join ' ') $objs $rtLink $rtILink rdcusc$sfx.res advapi32.lib /link /SUBSYSTEM:$subC"
                  Reads = @("rdcuscr.c") + $common + $rt + $rtI + $cmHeaders }) },
        @{ Name = $fin; Tool = $tool; Dir = "installer"; Output = $fin; Held = $held; Units = $finUnits
           Steps = @(@{ Command = "rc $rcI/fo rdcufn$sfx.res rdcufin.rc"; Reads = @("rdcufin.rc", "..\include\rdcu_version.h") }) + $pre + @(
               @{ Command = "cl $w3 $mt /Fe$fin rdcufin.c $($common -join ' ') $objs rdcufn$sfx.res advapi32.lib user32.lib /link /SUBSYSTEM:WINDOWS,$sub"
                  Reads = @("rdcufin.c") + $common + $cmHeaders }) },
        @{ Name = $win; Tool = $tool; Dir = "installer"; Output = $win; Held = $held; Units = $winUnits
           Steps = @(@{ Command = "rc $rcI$rcScope/fo rdcuwz$sfx.res rdcuwiz.rc"; Reads = @("rdcuwiz.rc", "rdcuwiz.manifest", "rdcu_inst_btm.h", "rdcusil.reg", "..\wdm\txtsetup.oem", "rdcuwiz_res.h", "..\tree\rdcutree.ico", "..\include\rdcu_version.h") }) + $preWin + @(
               @{ Command = "cl $w3 /MT /Fe$win rdcuwiz.c rdcu_wiz_lay.c $($common -join ' ') rdcu_inst_help.c $objs $rtLink $rtILink rdcuwz$sfx.res $wlibs /link /SUBSYSTEM:WINDOWS,$sub"
                  Reads = @("rdcuwiz.c", "rdcu_wiz_lay.c", "rdcu_inst_help.c") + $common + $rt + $rtI + $cmHeaders }) }
    )
    if (-not $x64 -and $ReleaseScope -ne "98-up") {
        $earlyFlags = "$w3 /MT /DRDCU_EARLY_WIZ"
        $earlyUnits = @(@{ File = "rdcuwiz.c"; Flags = $earlyFlags }, @{ File = "rdcu_wiz31.c"; Flags = "$w3 /MT" }) +
            @($winUnits | Select-Object -Skip 1)
        $t += @{ Name = "RDCUWZ31.EXE"; Tool = $tool; Dir = "installer"; Output = "RDCUWZ31.EXE"; Held = $held; Units = $earlyUnits
                 Steps = @(@{ Command = "rc /fo rdcuwz31.res rdcuwz31.rc"; Reads = @("rdcuwz31.rc", "rdcuwiz.rc", "rdcu_wiz31.h", "rdcuwiz.manifest", "rdcu_inst_btm.h", "rdcusil.reg", "..\wdm\txtsetup.oem", "rdcuwiz_res.h", "..\tree\rdcutree.ico", "..\include\rdcu_version.h") }) + $preWin + @(
                     @{ Command = "cl $earlyFlags /c /Fordcuwz31.obj rdcuwiz.c"; Reads = @("rdcuwiz.c", "rdcu_wiz31.h") },
                     @{ Command = "cl $w3 /MT /FeRDCUWZ31.EXE rdcuwz31.obj rdcu_wiz31.c rdcu_wiz_lay.c $($common -join ' ') rdcu_inst_help.c $objs $rtLink $rtILink rdcuwz31.res $wlibs /link /SUBSYSTEM:WINDOWS,3.10 /OSVERSION:3.10"
                        Reads = @("rdcu_wiz31.c", "rdcu_wiz31.h", "rdcu_wiz_lay.c", "rdcu_inst_help.c") + $common + $rt + $rtI + $cmHeaders }) }
    }
    if (-not $x64) {
        $t += @{ Name = "SETUP.EXE"; Tool = "msvc6"; Dir = "installer"; Output = "SETUP.EXE"; Held = $held
                 Units = @(@("rdcu_setup.c") + $rt | ForEach-Object { @{ File = $_; Flags = $w3 } })
                 Steps = @(
                     @{ Command = "rc /fo rdcu_setup.res rdcu_setup.rc"; Reads = @("rdcu_setup.rc", "rdcu_setup.manifest", "..\tree\rdcutree.ico", "..\include\rdcu_version.h") },
                     @{ Command = "cl $w3 /FeSETUP.EXE rdcu_setup.c $rtLink rdcu_setup.res user32.lib shell32.lib /link /SUBSYSTEM:WINDOWS,$frontEndVersion"; Reads = @("rdcu_setup.c") + $rt }) }
    }
    return $t
}

# The four members of the Windows 98 SE DDK RDCUDI.EXE is compiled and linked
# against, and their SHA-256 values, as xHCI98 records them (its
# docs/references/README.md in that snapshot): the 98 windows.h, since Open
# Watcom's is the Windows 3.1 one, which lacks HKEY and NMHDR.
$ddkMembers = @(
    @{ Member = "INC_WIN98_INC16_SETUPX.H"; Dirs = @("all\INCS_DDK", "incs"); To = "inc\setupx.h"; Sha = "aef84421a79596dcf6c7aaa90af03466e73a1a36bf83ae953138a9252421e815" },
    @{ Member = "INC_WIN98_INC16_PRSHT.H"; Dirs = @("all\INCS_DDK", "incs"); To = "inc\prsht.h"; Sha = "e829f4c657e9ad3ec259b8ea8786a22064b1f1a9976ec6b090cc01d7ee4418a5" },
    @{ Member = "INC_WIN98_INC16_WINDOWS.H"; Dirs = @("all\INCS_DDK", "incs"); To = "inc\windows.h"; Sha = "2578d377949f1b46909ee300572acb4c0f9e5010032a4bb215a93688844d9b9a" },
    @{ Member = "LIB_WIN98_SETUPX.LIB"; Dirs = @("all\BINS_DDK", "bins"); To = "setupx.lib"; Sha = "726554e15a456db37c9960aa12975e35080227403681e5bc132c94c052a98e4c" }
)

function Copy-Ddk98 {
    # $null when the four are staged; otherwise why not.
    param([string]$DiDir)
    $obj = Join-Path $DiDir "obj"
    [void](New-Item -ItemType Directory -Path (Join-Path $obj "inc") -Force)
    foreach ($m in $ddkMembers) {
        $found = $null
        foreach ($d in $m.Dirs) {
            $p = Join-Path (Join-Path $kits.Ddk98 $d) $m.Member
            if (Test-Path -LiteralPath $p -PathType Leaf) { $found = $p; break }
        }
        if ($null -eq $found) { return "$($m.Member) is not under $($kits.Ddk98) (-Ddk98, RDCU_W98DDK, default tools\win98ddk-extracted)" }
        $got = (Get-FileHash -LiteralPath $found -Algorithm SHA256).Hash.ToLowerInvariant()
        if ($got -ne $m.Sha) { return "$found hashes to $got, not $($m.Sha)" }
        Copy-Item -LiteralPath $found -Destination (Join-Path $obj $m.To) -Force
    }
    return $null
}

$diFlags = "-bt=windows -ml -zW -zu -s -wx -we -zq -oas"
if ($ReleaseScope -eq "98-up") { $diFlags += " -dRDCU_SCOPE_98UP" }
$diTable = @{
    Name = "RDCUDI.EXE"; Tool = "watcom"; Dir = "installer\di"; Output = "rdcudi.exe"; Held = $held
    Units = @(@{ File = "rdcudi.c"; Flags = $diFlags }, @{ File = "rdcu_di_sys.c"; Flags = $diFlags }, @{ File = "rdcu_di_core.c"; Flags = $diFlags })
    Steps = @(
        @{ Command = "wcc $diFlags rdcudi.c"; Reads = @("rdcudi.c", "rdcu_di_sys.h", "rdcu_di_core.h", "..\..\include\rdcu_version.h", "obj\inc\setupx.h", "obj\inc\windows.h") },
        @{ Command = "wcc $diFlags rdcu_di_sys.c"; Reads = @("rdcu_di_sys.c") },
        @{ Command = "wcc $diFlags rdcu_di_core.c"; Reads = @("rdcu_di_core.c") },
        @{ Command = "wlink system windows option quiet option map=rdcudi.map option stack=16k name rdcudi.exe file { rdcudi.obj rdcu_di_sys.obj rdcu_di_core.obj } library obj\setupx.lib"; Reads = @("obj\setupx.lib") },
        @{ Command = "wrc -q -bt=windows rdcudi.rc rdcudi.exe"; Reads = @("rdcudi.rc", "rdcudi.ver") })
}

$failed = 0
if ($IndependentArch -and $Arch.Count -ne 1) { throw "-IndependentArch requires one architecture" }
$stageName = if ($IndependentArch) { "stage-$($Arch[0])" } else { "stage" }
$stage = Join-Path $outPath $stageName
Write-Step "src\installer: staging installer, tree, include, bootconv, NT boot and core inputs"
try { New-ProgramStage $Root $stage $CoreDir @("installer", "tree", "include", "bootconv")
      # The console and window resource scripts embed this full x86 OEM template.
      Copy-Item -LiteralPath (Join-Path $Root "src\wdm\txtsetup.oem") -Destination (Join-Path $stage "wdm") } catch { Write-Err "$_"; exit 1 }
# SETUP.EXE and the wizard carry the Tree's green icon.
& (Join-Path $PSScriptRoot "make-icons.ps1") -OutDir (Join-Path $stage "tree")
# The object of the runtime unit's import names, which the x86 programs a
# person starts to install link (design record 0057, section 13).
New-Rt31Object (Join-Path $stage "installer\inst_rt31.obj")
# The installer's own runtime unit's import names (design record 0057,
# section 13), in the x86 console, script installer and window.
New-Rt31InstallerObject (Join-Path $stage "installer\inst_rt31i.obj")

# An architecture this run does not build keeps no program image of an
# earlier run either.
foreach ($a in @("x86", "amd64")) {
    if ($IndependentArch -or $Arch -contains $a) { continue }
    foreach ($p in (New-InstallerTable $a)) {
        $old = Join-Path $outPath "$a\$($p.Name)"
        if (Test-Path -LiteralPath $old -PathType Leaf) { Remove-Item -LiteralPath $old -Force }
    }
}
# The Win16 helper likewise, before its selection and its kit's checks.
$oldDi = Join-Path $outPath "win16\RDCUDI.EXE"
if ((-not $IndependentArch -or $Arch -contains "win16") -and
    (Test-Path -LiteralPath $oldDi -PathType Leaf)) { Remove-Item -LiteralPath $oldDi -Force }
foreach ($a in $Arch) {
    if ($a -eq "win16") {
        if ($Programs.Count -gt 0 -and $Programs -notcontains "RDCUDI.EXE") { continue }
        $why = Test-ToolKit $kits "watcom"
        if ($null -eq $why) { $why = Copy-Ddk98 (Join-Path $stage "installer\di") }
        if ($null -eq $why) { $why = New-Win16Version $kits (Join-Path $stage "installer\di") "rdcudi" }
        if ($null -ne $why) { Write-Err "RDCUDI.EXE: not built: $why"; $failed = 1; continue }
        $tables = @($diTable)
    } else {
        $tables = New-InstallerTable $a
    }
    foreach ($p in $tables) {
        # A program's image from an earlier run never stands in for this
        # run's: it goes before the program is built, and when the program
        # is not built in this run (so the packages, scripts\make-packages.ps1,
        # take only what this run made).
        $old = Join-Path $outPath "$a\$($p.Name)"
        if (Test-Path -LiteralPath $old -PathType Leaf) { Remove-Item -LiteralPath $old -Force }
        if ($Programs.Count -gt 0 -and $Programs -notcontains $p.Name) { continue }
        Write-Step "src\installer: $($p.Name) ($a)"
        $r = Invoke-Program $kits $stage $p
        foreach ($l in $r.Report) { Write-Host $l }
        if (-not $r.Built) { $failed = 1; continue }
        $dest = Join-Path $outPath "$a"
        [void](New-Item -ItemType Directory -Path $dest -Force)
        Copy-Item -LiteralPath $r.Image -Destination (Join-Path $dest $p.Name) -Force
        # out\ holds each image once: the import check reads every binary under it.
        Remove-Item -LiteralPath $r.Image -Force
        Write-Ok "$($p.Name): $Out\$a\$($p.Name), $((Get-Item -LiteralPath (Join-Path $dest $p.Name)).Length) bytes"
    }
}
if ($failed) { Write-Err "src\installer: not every program was built (above)"; exit 1 }
exit 0
