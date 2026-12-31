# run-host-tests.ps1 - the host suites of xHCI98's installer and USB Tree that
# run on the files arrived here alone (tests\host, src\installer\README.md and
# src\tree\README.md, "Host tests"), built as xHCI98's test\run-host-tests.cmd
# builds them: MSVC 6.0,
# cl /nologo /W3 /WX /Za /DXHCI_HOST_TEST, each suite with the files that
# script links it with, and each run and read for its "N checks, 0 failures"
# line.
#
#   powershell -NoProfile -ExecutionPolicy Bypass -File tests\run-host-tests.ps1
#       [-Root <tree>] [-CoreDir <dir>] [-ClassDir <dir>] [-Msvc6 <dir>] [-Suite <name[,name...]>] [-Rebuild]
#       [-Jobs <n>] [-TimingLog <file>]
#       [-CheckStage [-StageDir <dir>] | -CheckIcons]
#
# The guest gate self-tests (tests\guests\gate\test_gate.py,
# tests\guests\stress\test_stress.py and tests\guests\upgrade\test_upgrade.py),
# the rig core's screen pin test (tests\guests\rigcore\test_screen_pin.py), its known-dialog
# catalogue with the screenshot replay corpus (test_catalogue.py: every kept failing screen must still read as
# recorded), its stuck-leg watcher (test_stuck.py) and raw-log seal (test_rawlog.py), and the
# PE stamp tool's tests (tests\test-stamp-pe.py) run uncached before the core and
# kit checks.
#
# The suites, in a stage under out\tests\host (scripts\build-programs.psm1,
# New-ProgramStage, with tests\host beside src\installer, src\tree and
# src\include and the core's files): test_wizlay, test_di, test_dijob,
# test_trpop, test_trctx and test_trpsw; and this repository's own suite of
# the bus driver's 0x32 rules, test_urbx (src\wdm\rdcu_urbx.h with the core's
# xhci_pipe.c; design record 0005), and of its fill of an isochronous
# transfer's packet lengths, test_isofill (src\wdm\rdcu_hcd_io.c, staged in
# wdm and read, with the core's xhci_pipe.c; rdc-usb-core's design record
# 0063, question 1374), and of the bandwidth figures of the
# WMI block GUID_USB_WMI_DEVICE_PERF_INFO, test_perf (src\wdm\rdcu_perf.h;
# design record 0014), and of the DMA memory's boot ledger across driver
# images, test_ledger (src\wdm\rdcu_ledger.h with the core's xhci_stage.c;
# design record 0001, section 6.6); and xHCI98's suite of RDCUPFW's pure halves, test_pfw
# (src\vxd\pfw's rdcu_pfw_scan.c, rdcu_pfw_line.c and rdcu_pfw_ids.c and
# src\wdm\pfw's rdcu_pfw_ntdec.c, with src\wdm\cm's rdcucm.inf; design
# record 0017, section 11.2); and xHCI98's suite of interrupt mode 4's
# pure half, test_msg4 (src\wdm\rdcu_msg4.c with the core's xhci_poll.c, as
# xHCI98's runner links it; design record 0009); and this repository's
# suite of where mode 4 may run, test_m4gate (src\wdm\rdcu_m4gate.c; design
# record 0009, section 13); and this repository's suite of whether the
# shutdown gives the xHCI controller back to its firmware, test_s5hb
# (src\wdm\rdcu_s5hb.c; design record 0060, section 18); and this
# repository's suite of the start's check
# beside WINUSB's NT driver, test_coex (src\wdm\rdcu_coex.c; design record
# 0061, section 7); and this repository's suite of the pure part of NT 3.1
# to 4.0's boot piece under rdc-winwdm, test_ntboot (src\ntboot\rdcubtp.c;
# design record 0068, section 7), and of its key list's generator, test_ntkeys
# (src\ntboot\rdcukeys.c with src\installer\rdcu_inst_nt.c, held to the
# installer's NT route's writes); and this repository's suite of usbstor kept a
# boot driver when the system disk is behind this driver, test_ustor
# (src\wdm\rdcu_ustor.c; design record 0058); and xHCI98's suite of the
# operating system's message-signalled interrupts and the x86 helper's
# channel, test_msi (src\wdm\xhci_msi.c and xhci_hlpr.c, as xHCI98's runner
# and rdc-usb-core's linked it; design record 0018, section 4); and xHCI98's
# suite of the connection manager's known-board route, test_cm_oscp
# (src\wdm\cm\cm_oscp.c, staged as include\cm, with rdc-usb-core's
# src\usb4\cm_oscs.c beside it, the SMBIOS half, whose own cases are that
# repository's test_cm_oscs since its design record 0064), built twice as xHCI98's
# runner and rdc-usb-core's built it: as the driver's host build, and as
# test_cm_oscp_rel with CM_OSCP_RELEASE, as the installer compiles it
# (rdc-usb-core design record 0051, step 4); and this
# repository's suite
# of the streams header, test_streams_map (src\include\rdcu_streams.h with
# rdc-usb-core's src\include\rdcustream.h and rdcuhost.h, staged from the
# core's checkout given as -CoreDir, as coreinc; design record
# 0011, section 5.6), also built and run on amd64, with WDK
# 7.1's amd64 compiler and without /Za, which that kit's headers do not
# take, because its layouts are asserted per target. And the suite of this
# project's usbd.sys, test_usbd (src\wdm\usbd\rdcu_usbd.c with the core's
# xhci_pipe.c; design record 0024, section 11), run on amd64 too.
# And this repository's suite of the shared host unit and the transfer
# model's pure parts, test_wsvc (src\wdm\rdcu_wsvc_pure.c, staged in wdm;
# design record 0060, sections 6 and 8), run on amd64 too.
# And this repository's suite of the walk and answers of a select's
# interface entries, test_cfgpure (src\wdm\rdcu_hcd_cfgpure.c, staged in
# wdm, with the core's xhci_pipe.c; design record 0060, section 17.2), run
# on amd64 too.
# And this repository's suite of the value 2 of RdcUsbCmRingInterrupt in
# Setup's and the Tree's rows, test_cmring (src\installer\rdcu_inst_core.c
# with src\tree\rdcu_tr_set.c, linked as xHCI98's runner links test_trset;
# design record 0017, section 12, step 9).
# And this repository's suite of the contract's services rdc-usb-core's
# record 0050, pair 6 asks of the bus driver, test_csvc
# (src\wdm\rdcu_hcd_csvc.c with RDCU_CSVC_HOST, staged in wdm, against the
# model test_csvc.h and the core's rdcuhost.h as coreinc), run on amd64 too,
# where a size past 32 bits is held; with record 0058, step 5 the
# controller's DMA blocks and their register too.
# And test_hcd_clientstate, running the actual provider in
# src\wdm\rdcu_hcd_enum.c with the client-state shim and the extracted
# hcdResumeKeepWait body, on x86 and amd64.
# Record 0083's test_xhci_suspbridge builds the Windows adapter, settlement
# and worker bodies with kernel fakes. It runs at both host widths.
# And xHCI98's suites of the Tree's files that link the connection manager's
# answer builders, test_trrst, test_trlog, test_trpci, test_tracpi and
# test_trnet plus this project's test_trnet_device (src\wdm\cm and the
# core's src\usb4, staged as include\cm).
# And xHCI98's suite of the link-state channel's pure half, test_cm_nvlink
# (src\wdm\cm\rdcu_cm_nvlink.c with tier A's tbt_topo.h, staged as
# include\cm; design record 0028, section 9).
# And xHCI98's suite of the connection manager's port lists and tunnel id,
# test_cm_ports (src\wdm\cm\cm_ports.c, tier B, staged as include\cm, with
# rdcucm.inf and rdcucmf.inf, which it reads; design record 0017, section 11.2).
# And xHCI98's suites of the connection manager's state machines, each on its
# pure half in src\wdm\cm, staged as include\cm, linked as xHCI98's runner
# links them: test_cm_breq, test_cm_call, test_cm_eject (with
# rdcu_cm_nvlink.c), test_cm_irq, test_cm_iso, test_cm_marks (with
# cm_ports.c), test_cm_noirq and test_cm_pwrr; test_cm_breq and test_cm_irq
# run on amd64 too, whose resource descriptors are larger; and this
# repository's test_cm_smgap, rules of rdcu_cm_eject.c and rdcu_cm_marks.c
# those suites leave unread (design record 0017, section 11.2; task 9.14;
# docs\testing\cm-tier-b-suites.md).
# And this repository's suites of the upgrade's journal, test_jrn
# (src\installer\rdcu_inst_jrn.c; design record 0002, sections 6.6, 6.7 and 6.9),
# and of the Windows disk's place on 98 SE and ME, test_bdk
# (src\installer\rdcu_inst_bdk.c; design record 0002, sections 6.3, 6.9 and 6.11),
# and of the upgrade's first stage as the engine runs it, test_upg
# (src\installer\rdcu_inst_upg.c with rdcu_inst_jrn.c and rdcu_inst_x98.c; design record 0056).
# And of the leftovers of an uninstalled xHCI98, test_left
# (src\installer\rdcu_inst_left.c with rdcu_inst_x98.c; design record 0002, section 6.4).
# And of the detection of rdc-winwdm, test_wwdm (src\installer\rdcu_inst_wwdm.c;
# design record 0054). And of the install on Windows 95, test_w95
# (src\installer\rdcu_inst_w95.c with rdcu_inst_stk.c and rdcu_inst_core.c;
# design record 0057, section 7), and its helper's pciread job, test_w95pci
# (src\installer\rdcu_inst_w95.c with di\rdcu_di_core.c; question 1333).
# And of the staged INFs, confirmed plan steps and results on the four
# installer routes when the EHCI box acts, test_ehcistage (design record
# 0002, sections 8.13 and 8.15), with fixtures for Windows I/O.
# test_coregate runs the EHCI driver's core gate (rdcu_ehci_pnp.c) on threads
# with priorities (design record 0291).
# test_ehcipci runs the EHCI PCI PDO write and window services against fake hardware.
# test_xhci_reset runs rdcuxhci.sys's restore after a port reset, with the
# core's fence of a pipe that has streams, and an altered copy of it.
#
# test_ehciiso runs the WDM isochronous request and bounce cache against
# the core contract with a fake pipe (design record 0016, section 16).
# And of the install on NT 3.1 to 4.0 under rdc-winwdm, test_ntinst
# (src\installer\rdcu_inst_nt.c; design record 0057, section 6), which reads
# the older systems' INFs rdcuxhcw.inf, rdcuehcw.inf and rdcucmw.inf, staged
# as nt3-4. And of the runtime unit of the x86 programs for NT 3.1, its pure
# half, test_rt31 (src\installer\rdcu_rt31.c; design record 0057, section 13).
# And of the 98/ME storage bridge's two copies, their order and their
# rollback on a file set that fails them on purpose, with the UAS bridge's
# transaction beside it, test_pdr (src\installer\rdcu_inst_pdr.c; design
# record 0063).
# And xHCI98's suite of USB4 networking's upcall queues of 98 SE and ME,
# test_net_upq (src\wdm\net\rdcu_net_upq.c, staged as wdm\net with
# src\wdm\xhci_compat.h as wdm; design record 0032, section 11.2).
# And this repository's suite of the controller names (roadmap task 11.5),
# test_names (src\installer\rdcu_inst_core.c's table of names, the names it
# builds and its FriendlyName decision), which reads rdcuxhci.inf and
# rdcuxhci-amd64.inf (as wdm), rdcucm.inf and rdcucm-amd64.inf (as
# include\cm) and docs\using\controller-names.md (as docs) and holds each
# name to the table.
# And this project's suites of the three units that had none of their own:
# test_board (src\installer\rdcu_inst_board.c, the ASM4242 board's identity,
# linked with cm_oscp.c and the core's cm_oscs.c as the installer compiles it,
# /DCM_OSCP_RELEASE), test_help and test_help_98up (src\installer\rdcu_inst_help.c, the Help
# texts and their routes) and test_trset (src\tree\rdcu_tr_set.c, the Tree's
# settings table, its values, its texts and the elevated run's request).
# And this repository's suites of two more units that had none: test_qry
# (src\wdm\rdcu_qry.c, rdcu_qryb.h, the query answer builder: every framing
# branch of XhciQryAnswer over each buffer tier, the read-backs and *info)
# test_usbid (src\wdm\rdcu_usbid.c, a whole CDC device's compatible-id
# triple on the NT family, and rdcu_hcd_pdo.c's and usbdi.c's use of it, read
# from the stage; design record 0251)
# and test_dname (src\wdm\rdcu_dname.c, the controller's \DosDevices name
# bitmap: claim, claim-down, release, held, a full bitmap, its wraparound,
# and the probe's and the delete's statuses).
# And this repository's suite of Windows 8's client contract, test_usbdx
# (src\wdm\rdcu_usbdx.c; design record 0011, sections 2 and 3.3): the V1
# interface query answered at 0x602, the STATIC_STREAMS capability, the URB
# 0x35 open of 15 streams, and the short-read rule (XhciUsbdxShortOk),
# replaying xHCI98's field case of Windows 8's uaspstor carried back to
# Windows 7 x64 (xHCI98 design record 13 sections 6.13.11-6.13.12; run-50,
# "50.25", legs G1, G2, L1 and L2).
# And this repository's suite of the log export's door of both WDM
# drivers, test_lgx (src\wdm\rdcu_lgx.c with src\include\rdculogx.h, around
# rdc-usb-core's src\common\usblogx.c and usblogw.c, the contract build,
# staged from the core's checkout as corecom with rdcucore.h in coreinc;
# design record 0064, section 6).
# And this repository's suite of the streams extension's pure half,
# test_sext (src\wdm\rdcu_sext.c, IOCTL_RDCU_STREAMS_EXT's checks and
# answers, against rdc-usb-core's rdcutypes.h; design record 0011, section
# 9), on x86 and amd64.
# And this project's suites of the two installer units that had none of
# their own: test_bootp (src\installer\rdcu_inst_bootp.c, whether the disk
# Windows starts from sits below a devnode that names a filter, against a
# fake configuration manager and SetupAPI) and test_silentinst
# (src\installer\rdcu_inst_silent.c, the silent install's SilentClasses
# merge, against an in-memory registry); both compile with
# tests\host\fakewin's headers in place of Windows'.
# test_btm runs the installer boot-media self-test with the TXTSETUP.OEM
# resource, checking Setup target mappings and the folder and floppy
# offer masks.
# xHCI98's test_inst and its test_trset, which read xHCI98's INFs and more
# that is not here, are still not carried (the READMEs). Suites run on x86
# with MSVC 6.0 unless marked Amd64Only. WDK 7.1 runs the amd64 legs for
# suites marked Amd64 or Amd64Only.
#
# Kits: -Msvc6, else RDCU_MSVC6, else tools\MSVC600; WDK 7.1 (for the amd64
# leg): RDCU_WDK71, else tools\WinDDK71. -CoreDir, the root of
# rdc-usb-core's checkout, else as scripts\build-wdm.ps1 finds it
# (scripts\common.psm1, Resolve-CoreRoot).
#
# A suite whose inputs are unchanged is not built again (tests\testcache.ps1):
# its image is kept in obj\testcache with a stamp of its sources, the headers
# they include, the toolchain's files and libraries, the toolchain's own
# environment and the command line, and run from there; -Rebuild, or
# RDCU_REBUILD=1, builds every suite. The reuse is for iteration only: a result
# that is recorded comes from a run with -Rebuild or RDCU_REBUILD=1
# (docs\build-and-test.md, "Reuse of test programs").
#
# -CheckStage builds and runs nothing and needs no kit: it stages as a run does,
# into the folder -StageDir names (required with it, and new or empty: the stage
# makes it again, so it is a scratch folder and never out\tests\host), prints "row: <name>
# <sources>" for each row of the $suites table as it stands, and "missing: <name>
# <file>" for each file or folder a row names that the stage does not hold, and
# exits 1 when any is missing (scripts\check-suites.py reads this).
#
# -CheckIcons runs only the generated icon check and needs no kit or core.
#
# Exit 0 when every selected check reported no failure; 1 otherwise.

[CmdletBinding()]
param(
    [string]$Root = "",
    [string]$CoreDir = "",
    [string]$ClassDir = "",
    [string]$Msvc6 = "",
    [switch]$Rebuild,
    [switch]$CheckStage,
    [switch]$CheckIcons,
    [string]$StageDir = "",
    [string]$CacheDir = "",
    [string]$Suite = "",
    [int]$Jobs = 0,
    [string]$TimingLog = ""
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version 2.0
$scripts = Join-Path $PSScriptRoot "..\scripts"
Import-Module (Join-Path $scripts "common.psm1") -Force
Import-Module (Join-Path $scripts "build-programs.psm1") -Force
. (Join-Path $PSScriptRoot "testcache.ps1")
if ($Root -eq "") { $Root = Get-RepoRoot }
$Root = (Resolve-Path -LiteralPath $Root).Path
$python = if ($env:RDCU_PYTHON) { $env:RDCU_PYTHON } else { "python" }
$iconCheck = Join-Path $Root "tests\host\check_icons.py"
if ($CheckIcons) {
    & $python -B $iconCheck $Root
    exit $LASTEXITCODE
}
# The wording check uses only source text, so it can run without the kits.
if (-not $CheckStage -and $Suite -in @("", "t_drafts")) {
    & (Join-Path $Root "tests\host\t_drafts.ps1") -Root $Root
    if ($Suite -eq "t_drafts") { exit 0 }
}
$selected = $Suite -split ","
# The native Windows 95 network INF check also needs only source text.
if (-not $CheckStage -and ($Suite -eq "" -or $selected -contains "check_w95_net_inf")) {
    & (Join-Path $Root "tests\host\check_w95_net_inf.ps1") -Root $Root
    if (@($selected -ne "check_w95_net_inf").Count -eq 0) { exit 0 }
}
$gateRuns = @()
$releaseGateTests = @()
if (-not $CheckStage -and $Suite -eq "") {
    $releaseGateTests = @(
        "tests\guests\gate\test_gate.py",
        "tests\guests\gate\test_stage_imports.py",
        "tests\guests\stress\test_stress.py",
        "tests\guests\upgrade\test_upgrade.py",
        "tests\guests\upgrade\x98\test_rig.py",
        "tests\guests\rigcore\test_resume.py",
        "tests\guests\install\test_install.py",
        "tests\guests\installer\test_tb_eval.py",
        "tests\guests\installer\test_e0_stage.py",
        "tests\test-release-guest-gates.py",
        "tests\guests\rigcore\test_screen_pin.py",
        "tests\guests\screens_nt6_test.py",
        "tests\guests\rigcore\test_catalogue.py",
        "tests\guests\rigcore\test_stuck.py",
        "tests\guests\rigcore\test_stalldump.py",
        "tests\guests\rigcore\test_rawlog.py",
        "tests\guests\rigcore\test_sfr.py",
        "tests\test-stamp-pe.py"
    )
}
function Start-ReleaseGateTests {
    # The self-tests are independent of each other and of the staging: they start together just before the
    # staging (after every early exit above, so none is left running), run beside it, and are read in this
    # order before the first suite runs. They took 4 of the run's 9 minutes one after the other.
    foreach ($test in $releaseGateTests) {
        $tag = [IO.Path]::GetFileNameWithoutExtension($test) + "-" + [guid]::NewGuid().ToString("N").Substring(0, 8)
        $so = Join-Path ([IO.Path]::GetTempPath()) "rdcu-gate-$tag.out"
        $se = Join-Path ([IO.Path]::GetTempPath()) "rdcu-gate-$tag.err"
        # the script path is quoted: Start-Process joins its arguments into one command line
        $p = Start-Process -FilePath $python -ArgumentList @("-B", "-I", ('"' + (Join-Path $Root $test) + '"')) `
            -PassThru -NoNewWindow -RedirectStandardOutput $so -RedirectStandardError $se
        $null = $p.Handle   # keeps the exit code readable after WaitForExit
        $script:gateRuns += @{ Test = $test; Process = $p; Out = $so; Err = $se }
    }
}
function Stop-ReleaseGateTests {
    # The self-tests still running are stopped and their output files removed (a failed one, or an early stop).
    foreach ($g in $script:gateRuns) {
        if (-not $g.Process.HasExited) { try { $g.Process.Kill() } catch { } }
        foreach ($f in @($g.Out, $g.Err)) { if (Test-Path -LiteralPath $f) { Remove-Item -LiteralPath $f -Force -ErrorAction SilentlyContinue } }
    }
    $script:gateRuns = @()
}
function Wait-ReleaseGateTests {
    # Prints each self-test's output in order and stops at the first that failed.
    foreach ($g in @($script:gateRuns)) {
        $g.Process.WaitForExit()
        foreach ($f in @($g.Out, $g.Err)) {
            if (Test-Path -LiteralPath $f) { Get-Content -LiteralPath $f | ForEach-Object { Write-Host $_ }; Remove-Item -LiteralPath $f -Force }
        }
        if ($g.Process.ExitCode -ne 0) {
            Stop-ReleaseGateTests
            throw "release gate self-test failed: $($g.Test)"
        }
    }
    $script:gateRuns = @()
}
$CoreDir = Resolve-CoreRoot $Root $CoreDir
if (-not (Test-Path -LiteralPath $CoreDir -PathType Container)) { Write-Err "no core checkout at $CoreDir (-CoreDir, the root of rdc-usb-core's checkout)"; exit 1 }
$CoreDir = (Resolve-Path -LiteralPath $CoreDir).Path
if ($ClassDir -eq "") {
    $ClassDir = if (($fdEnv = Get-FunctionDriversEnvDir)) { $fdEnv } else { Join-Path $Root "..\rdc-usb-function-drivers" }
}
if (Test-Path -LiteralPath $ClassDir -PathType Container) {
    $ClassDir = (Resolve-Path -LiteralPath $ClassDir).Path
} elseif ($PSBoundParameters.ContainsKey("ClassDir")) {
    throw "no function-driver checkout at $ClassDir"
}
$kits = Get-Kits $Root $Msvc6
if (-not $CheckStage) {
    $why = Test-ToolKit $kits "msvc6"
    if ($null -ne $why) { Write-Err $why; exit 1 }
}

$suites = @(
    @{ Name = "test_msbv_abort"; Src = "test_msbv_abort.c /I..\include /I..\msbv\adapt"; RequiresClass = $true },
    @{ Name = "test_wizlay"; Src = "test_wizlay.c ..\installer\rdcu_wiz_lay.c" },
    @{ Name = "test_di"; Src = "test_di.c ..\installer\di\rdcu_di_core.c" },
    @{ Name = "test_dijob"; Src = "test_dijob.c ..\installer\rdcu_inst_core.c ..\installer\di\rdcu_di_core.c" },
    @{ Name = "test_trpop"; Src = "test_trpop.c ..\tree\rdcu_tr_pop.c" },
    @{ Name = "test_trctx"; Src = "test_trctx.c ..\tree\rdcu_tr_ctx.c" },
    @{ Name = "test_trwcm"; Src = "test_trwcm.c ..\tree\rdcu_tr_wcm.c" },
    @{ Name = "test_trpsw"; Src = "test_trpsw.c ..\tree\rdcu_tr_pswt.c ..\include\xhci_psw.c" },
    @{ Name = "test_tr"; Src = "test_tr.c ..\tree\rdcu_tr_core.c ..\installer\rdcu_inst_core.c ..\wdm\rdcu_mark_core.c" },
    @{ Name = "test_cmring"; Src = "test_cmring.c ..\tree\rdcu_tr_set.c ..\tree\rdcu_tr_core.c ..\installer\rdcu_inst_core.c ..\wdm\rdcu_mark_core.c ..\include\xhci_psw.c" },
    @{ Name = "test_trreg"; Src = "test_trreg.c ..\tree\rdcu_tr_reg.c ..\tree\rdcu_tr_core.c ..\installer\rdcu_inst_core.c ..\wdm\rdcu_mark_core.c" },
    @{ Name = "test_trred"; Src = "test_trred.c ..\tree\rdcu_tr_red.c ..\tree\rdcu_tr_core.c ..\installer\rdcu_inst_core.c ..\wdm\rdcu_mark_core.c" },
    @{ Name = "test_trdiag"; Src = "test_trdiag.c ..\tree\rdcu_tr_diag.c ..\tree\rdcu_tr_core.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_trrst"; Src = "test_trrst.c ..\tree\rdcu_tr_rst.c ..\tree\rdcu_tr_log.c ..\tree\rdcu_tr_pci.c ..\tree\rdcu_tr_core.c ..\include\cm\rdcu_cm_query.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_trlog"; Src = "test_trlog.c ..\tree\rdcu_tr_log.c ..\tree\rdcu_tr_core.c ..\include\cm\rdcu_cm_query.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_trlgx"; Src = "/I..\wdm test_trlgx.c ..\tree\rdcu_tr_lgx.c ..\tree\rdcu_tr_log.c ..\tree\rdcu_tr_core.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_trpci"; Src = "test_trpci.c ..\tree\rdcu_tr_pci.c ..\tree\rdcu_tr_core.c ..\include\cm\rdcu_cm_qpci.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_tracpi"; Src = "/I..\include test_tracpi.c ..\tree\rdcu_tr_acpi.c ..\tree\rdcu_tr_core.c ..\include\cm\rdcu_cm_qacpi.c ..\wdm\rdcu_acpi.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_trnet"; Src = "test_trnet.c ..\tree\rdcu_tr_net.c ..\tree\rdcu_tr_core.c ..\include\cm\rdcu_cm_qnet.c ..\installer\rdcu_inst_core.c ..\wdm\rdcu_mark_core.c" },
    @{ Name = "test_trnet_device"; Src = "test_trnet_device.c ..\tree\rdcu_tr_net.c ..\tree\rdcu_tr_core.c ..\include\cm\rdcu_cm_qnet.c ..\installer\rdcu_inst_core.c ..\wdm\rdcu_mark_core.c" },
    @{ Name = "test_ej9x"; Src = "test_ej9x.c ..\installer\rdcu_inst_ej9x.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_mark"; Src = "/Ifakewin test_mark.c ..\wdm\rdcu_mark_core.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_silent"; Src = "/I..\include test_silent.c ..\wdm\rdcu_silent.c" },
    @{ Name = "test_silreg"; Src = "/I..\include test_silreg.c ..\wdm\rdcu_silent.c" },
    @{ Name = "test_mwkey"; Src = "test_mwkey.c" },
    @{ Name = "test_silname"; Src = "test_silname.c" },
    @{ Name = "test_x98"; Src = "test_x98.c ..\installer\rdcu_inst_x98.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_x98_inst"; Src = "test_x98_inst.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_unj"; Src = "test_unj.c unjw_adapter_cases.c ..\installer\rdcu_inst_unj.c ..\installer\rdcu_inst_jrn.c"; WindowsHeaders = $true },
    @{ Name = "test_jrn"; Src = "test_jrn.c ..\installer\rdcu_inst_jrn.c" },
    @{ Name = "test_bdk"; Src = "test_bdk.c ..\installer\rdcu_inst_bdk.c" },
    # The staged upgrade routes also drive the wizard with a synthetic 98 SE read.
    @{ Name = "test_upg"; Optimize = $true; Src = "test_upg.c ..\installer\rdcu_inst_stk.c ..\installer\rdcu_inst_upg.c ..\installer\rdcu_inst_jrn.c ..\installer\rdcu_inst_x98.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_upgset"; Src = "test_upgset.c ..\installer\rdcu_inst_core.c" },
    # Exercise the MSVC 6 optimizer used by the shipping finish program.
    @{ Name = "test_left"; Optimize = $true; Src = "test_left.c ..\installer\rdcu_inst_left.c ..\installer\rdcu_inst_x98.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_wwdm"; Src = "test_wwdm.c ..\installer\rdcu_inst_wwdm.c" },
    @{ Name = "test_w95"; Src = "test_w95.c ..\installer\rdcu_inst_w95.c ..\installer\rdcu_inst_stk.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_w95pci"; Src = "test_w95pci.c ..\installer\rdcu_inst_w95.c ..\installer\rdcu_inst_stk.c ..\installer\rdcu_inst_core.c ..\installer\di\rdcu_di_core.c" },
    @{ Name = "test_ntinst"; Src = "test_ntinst.c ..\installer\rdcu_inst_nt.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_rt31"; Src = "test_rt31.c ..\installer\rdcu_rt31.c" },
    @{ Name = "test_setup"; Src = "..\installer\rdcu_setup.c"; WindowsHeaders = $true },
    @{ Name = "test_setup_noboot"; Src = "/DRDCU_SCOPE_NOBOOT ..\installer\rdcu_setup.c"; WindowsHeaders = $true },
    @{ Name = "test_setup_98up"; Src = "/DRDCU_SCOPE_98UP ..\installer\rdcu_setup.c"; WindowsHeaders = $true },
    @{ Name = "test_wiz31"; Src = "test_wiz31.c ..\installer\rdcu_wiz31.c"; WindowsHeaders = $true },
    @{ Name = "test_infours"; Src = "test_infours.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_board"; Src = "/DCM_OSCP_RELEASE test_board.c ..\installer\rdcu_inst_board.c ..\installer\rdcu_inst_core.c ..\include\cm\cm_oscp.c ..\include\cm\cm_oscs.c" },
    @{ Name = "test_help"; Src = "test_help.c ..\installer\rdcu_inst_help.c" },
    @{ Name = "test_help_98up"; Src = "/DRDCU_SCOPE_98UP test_help.c ..\installer\rdcu_inst_help.c" },
    @{ Name = "test_help_noboot"; Src = "/DRDCU_SCOPE_NOBOOT test_help.c ..\installer\rdcu_inst_help.c" },
    @{ Name = "test_trset"; Src = "test_trset.c ..\tree\rdcu_tr_set.c ..\tree\rdcu_tr_core.c ..\installer\rdcu_inst_core.c ..\wdm\rdcu_mark_core.c ..\include\xhci_psw.c ..\include\cm\rdcu_cm_query.c" },
    @{ Name = "test_trset_registry"; Src = "test_trset_registry.c ..\tree\rdcu_tr_core.c ..\tree\rdcu_tr_set.c ..\tree\rdcu_tr_red.c ..\tree\rdcu_tr_log.c ..\tree\rdcu_tr_lgx.c ..\tree\rdcu_tr_pci.c ..\tree\rdcu_tr_net.c ..\tree\rdcu_tr_netw.c ..\tree\rdcu_tr_diag.c ..\tree\rdcu_tr_acpi.c ..\tree\rdcu_tr_pop.c ..\tree\rdcu_tr_popw.c ..\tree\rdcu_tr_snap.c ..\tree\rdcu_tr_cms.c ..\tree\rdcu_tr_cmsw.c ..\tree\rdcu_tr_ctx.c ..\tree\rdcu_tr_reg.c ..\tree\rdcu_tr_regw.c ..\tree\rdcu_tr_rst.c ..\tree\rdcu_tr_wcm.c ..\tree\rdcu_tr_wcmw.c ..\installer\rdcu_inst_core.c ..\installer\rdcu_inst_silent.c ..\installer\rdcu_inst_ej9x.c ..\installer\rdcu_inst_safe.c ..\installer\rdcu_inst_safew.c ..\installer\rdcu_inst_trkey.c ..\installer\rdcu_inst_trkeyw.c ..\wdm\rdcu_mark_core.c ..\include\xhci_psw.c ..\tree\rdcu_tr_pswt.c ..\include\xhci_pirq.c"; WindowsHeaders = $true; Optimize = $true },
    @{ Name = "test_names"; Src = "test_names.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_nusb"; Src = "test_nusb.c ..\installer\rdcu_inst_nusb.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_ehcistage"; Src = "test_ehcistage.c" },
    @{ Name = "test_pfwkey"; Src = "test_pfwkey.c"; WindowsHeaders = $true },
    @{ Name = "test_coregate"; Src = "/I..\ehciinc /I..\include /I..\coreinc /I..\corecom test_coregate.c ..\corecom\rdcuhcwin.c ..\ehci\rdcu_ehci_pure.c ..\include\xhci_func.c ..\include\xhci_xport.c" },
    @{ Name = "test_vmdline"; Src = "test_vmdline.c ..\installer\rdcu_inst_jrn.c ..\installer\rdcu_inst_core.c"; WindowsHeaders = $true },
    @{ Name = "test_ehciiso"; Src = "/I..\coreinc test_ehciiso.c" },
    @{ Name = "test_xhci_reset"; Src = "/I..\coreinc test_xhci_reset.c" },
    @{ Name = "test_ehcipci"; Src = "/I..\ehciinc test_ehcipci.c" },
    @{ Name = "test_stk"; Src = "test_stk.c ..\installer\rdcu_inst_stk.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_wizcomponents"; Src = "test_wizcomponents.c ..\installer\rdcu_inst_core.c ..\installer\rdcu_inst_stk.c ..\installer\rdcu_wiz_lay.c"; WindowsHeaders = $true
       Resource = @("test_wizcomponents.rc", "wizcomponents_dialog.rc", "..\installer\rdcuwiz_res.h") },
    @{ Name = "test_wizchoices"; Src = "test_wizchoices.c ..\installer\rdcu_inst_cls.c ..\installer\rdcu_inst_stk.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_fnj"; Src = "/Ifakewin test_fnj.c" },
    @{ Name = "test_fnplan"; Src = "test_fnplan.c ..\installer\rdcu_inst_cls.c ..\installer\rdcu_inst_stk.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_cls"; Src = "test_cls.c ..\installer\rdcu_inst_cls.c ..\installer\rdcu_inst_stk.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_ext_eng"; Src = "test_ext_eng.c ..\installer\rdcu_inst_wwdm.c ..\installer\rdcu_inst_upg.c ..\installer\rdcu_inst_x98.c ..\installer\rdcu_inst_parts.c ..\installer\rdcu_inst_cls.c ..\installer\rdcu_inst_ext.c ..\installer\rdcu_inst_nusb.c ..\installer\rdcu_inst_stk.c ..\installer\rdcu_inst_una.c ..\installer\rdcu_inst_core.c ..\installer\rdcu_inst_jrn.c ..\installer\rdcu_inst_vid.c ..\installer\rdcu_inst_pdr.c" },
    @{ Name = "test_ext_cut"; Src = "test_ext_cut.c ..\installer\rdcu_inst_cls.c ..\installer\rdcu_inst_stk.c ..\installer\rdcu_inst_core.c"; WindowsHeaders = $true },
    @{ Name = "test_ext_ntw"; Src = "test_ext_ntw.c ..\installer\rdcu_inst_ext.c ..\installer\rdcu_inst_nt.c ..\installer\rdcu_inst_stk.c ..\installer\rdcu_inst_wwdm.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_ext_w95w"; Src = "test_ext_w95w.c ..\installer\rdcu_inst_wwdm.c ..\installer\rdcu_inst_ext.c ..\installer\rdcu_inst_nt.c ..\installer\rdcu_inst_w95.c ..\installer\rdcu_inst_stk.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_vid"; Src = "test_vid.c ..\installer\rdcu_inst_vid.c" },
    @{ Name = "test_pdr"; Src = "/I..\installer test_pdr.c ..\installer\rdcu_inst_pdr.c" },
    @{ Name = "test_parts"; Src = "test_parts.c ..\installer\rdcu_inst_parts.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_safe"; Src = "test_safe.c ..\installer\rdcu_inst_safe.c" },
    @{ Name = "test_una"; Src = "test_una.c ..\installer\rdcu_inst_una.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_trkey"; Src = "test_trkey.c ..\installer\rdcu_inst_trkey.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_urbx"; Src = "test_urbx.c ..\include\xhci_pipe.c" },
    @{ Name = "test_isofill"; Src = "/I..\coreinc test_isofill.c ..\include\xhci_pipe.c ..\wdm\rdcu_wsvc_pure.c" },
    @{ Name = "test_perf"; Src = "test_perf.c" },
    @{ Name = "test_hcdperf"; Src = "/I..\include test_hcdperf.c" },
    @{ Name = "test_snap"; Src = "/I..\include test_snap.c ..\include\xhci_snap.c" },
    @{ Name = "test_ledger"; Src = "/I..\include test_ledger.c ..\include\xhci_stage.c" },
    @{ Name = "test_plat"; Src = "/DRDCU_PLAT_HOST /I..\wdm test_plat.c ..\wdm\rdcuplat.c"; Amd64 = $true },
    @{ Name = "test_platp"; Src = "/DRDCU_PLAT_HOST /I..\wdm test_platp.c ..\wdm\rdcuplat.c"; Amd64 = $true },
    @{ Name = "test_platctl"; Src = "test_platctl.c" },
    @{ Name = "test_map"; Src = "/I..\wdm test_map.c"; Amd64 = $true },
    @{ Name = "test_hcdmap"; Src = "/I..\include test_hcdmap.c ..\wdm\rdcu_wsvc_pure.c" },
    @{ Name = "test_hcddrain"; Src = "/I..\coreinc /I..\include test_hcddrain.c" },
    @{ Name = "test_platxhci"; Src = "test_platxhci.c" },
    @{ Name = "test_hlpr"; Src = "test_hlpr.c" },
    @{ Name = "test_xhci_imod"; Src = "test_xhci_imod.c" },
    @{ Name = "test_xhci_keepbot"; Src = "/I..\coreinc /I..\corebot test_xhci_keepbot.c ..\corebot\xhci_bot.c" },
    @{ Name = "test_xhci_suspbridge"; Src = "/I. /I..\include test_xhci_suspbridge.c ..\include\xhci_susp.c ..\include\xhci_func.c"; Amd64 = $true },
    @{ Name = "test_xhci_start"; Src = "/I..\wdm /I..\coreinc /I..\include /I..\tree test_xhci_start.c ..\wdm\rdcu_s5hb.c ..\tree\rdcu_tr_lgx.c ..\tree\rdcu_tr_log.c ..\tree\rdcu_tr_core.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_xhci_start_qemu"; Src = "/DXHCI_FLAVOUR_QEMU /I..\wdm /I..\coreinc /I..\include /I..\tree test_xhci_start.c ..\wdm\rdcu_s5hb.c ..\tree\rdcu_tr_lgx.c ..\tree\rdcu_tr_log.c ..\tree\rdcu_tr_core.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_xhci_work"; Src = "/DTEST_BOUNCE_LIFECYCLE /I. /I..\wdm /I..\coreinc /I..\include test_xhci_work.c ..\wdm\rdcu_wsvc_pure.c"; Amd64 = $true },
    @{ Name = "test_xhci_work_free"; Src = "/DXHCI_WORK_FREE /DTEST_BOUNCE_LIFECYCLE /I. /I..\wdm /I..\coreinc /I..\include test_xhci_work.c ..\wdm\rdcu_wsvc_pure.c"; Amd64Only = $true },
    @{ Name = "test_xhci_fdo_work"; Src = "/I. /I..\coreinc test_xhci_fdo_work.c"; Amd64 = $true },
    @{ Name = "test_csvc"; Src = "/DRDCU_CSVC_HOST /I. /I..\coreinc test_csvc.c ..\wdm\rdcu_hcd_csvc.c"; Amd64 = $true },
    @{ Name = "test_hcd_clientstate"; Src = "/DRDCU_CLIENTSTATE_HOST /I. /I..\coreinc test_hcd_clientstate.c ..\wdm\rdcu_hcd_enum.c"; Amd64 = $true },
    @{ Name = "test_pfw"; Src = "test_pfw.c ..\pfw\rdcu_pfw_scan.c ..\pfw\rdcu_pfw_line.c ..\pfw\rdcu_pfw_dec.c ..\pfw\rdcu_pfw_ids.c ..\pfw\rdcu_pfw_ntdec.c" },
    @{ Name = "test_cm_dma_close"; Src = "/I..\include\cm test_cm_dma_close.c ..\include\cm\rdcu_cm_dmap.c"; Amd64 = $true },
    @{ Name = "test_nc_mbox"; Src = "/I..\include test_nc_mbox.c" },
    @{ Name = "test_cm_ext_size"; Src = "/DXHCI_FLAVOUR_RELEASE /I..\include\cm test_cm_ext_size.c"; KernelHeaders = $true; WindowsHeaders = $true; Amd64 = $true },
    @{ Name = "test_cm_ext_size_qemu"; Src = "/DXHCI_FLAVOUR_QEMU /DDBG=1 /I..\include\cm test_cm_ext_size.c"; KernelHeaders = $true; WindowsHeaders = $true; Amd64 = $true },
    @{ Name = "test_cm_pdo_lifetime"; Src = "/I..\include test_cm_pdo_lifetime.c"; Amd64 = $true },
    @{ Name = "test_cm_kept_work"; Src = "/DXHCI_FLAVOUR_QEMU test_cm_kept_work.c ..\include\cm\cm_ports.c"; Amd64 = $true },
    @{ Name = "test_net_upq"; Src = "/DNDIS50_MINIPORT /DXHCI_FLAVOUR_RELEASE /I..\include test_net_upq.c ..\wdm\net\rdcu_net_upq.c" },
    @{ Name = "test_net_upq_qemu"; Src = "/DNDIS50_MINIPORT /DXHCI_FLAVOUR_QEMU /I..\include test_net_upq.c ..\wdm\net\rdcu_net_upq.c" },
    @{ Name = "test_n3w95"; Src = "/UXHCI_HOST_TEST /DRDCU95_HOST_TEST /I..\include /Inative test_n3w95.c ..\src\wdm\net\ndisn\rdcu_95_main.c ..\src\wdm\net\ndisn\rdcu_95_data.c ..\src\vxd\pfw\rdcu_pfw_mbox.c" },
    @{ Name = "test_n3lk95"; Src = "/UXHCI_HOST_TEST /DRDCU95_HOST_TEST /I..\include /Inative test_n3lk95.c ..\src\wdm\net\ndisn\rdcu_nc_lookup_95.c ..\src\vxd\pfw\rdcu_pfw_mbox.c" },
    @{ Name = "test_n3mbox"; Src = "/UXHCI_HOST_TEST /DRDCU95_HOST_TEST /I..\include /Inative test_n3mbox.c ..\src\vxd\pfw\rdcu_pfw_mbox.c ..\src\vxd\pfw\rdcu_pfw_data.c ..\src\vxd\pfw\rdcu_pfw.c ..\src\vxd\pfw\rdcu_pfw_scan.c ..\src\vxd\pfw\rdcu_pfw_line.c ..\src\vxd\pfw\rdcu_pfw_dec.c ..\src\vxd\pfw\rdcu_pfw_ids.c" },
    @{ Name = "test_n3mbx95"; Src = "/UXHCI_HOST_TEST /DRDCU95_HOST_TEST /I..\include /Inative test_n3mbx95.c ..\src\wdm\net\ndisn\rdcu_nc_lookup_95.c ..\src\vxd\pfw\rdcu_pfw_mbox.c" },
    @{ Name = "test_n5fe"; Src = "/Inative test_n5fe.c" },
    @{ Name = "test_n5_vmm"; WindowsHeaders = $true; Optimize = $true; Src = "/Oy- /Inative test_n5_vmm.c" },
    @{ Name = "test_n5_open"; Src = "/DXHCI_FLAVOUR_RELEASE /DNDIS50_MINIPORT /UXHCI_HOST_TEST /I.\fakentddk /I..\include test_n5_open.c ..\wdm\net\rdcu_net_upq.c ..\include\cm\net_frame.c" },
    @{ Name = "test_n5_open_qemu"; Src = "/DXHCI_FLAVOUR_QEMU /DNDIS50_MINIPORT /UXHCI_HOST_TEST /I.\fakentddk /I..\include test_n5_open.c ..\wdm\net\rdcu_net_upq.c ..\include\cm\net_frame.c" },
    @{ Name = "test_n5_fepnp"; Src = "/DXHCI_FLAVOUR_RELEASE /DNDIS50_MINIPORT /UXHCI_HOST_TEST /I.\fakentddk /I..\include test_n5_fepnp.c" },
    @{ Name = "test_cmif"; Src = "/UXHCI_HOST_TEST /DNDIS50_MINIPORT /DXHCI_FLAVOUR_RELEASE /I.\fakentddk /I..\include test_cmif.c ..\wdm\net\rdcu_net_cmif.c" },
    @{ Name = "test_cmif_qemu"; Src = "/UXHCI_HOST_TEST /DNDIS50_MINIPORT /DXHCI_FLAVOUR_QEMU /I.\fakentddk /I..\include test_cmif.c ..\wdm\net\rdcu_net_cmif.c" },
    @{ Name = "test_n31mac"; Src = "/I..\include /I..\include\cm /I..\wdm /I..\wdm\net\ndisn test_n31mac.c ..\wdm\net\ndisn\rdcu_31_image.c" },
    @{ Name = "test_n31mac_qemu"; Src = "/DXHCI_FLAVOUR_QEMU /I..\include /I..\include\cm /I..\wdm /I..\wdm\net\ndisn test_n31mac.c ..\wdm\net\ndisn\rdcu_31_image.c" },
    @{ Name = "test_rdcu_nt_edge"; Src = "/I..\include /I..\include\cm /I..\wdm\net\ndisn test_rdcu_nt_edge.c ..\wdm\net\ndisn\rdcu_nc.c ..\wdm\net\ndisn\rdcu_nc_oid.c ..\include\cm\net_frame.c" },
    @{ Name = "test_rdcu_nt_edge_qemu"; Src = "/DXHCI_FLAVOUR_QEMU /I..\include /I..\include\cm /I..\wdm\net\ndisn test_rdcu_nt_edge.c ..\wdm\net\ndisn\rdcu_nc.c ..\wdm\net\ndisn\rdcu_nc_oid.c ..\include\cm\net_frame.c" },
    @{ Name = "test_rdcu_nc_lookup_nt"; Src = "/UXHCI_HOST_TEST /I.\fakentddk /I..\include /I..\wdm\net\ndisn test_rdcu_nc_lookup_nt.c ..\wdm\net\ndisn\rdcu_nc_lookup_nt.c" },
    @{ Name = "test_rdcu_nc_lookup_nt_mini"; Src = "/DNDIS30_MINIPORT=1 /UXHCI_HOST_TEST /I.\fakentddk /I..\include /I..\wdm\net\ndisn test_rdcu_nc_lookup_nt.c ..\wdm\net\ndisn\rdcu_nc_lookup_nt.c" },
    @{ Name = "test_nc_core"; Src = "/I..\include /I..\include\cm /I..\wdm\net\ndisn test_nc_core.c ..\wdm\net\ndisn\rdcu_nc.c ..\wdm\net\ndisn\rdcu_nc_oid.c ..\include\cm\net_frame.c" },
    @{ Name = "test_door_desc"; Src = "/I..\include /I..\coreinc /I..\corecom test_door_desc.c"; Amd64 = $true },
    @{ Name = "test_ehci"; Src = "/I..\ehciinc /I..\include /I..\coreinc /I..\corecom ..\corecom\rdcuclock.c ..\corecom\rdcuhcwin.c test_ehci.c ..\ehci\rdcu_ehci_pure.c ..\include\xhci_func.c ..\include\xhci_xport.c"; Amd64 = $true },
    @{ Name = "test_msg4"; Src = "/I..\include test_msg4.c ..\wdm\rdcu_msg4.c ..\include\xhci_msg4.c ..\include\xhci_poll.c" },
    @{ Name = "test_injgate"; Src = "test_injgate.c"; Amd64 = $true },
    @{ Name = "test_m4gate"; Src = "/I..\include test_m4gate.c ..\wdm\rdcu_m4gate.c" },
    @{ Name = "test_s5hb"; Src = "/I..\include test_s5hb.c ..\wdm\rdcu_s5hb.c" },
    @{ Name = "test_s5dev"; Src = "/I..\ehciinc /I..\include /I..\coreinc /I..\corecom ..\corecom\rdcuhcwin.c test_s5dev.c ..\wdm\rdcu_s5hb.c ..\ehci\rdcu_ehci_pure.c ..\include\xhci_func.c ..\include\xhci_xport.c" },
    @{ Name = "test_coex"; Src = "test_coex.c ..\wdm\rdcu_coex.c" },
    @{ Name = "test_cm_hpp"; Src = "/I..\coreinc test_cm_hpp.c ..\include\cm\rdcu_cm_hpp.c"; Amd64 = $true },
    @{ Name = "test_inst_scope_full"; Src = "test_inst_scope.c ..\installer\rdcu_inst_core.c ..\installer\rdcu_inst_una.c ..\installer\di\rdcu_di_core.c"; WindowsHeaders = $true },
    @{ Name = "test_inst_scope"; Src = "/DRDCU_SCOPE_98UP test_inst_scope.c ..\installer\rdcu_inst_core.c ..\installer\rdcu_inst_una.c ..\installer\di\rdcu_di_core.c"; WindowsHeaders = $true },
    @{ Name = "test_inst_scope_noboot"; Src = "/DRDCU_SCOPE_NOBOOT test_inst_scope.c ..\installer\rdcu_inst_core.c ..\installer\rdcu_inst_una.c ..\installer\di\rdcu_di_core.c"; WindowsHeaders = $true },
    @{ Name = "test_btm"; Src = "test_btm.c ..\installer\rdcu_inst_btm.c ..\installer\rdcu_inst_core.c ..\bootconv\rdcubcp.c ..\bootconv\rdcubio.c ..\ntboot\rdcubtp.c"; WindowsHeaders = $true
       Resource = @("test_btm.rc", "..\installer\rdcu_inst_btm.h", "..\wdm\txtsetup.oem") },
    @{ Name = "test_btm_98up"; Src = "/DRDCU_SCOPE_98UP test_btm.c ..\installer\rdcu_inst_btm.c ..\installer\rdcu_inst_core.c ..\bootconv\rdcubcp.c ..\bootconv\rdcubio.c ..\ntboot\rdcubtp.c"; WindowsHeaders = $true
       Resource = @("test_btm.rc", "..\installer\rdcu_inst_btm.h", "..\wdm\txtsetup.oem") },
    @{ Name = "test_bootconv"; Src = "test_bootconv.c ..\bootconv\rdcubcp.c"; Amd64 = $true },
    @{ Name = "test_bootsource"; Src = "test_bootsource.c ..\bootconv\rdcubcp.c ..\ntboot\rdcubtp.c ..\bootconv\rdcubio.c"; Amd64 = $true },
    @{ Name = "test_bootsource_98up"; Src = "/DRDCU_SCOPE_98UP test_bootsource.c ..\bootconv\rdcubcp.c ..\ntboot\rdcubtp.c ..\bootconv\rdcubio.c"; Amd64 = $true },
    @{ Name = "test_bootflow"; Src = "test_bootflow.c ..\bootconv\rdcubcp.c ..\ntboot\rdcubtp.c"; WindowsHeaders = $true; Amd64 = $true },
    @{ Name = "test_bootlaunch"; Src = "/DRDCUB_FRONT_NT test_bootflow.c ..\bootconv\rdcubcp.c ..\ntboot\rdcubtp.c"; WindowsHeaders = $true },
    @{ Name = "test_boot9x"; Src = "/DRDCUB_FRONT_W9X /DRDCUB_BDK_READER test_bootflow.c ..\installer\rdcu_inst_bdk.c ..\installer\rdcu_inst_core.c ..\installer\rdcu_inst_nusb.c ..\bootconv\rdcubcp.c ..\ntboot\rdcubtp.c"; WindowsHeaders = $true },
    @{ Name = "test_bootwin"; Src = "test_bootwin.c ..\bootconv\rdcubcp.c ..\ntboot\rdcubtp.c"; WindowsHeaders = $true; Amd64 = $true },
    @{ Name = "test_bootrst"; Src = "test_bootrst.c ..\bootconv\rdcubcp.c ..\ntboot\rdcubtp.c ..\bootconv\rdcubio.c"; Amd64 = $true },
    @{ Name = "test_ntboot"; Src = "test_ntboot.c ..\ntboot\rdcubtp.c" },
    @{ Name = "test_ntkeys"; Src = "test_ntkeys.c ..\ntboot\rdcukeys.c ..\ntboot\rdcubtp.c ..\installer\rdcu_inst_nt.c ..\bootconv\rdcubio.c ..\bootconv\rdcubcp.c" },
    @{ Name = "test_ustor"; Src = "/I..\include test_ustor.c ..\wdm\rdcu_ustor.c" },
    @{ Name = "test_msi"; Src = "/I..\include test_msi.c ..\wdm\xhci_msi.c ..\wdm\xhci_hlpr.c" },
    @{ Name = "test_cm_oscp"; Src = "test_cm_oscp.c ..\include\cm\cm_oscp.c ..\include\cm\cm_oscs.c" },
    @{ Name = "test_cm_oscp_rel"; Src = "/DCM_OSCP_RELEASE test_cm_oscp.c ..\include\cm\cm_oscp.c ..\include\cm\cm_oscs.c" },
    @{ Name = "test_cm_nvlink"; Src = "/I..\coreinc test_cm_nvlink.c ..\include\cm\rdcu_cm_nvlink.c" },
    @{ Name = "test_cm_ports"; Src = "test_cm_ports.c ..\include\cm\cm_ports.c" },
    @{ Name = "test_cm_breq"; Src = "test_cm_breq.c ..\include\cm\rdcu_cm_breq.c"; Amd64 = $true },
    @{ Name = "test_cm_call"; Src = "test_cm_call.c ..\include\cm\rdcu_cm_call.c" },
    @{ Name = "test_cm_eject"; Src = "/I..\coreinc test_cm_eject.c ..\include\cm\rdcu_cm_eject.c ..\include\cm\rdcu_cm_nvlink.c" },
    @{ Name = "test_cm_irq"; Src = "test_cm_irq.c ..\include\cm\rdcu_cm_irq.c"; Amd64 = $true },
    @{ Name = "test_cm_iso"; Src = "test_cm_iso.c ..\include\cm\rdcu_cm_iso.c" },
    @{ Name = "test_cm_marks"; Src = "test_cm_marks.c ..\include\cm\rdcu_cm_marks.c ..\include\cm\cm_ports.c" },
    @{ Name = "test_cm_noirq"; Src = "test_cm_noirq.c ..\include\cm\rdcu_cm_noirq.c" },
    @{ Name = "test_cm_pwrr"; Src = "test_cm_pwrr.c ..\include\cm\rdcu_cm_pwrr.c" },
    @{ Name = "test_cm_smgap"; Src = "/I..\coreinc test_cm_smgap.c ..\include\cm\rdcu_cm_eject.c ..\include\cm\rdcu_cm_marks.c" },
    # xHCI98's suites of the connection manager's readers and formats (design record 0017,
    # section 11.2; task 9.14): the 9x tunnel id, the query device's answer and its
    # networking answer, and the state snapshot with the Tree's reader of it.
    @{ Name = "test_cm_tagid"; Src = "test_cm_tagid.c ..\include\cm\rdcu_cm_tagid.c" },
    @{ Name = "test_cm_query"; Src = "test_cm_query.c ..\include\cm\rdcu_cm_query.c ..\include\cm\cm_status.c" },
    @{ Name = "test_cm_qnet"; Src = "test_cm_qnet.c ..\include\cm\rdcu_cm_qnet.c" },
    @{ Name = "test_cm_snap"; Src = "test_cm_snap.c ..\include\cm\rdcu_cm_snap.c ..\include\cm\rdcu_cm_snapf.c ..\tree\rdcu_tr_cms.c ..\tree\rdcu_tr_core.c ..\installer\rdcu_inst_core.c ..\wdm\rdcu_mark_core.c" },
    @{ Name = "test_streams_map"; Src = "/I..\coreinc test_streams_map.c"; Amd64 = $true },
    @{ Name = "test_usbd"; Src = "/DRDCU_USBD_WITH_CORE test_usbd.c ..\usbd\rdcu_usbd.c ..\include\xhci_pipe.c"; Amd64 = $true },
    @{ Name = "test_wsvc"; Src = "/I..\wdm /I..\coreinc test_wsvc.c ..\wdm\rdcu_wsvc_pure.c"; Amd64 = $true },
    @{ Name = "test_cfgpure"; Src = "/I..\wdm /I..\include test_cfgpure.c ..\wdm\rdcu_hcd_cfgpure.c ..\include\xhci_pipe.c"; Amd64 = $true },
    @{ Name = "test_qry"; Src = "/I..\include test_qry.c ..\wdm\rdcu_qry.c" },
    @{ Name = "test_dname"; Src = "/I..\include test_dname.c ..\wdm\rdcu_dname.c" },
    @{ Name = "test_usbid"; Src = "/I..\include test_usbid.c ..\wdm\rdcu_usbid.c" },
    @{ Name = "test_usbdx"; Src = "/I..\include test_usbdx.c ..\wdm\rdcu_usbdx.c" },
    @{ Name = "test_lgx"; Src = "/DRDCU_ON_CONTRACT /I..\wdm /I..\include /I..\coreinc /I..\corecom test_lgx.c ..\wdm\rdcu_lgx.c ..\corecom\usblogx.c ..\corecom\usblogw.c" },
    @{ Name = "test_sext"; Src = "/I..\wdm /I..\include /I..\coreinc test_sext.c ..\wdm\rdcu_sext.c"; Amd64 = $true },
    @{ Name = "test_bootp"; Src = "/Ifakewin test_bootp.c ..\installer\rdcu_inst_bootp.c ..\installer\rdcu_inst_core.c" },
    @{ Name = "test_silentinst"; Src = "/Ifakewin test_silentinst.c ..\installer\rdcu_inst_silent.c ..\installer\rdcu_inst_core.c" }
)

if ($Suite -ne "") {
    $suiteNames = $suites.Name
    if (-not $CheckStage) { $suiteNames += "check_w95_net_inf" }
    foreach ($name in $selected) {
        if ($suiteNames -notcontains $name) { throw "Unknown host suite: $name" }
    }
    $suites = @($suites | Where-Object { $selected -contains $_.Name })
}

$stage = Join-Path $Root "out\tests\host"
$cache = Join-Path $Root "obj\testcache"
if ($CacheDir -ne "") {
    $CacheDir = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($CacheDir)
    $cache = Join-Path $CacheDir "testcache"
    $stage = Join-Path $CacheDir "stage"
}
if ($CheckStage) {
    if ($StageDir -eq "") { Write-Err "-CheckStage needs -StageDir, a scratch folder: it is emptied"; exit 2 }
    if ((Test-Path -LiteralPath $StageDir) -and @(Get-ChildItem -LiteralPath $StageDir -Force).Count -gt 0) { Write-Err "-StageDir $StageDir is not empty: it is emptied, so it must be new or empty"; exit 2 }
    $stage = $StageDir
}
Start-ReleaseGateTests
try { New-ProgramStage $Root $stage $CoreDir } catch { Stop-ReleaseGateTests; Write-Err "$_"; exit 1 }
$testDir = Join-Path $stage "test"
[void](New-Item -ItemType Directory -Path $testDir -Force)
# Compile the route bodies as they stand, with synthetic Windows inputs.
& $python (Join-Path $Root "tests\host\stage_ext_routes.py") $Root $testDir $ClassDir
if ($LASTEXITCODE -ne 0) { throw "installer route staging failed" }
& $python (Join-Path $Root "tests\host\stage_tree_settings.py") $Root $testDir $ClassDir
if ($LASTEXITCODE -ne 0) { throw "a setting the USB Tree's table is held to could not be read" }
& python (Join-Path $Root "tests\host\stage_ehci_routes.py") $Root $testDir $CoreDir
if ($LASTEXITCODE -ne 0) { throw "EHCI and wizard upgrade route staging failed" }
& $python -B (Join-Path $Root "tests\host\stage_s5dev.py") $Root $testDir
if ($LASTEXITCODE -ne 0) { throw "shutdown device request staging failed" }
if ($suites.Name -contains "test_xhci_start" -or $suites.Name -contains "test_xhci_start_qemu") {
    & $python -B (Join-Path $Root "tests\host\run-xhci-start.py") --stage-only --work $testDir
    if ($LASTEXITCODE -ne 0) { throw "xHCI start route staging failed" }
}

# The EHCI PDO fixture uses the same contract as the EHCI driver.
$ehciPin = @(Get-Content -LiteralPath (Join-Path $Root "src\wdm\ehci\core.commit") |
    Where-Object { $_ -match '^[0-9a-f]{40}$' })
if ($ehciPin.Count -ne 1) { throw "Invalid EHCI core pin" }
$ehciInc = Join-Path $stage "ehciinc"
[void](New-Item -ItemType Directory -Path $ehciInc -Force)
foreach ($path in @("src/include/rdcuhost.h", "src/common/rdcuhcwin.h")) {
    $ehciHeader = & git -C $CoreDir show "$($ehciPin[0]):$path"
    if ($LASTEXITCODE -ne 0) { throw "Missing local EHCI header $path at $($ehciPin[0])" }
    $ehciHeader | Set-Content -LiteralPath (Join-Path $ehciInc (Split-Path $path -Leaf)) -Encoding ASCII
}

# rdc-usb-core's streams meanings and the contract header they include, from
# the core's checkout; a header missing there fails the suite that includes
# it, by name.
$coreInc = Join-Path $stage "coreinc"
[void](New-Item -ItemType Directory -Path $coreInc -Force)
foreach ($h in @("rdcuhost.h", "rdcuxhc.h", "rdcustream.h", "rdcutypes.h", "rdcucore.h")) {
    $p = Join-Path $CoreDir "src\include\$h"
    if (Test-Path -LiteralPath $p -PathType Leaf) { Copy-Item -LiteralPath $p -Destination $coreInc }
}
# rdc-usb-core's log export and its pure helpers, which test_lgx links
# around the door's pure half (design record 0064, section 6), as corecom,
# and that half beside the bus driver's in wdm; a file missing fails the
# suite by name.
$coreCom = Join-Path $stage "corecom"
[void](New-Item -ItemType Directory -Path $coreCom -Force)
foreach ($c in @("usblogx.c", "usblogx.h", "usblogw.c", "usblogw.h", "rdcuclock.c", "rdcuclock.h", "rdcuhcwin.c", "rdcuhcwin.h")) {
    $p = Join-Path $CoreDir "src\common\$c"
    if (Test-Path -LiteralPath $p -PathType Leaf) { Copy-Item -LiteralPath $p -Destination $coreCom }
}
foreach ($m in @("rdcu_lgx.c", "rdcu_lgx.h")) {
    Copy-Item -LiteralPath (Join-Path $Root "src\wdm\$m") -Destination (Join-Path $stage "wdm")
}
# The streams extension's pure half, which test_sext links (design record
# 0011, section 9), staged in wdm.
foreach ($m in @("rdcu_sext.c", "rdcu_sext.h")) {
    Copy-Item -LiteralPath (Join-Path $Root "src\wdm\$m") -Destination (Join-Path $stage "wdm")
}
# The connection manager's answer builders, which test_trrst, test_trlog,
# test_trpci, test_tracpi, test_trnet and test_trnet_device link
# (src\tree\README.md, "Host tests"): src\wdm\cm and the core's src\usb4,
# whose headers they include, staged as include\cm beside the tier B files
# New-ProgramStage put there, the layout scripts\build-wdm.ps1 gives
# rdcucm.sys (their "..\" is include, the core's and src\include's files),
# with the core's rdcutypes.h, which tiers A and P include by bare name; a
# name found twice a stop, but for the core's cm_oscs.c and cm_oscs.h,
# which New-ProgramStage stages there itself. And the bus driver's firmware tables builder,
# src\wdm\rdcu_acpi.c, which test_tracpi links, staged in wdm, and its
# contract services, src\wdm\rdcu_hcd_csvc.c, which test_csvc links, and
# DriverEntry's call of the platform answer, src\wdm\rdcuplatp.h, which
# test_platp includes (design record 0025, section 9.2), and the register
# window's mapping, src\wdm\rdcumap.h, which test_map, test_xhci_start and
# test_trlgx include (design record 0271, section 3.1).
$cmTo = Join-Path $stage "include\cm"
$cmSeen = @{}
foreach ($f in @(Get-ChildItem -LiteralPath $cmTo -File)) { $cmSeen[$f.Name.ToLowerInvariant()] = "src\wdm\cm" }
$cmFrom = @(
    @{ Dir = Join-Path $CoreDir "src\usb4"; Skip = @("cm_oscs.c", "cm_oscs.h") },
    @{ Dir = Join-Path $Root "src\wdm\cm"; Skip = @("cm_oscp.c", "cm_oscp.h", "cm_ports.c", "cm_ports.h") }
)
foreach ($d in $cmFrom) {
    if (-not (Test-Path -LiteralPath $d.Dir -PathType Container)) { Write-Err "no $($d.Dir) to stage as include\cm"; exit 1 }
    foreach ($f in @(Get-ChildItem -LiteralPath $d.Dir -File | Where-Object { $_.Extension -in @(".c", ".h") })) {
        $k = $f.Name.ToLowerInvariant()
        if ($d.Skip -contains $k) { continue }
        if ($cmSeen.ContainsKey($k)) { Write-Err "$($f.Name) is in both $($cmSeen[$k]) and $($d.Dir)"; exit 1 }
        Copy-Item -LiteralPath $f.FullName -Destination $cmTo
        $cmSeen[$k] = $d.Dir
    }
}
Copy-Item -LiteralPath (Join-Path $stage "include\rdcutypes.h") -Destination $cmTo
# The extension-size suite includes the driver's full header with the kits' types.
foreach ($m in @("rdcuplat.h", "rdcu_cmnet.h")) {
    Copy-Item -LiteralPath (Join-Path $Root "src\wdm\$m") -Destination (Join-Path $stage "include")
}
foreach ($m in @("rdcu_acpi.c", "rdcu_acpib.h", "rdcu_hcd_csvc.c", "rdcu_hcd_enum.c", "rdcu_hcd_injgate.h", "rdcuplatp.h", "rdcumap.h", "rdcu_wsvc_pure.c", "rdcu_wsvc_pure.h", "rdcu_hcd_cfgpure.c", "rdcu_hcd_cfgpure.h")) {
    Copy-Item -LiteralPath (Join-Path $Root "src\wdm\$m") -Destination (Join-Path $stage "wdm")
}
# The query answer builder's, the controller name bitmap's and Windows 8's
# client contract's pure halves, which test_qry, test_dname and test_usbdx
# link (src\wdm\rdcu_qry.c, rdcu_dname.c and rdcu_usbdx.c): their rdcu_qry.h
# and the core's xhci_types.h are on the suites' /I..\include.
foreach ($m in @("rdcu_qry.c", "rdcu_qryb.h", "rdcu_dname.c", "rdcu_dname.h", "rdcu_usbdx.c", "rdcu_usbdx.h", "rdcu_usbid.c", "rdcu_usbid.h")) {
    Copy-Item -LiteralPath (Join-Path $Root "src\wdm\$m") -Destination (Join-Path $stage "wdm")
}
# The sources test_mwkey reads for the name of the machine-wide key, as they stand:
# the bus driver's and the EHCI driver's (the connection manager's is staged above);
# test_platctl reads the bus driver and NDIS 5 selectors as they stand
# (design record 0025, section 9.3, and issue 0023).
foreach ($m in @("rdcu_hcd_ctl.c", "rdcu_hcd_urb.c", "net\ndis5\rdcu_n5_main.c", "net\ndis5\rdcu_n5_cm.c", "net\ndis5\rdcu_n5_data.c")) {
    Copy-Item -LiteralPath (Join-Path $Root "src\wdm\$m") -Destination (Join-Path $stage "wdm")
}
# test_isofill reads the transfer fill's packet lengths (core record 0063,
# question 1374). test_hcdperf reads the transfer gates and URB layout.
foreach ($m in @("rdcu_hcd_io.c", "rdcu_hcd.h", "rdcu_hcdmap.h")) {
    Copy-Item -LiteralPath (Join-Path $Root "src\wdm\$m") -Destination (Join-Path $stage "wdm")
}
# The bus driver's other files that test_platxhci reads for their uses of
# the kernel, and its DriverEntry for the refusal (design record 0025,
# section 9.4), and the NT 3.1 to 4.0 fact of the NT 6 gates (issue 0088);
# rdcu_hcd_io.c is staged above.
foreach ($m in @("rdcu_hcd_door.c", "rdcu_hcd_entry.c", "rdcu_hcd_hubfdo.c", "rdcu_hcd_inj.c", "rdcu_hcd_msi86.c", "rdcu_hcd_msg4.c", "rdcu_hcd_pdo.c", "rdcu_hcd_pool.c", "rdcu_hcd_stage.c", "rdcu_hcd_susp.c", "rdcu_hcd_tmr.c")) {
    Copy-Item -LiteralPath (Join-Path $Root "src\wdm\$m") -Destination (Join-Path $stage "wdm")
}
Copy-Item -LiteralPath (Join-Path $Root "src\wdm\ehci\rdcu_ehci_os.c") -Destination (Join-Path $stage "wdm")
# The EHCI driver's door, DriverEntry and device layer, which test_ehci
# reads for the system the door is given (design record 0020) and for the
# kernel taken from the platform answer (design record 0025, section 9.3);
# a file missing fails that suite by name.
foreach ($m in @("rdcu_ehci_door.c", "rdcu_ehci_pnp.c", "usbdi.c")) {
    $p = Join-Path $Root "src\wdm\ehci\$m"
    if (Test-Path -LiteralPath $p -PathType Leaf) { Copy-Item -LiteralPath $p -Destination (Join-Path $stage "ehci") }
}
# The x86 helper's entry, which test_hlpr reads for its kernel, by fact
# (design record 0025, section 9, stage 6); a file missing fails that suite
# by name.
$hlprStage = Join-Path $stage "hlpr"
[void](New-Item -ItemType Directory -Path $hlprStage -Force)
Copy-Item -LiteralPath (Join-Path $Root "src\wdm\hlpr\rdcu_hlpr_entry.c") -Destination $hlprStage
# Stage the older systems' INFs (nt3-4) for test_ntinst and the three networking
# INFs for test_trnet_device. A missing file fails the suite by name.
$wwStage = Join-Path $stage "nt3-4"
[void](New-Item -ItemType Directory -Path $wwStage -Force)
foreach ($p in @("rdcuxhcw.inf", "ehci\rdcuehcw.inf", "cm\rdcucmw.inf",
                 "net\rdcunet.inf", "net\rdcunet-amd64.inf", "class\rdcuhdu.inf", "class\rdcumscw.inf", "class\rdcuprnw.inf", "class\rdcuserw.inf",
                 "class\rdcuauwn.inf", "class\rdcumdwn.inf")) {
    $from = Join-Path $Root "src\wdm\$p"
    if (Test-Path -LiteralPath $from -PathType Leaf) { Copy-Item -LiteralPath $from -Destination $wwStage }
}
$from = Join-Path $Root "src\wdm\cm\rdcucmf.inf"
if (Test-Path -LiteralPath $from -PathType Leaf) {
    Copy-Item -LiteralPath $from -Destination (Join-Path $wwStage "rdcucmf.inx")
}
# The INFs test_silname holds the silent-install script name test to.
foreach ($inf in @("rdcuxhci.inf", "rdcuxhci-amd64.inf")) {
    Copy-Item -LiteralPath (Join-Path $Root "src\wdm\$inf") -Destination (Join-Path $stage "wdm")
}
Copy-Item -LiteralPath (Join-Path $Root "src\wdm\txtsetup.oem") -Destination (Join-Path $stage "wdm")
# Use the same INF and OEM transformations as BOOT packaging.
$makeBootRecipes = @'
import runpy
import sys
from pathlib import Path
root, dest = map(Path, sys.argv[1:])
boot = runpy.run_path(str(root / 'scripts/boot-package.py'))
wdm = root / 'src/wdm'
inf = (wdm / 'rdcuxhci-amd64.inf').read_text(encoding='ascii')
boot['write_text'](dest / 'rdcuxhci-amd64.inf', boot['inf_catalog'](inf, add=True))
boot['write_text'](dest / 'txtsetup-amd64.oem', boot['make_oem'](wdm / 'txtsetup-amd64.oem', 'X64'))
'@
& $python -B -c $makeBootRecipes $Root $testDir
if ($LASTEXITCODE -ne 0) { throw "amd64 boot recipe staging failed" }
# The Own adapter uses the class headers from the same input as its build.
$msbvStage = Join-Path $stage "msbv\adapt"
[void](New-Item -ItemType Directory -Path $msbvStage -Force)
if ($suites.Name -contains "test_ehci") {
    Copy-Item -LiteralPath (Join-Path $Root 'src\vxd\msbv\rdcumsbo.c') -Destination (Split-Path $msbvStage)
}
foreach ($file in @("rdcuclad.c", "rdcuclac.h")) {
    Copy-Item -LiteralPath (Join-Path $Root "src\vxd\msbv\adapt\$file") -Destination $msbvStage
}
$hasClassHeaders = (Test-Path -LiteralPath (Join-Path $ClassDir "src\include\rdcuclle.h") -PathType Leaf) -and
                   (Test-Path -LiteralPath (Join-Path $ClassDir "src\include\rdcutypes.h") -PathType Leaf)
if ($hasClassHeaders) {
    foreach ($file in @("rdcuclle.h", "rdcutypes.h")) {
        Copy-Item -LiteralPath (Join-Path $ClassDir "src\include\$file") -Destination $msbvStage
    }
}

# RDCUPFW's pure halves, side by side as xHCI98's src\pfw held them, and the
# connection manager's INF, which test_pfw holds the VxD's id list to; a file
# missing fails the suite by name.
$pfwStage = Join-Path $stage "pfw"
$cmStage = Join-Path $stage "include\cm"
[void](New-Item -ItemType Directory -Path $pfwStage -Force)
[void](New-Item -ItemType Directory -Path $cmStage -Force)
foreach ($p in @("vxd\pfw\rdcu_pfw.c", "vxd\pfw\rdcu_pfw_scan.c", "vxd\pfw\rdcu_pfw_scan.h", "vxd\pfw\rdcu_pfw_line.c", "vxd\pfw\rdcu_pfw_dec.c", "vxd\pfw\rdcu_pfw_ids.c",
        "wdm\pfw\rdcu_pfw_ntdec.c", "wdm\pfw\rdcu_pfw_ntdec.h")) {
    $p = Join-Path $Root "src\$p"
    if (Test-Path -LiteralPath $p -PathType Leaf) { Copy-Item -LiteralPath $p -Destination $pfwStage }
}
# USB4 networking's upcall queues of 98 SE and ME, which test_net_upq links
# (design record 0032, section 11.2): src\wdm\net's rdcu_net_upq.c and .h as
# wdm\net, and src\wdm's xhci_compat.h beside them as wdm, whose
# xhci_types.h the suite finds on its /I..\include; a file missing fails the
# suite by name.
$netStage = Join-Path $stage "wdm\net"
[void](New-Item -ItemType Directory -Path $netStage -Force)
foreach ($p in @("net\rdcu_net_upq.c", "net\rdcu_net_upq.h", "net\rdcu_net_cmif.c", "net\rdcu_net_cmif.h", "xhci_compat.h")) {
    $from = Join-Path $Root "src\wdm\$p"
    if (Test-Path -LiteralPath $from -PathType Leaf) { Copy-Item -LiteralPath $from -Destination (Join-Path $stage "wdm\$p") }
}
if ($suites.Name -contains "test_n5_open" -or $suites.Name -contains "test_n5_open_qemu" -or
    $suites.Name -contains "test_n5_fepnp") {
    $n5Source = Join-Path $Root "src\wdm\net\ndis5"
    $n5Stage = Join-Path $netStage "ndis5"
    [void](New-Item -ItemType Directory -Path $n5Stage -Force)
    Copy-Item -LiteralPath (Join-Path $n5Source "rdcunet.h"),
        (Join-Path $n5Source "rdcu_n5_trace.h"),
        (Join-Path $n5Source "rdcu_n5_fepnp.c"),
        (Join-Path $n5Source "rdcu_n5_fe.h") -Destination $n5Stage
    Copy-Item -LiteralPath (Join-Path $cmTo "net_frame.h") -Destination $netStage
}
$ncStage = Join-Path $netStage "ndisn"
[void](New-Item -ItemType Directory -Path $ncStage -Force)
foreach ($p in @("rdcu_nc.c", "rdcu_nc.h", "rdcu_nc_lookup.h", "rdcu_nc_oid.c", "rdcu_nc_oid.h", "rdcu_nc_priv.h", "rdcu_nc_mbox.h",
                 "rdcu_nt.h", "rdcu_nt_main.c", "rdcu_nt_data.c", "rdcu_nc_lookup_nt.c", "rdcu_95_vmm.c",
                 "rdcu_31_abi.h", "rdcu_31_nt.c", "rdcu_31_nt.h", "rdcu_31_mac.c",
                 "rdcu_31_image.c", "rdcu_31_image.h")) {
    Copy-Item -LiteralPath (Join-Path $Root "src\wdm\net\ndisn\$p") -Destination $ncStage
}
$cmMboxStage = Join-Path $stage "wdm\cm"
[void](New-Item -ItemType Directory -Path $cmMboxStage -Force)
Copy-Item -LiteralPath (Join-Path $Root "src\wdm\cm\rdcu_cm_mbox.h"),
    (Join-Path $Root "src\wdm\cm\rdcu_cm_net.c") -Destination $cmMboxStage
Copy-Item -LiteralPath (Join-Path $Root "src\wdm\rdcu_cmnet.h") -Destination (Join-Path $stage "wdm")
foreach ($i in @("rdcucm.inf", "rdcucmf.inf", "rdcucm-amd64.inf")) {
    $cmInf = Join-Path $Root "src\wdm\cm\$i"
    if (Test-Path -LiteralPath $cmInf -PathType Leaf) { Copy-Item -LiteralPath $cmInf -Destination $cmStage }
}
# The user document test_names holds the controller names to, as docs; a
# file missing fails the suite by name.
$docStage = Join-Path $stage "docs"
[void](New-Item -ItemType Directory -Path $docStage -Force)
$namesDoc = Join-Path $Root "docs\using\controller-names.md"
if (Test-Path -LiteralPath $namesDoc -PathType Leaf) { Copy-Item -LiteralPath $namesDoc -Destination $docStage }
# The installed-system boot converter's plans and recovery (record 0002).
$bootconvStage = Join-Path $stage "bootconv"
[void](New-Item -ItemType Directory -Path $bootconvStage -Force)
foreach ($p in @("rdcubcp.c", "rdcubcp.h", "rdcubio.c", "rdcubio.h", "rdcubwin.h", "rdcuboot.c")) {
    $from = Join-Path $Root "src\bootconv\$p"
    if (Test-Path -LiteralPath $from -PathType Leaf) { Copy-Item -LiteralPath $from -Destination $bootconvStage }
}
foreach ($f in Get-ChildItem -LiteralPath (Join-Path $Root "tests\host") -File) {
    if ($f.Extension -in @(".c", ".h", ".rc", ".manifest")) { Copy-Item -LiteralPath $f.FullName -Destination $testDir }
}
# Native NDIS tests use the source-relative includes from their original layout.
$nativeTestStage = Join-Path $testDir "native"
[void](New-Item -ItemType Directory -Path $nativeTestStage -Force)
foreach ($name in @("test_n3w95", "test_n3lk95", "test_n3mbox", "test_n3mbx95", "test_n5fe", "test_n5_vmm")) {
    Copy-Item -LiteralPath (Join-Path $Root "tests\host\$name.c") -Destination $nativeTestStage
}
foreach ($path in @(
    "include\rdcu_version.h",
    "vxd\pfw\rdcu_pfw.c", "vxd\pfw\rdcu_pfw_scan.c", "vxd\pfw\rdcu_pfw_line.c", "vxd\pfw\rdcu_pfw_dec.c", "vxd\pfw\rdcu_pfw_ids.c",
    "vxd\pfw\rdcu_pfw.h", "vxd\pfw\rdcu_pfw_data.c", "vxd\pfw\rdcu_pfw_scan.h",
    "vxd\pfw\rdcu_pfw_mbox.c", "vxd\pfw\rdcu_pfw_mbox.h", "vxd\pfw\rdcu_pfw_stubs.h",
    "vxd\pfw\rdcu_pfw_vmm.h", "wdm\rdcu_cmnet.h",
    "wdm\cm\rdcu_cm_mbox.h", "wdm\net\ndis5\rdcu_n5_fe.h", "wdm\net\ndis5\rdcu_n5_trace.h",
    "wdm\net\ndisn\rdcu_95.h", "wdm\net\ndisn\rdcu_95_ndis.h",
    "wdm\net\ndisn\rdcu_95_vmm.h", "wdm\net\ndisn\rdcu_95_main.c",
    "wdm\net\ndisn\rdcu_95_data.c", "wdm\net\ndisn\rdcu_nc.h", "wdm\net\ndisn\rdcu_nc_oid.h",
    "wdm\net\ndisn\rdcu_nc_lookup.h", "wdm\net\ndisn\rdcu_nc_mbox.h",
    "wdm\net\ndisn\rdcu_nc_lookup_95.c", "wdm\net\ndisn\rdcu_nc_lookup_95.h"
)) {
    $target = Join-Path $stage "src\$path"
    [void](New-Item -ItemType Directory -Force -Path (Split-Path -Parent $target))
    Copy-Item -LiteralPath (Join-Path $Root "src\$path") -Destination $target
}

# Compile the Windows registry policy with the lookup from the driver's xHCI pin.
$xhciPin = @(Get-Content -LiteralPath (Join-Path $Root "src\wdm\core.commit") |
    Where-Object { $_ -match '^[0-9a-f]{40}$' })
if ($xhciPin.Count -ne 1) { throw "Invalid xHCI core pin" }
$coreBot = Join-Path $stage "corebot"
[void](New-Item -ItemType Directory -Path $coreBot -Force)
foreach ($name in @("xhci_bot.c", "xhci_bot.h", "xhci_types.h")) {
    $path = "src/xhci/$name"
    $source = & git -C $CoreDir show "$($xhciPin[0]):$path"
    if ($LASTEXITCODE -ne 0) { throw "Missing local xHCI file $path at $($xhciPin[0])" }
    $source | Set-Content -LiteralPath (Join-Path $coreBot $name) -Encoding ASCII
}
$ctlSource = Get-Content -LiteralPath (Join-Path $stage "wdm\rdcu_hcd_ctl.c") -Raw
$botPolicy = [regex]::Matches($ctlSource, '(?ms)^    value = 0;\r?\n    status = hcdReadDword\(hc, HCD_VALUE_RESUME_KEEP_BOT, &value\);.*?(?=^    XhciLogNote\(ext, "resume.keepbot.on",)')
if ($botPolicy.Count -ne 1) { throw "xHCI Bulk-Only keep registry policy" }
Set-Content -LiteralPath (Join-Path $testDir "xhci_keepbot_policy.h") -Value $botPolicy[0].Value -Encoding Ascii

# The moderation interval (issue 0125): the driver's read, what its reports
# say of it, and the pinned core's choice.
$imod = [regex]::Matches($ctlSource, '(?ms)^    imod = 0;\r?\n    status = hcdReadDword\(hc, HCD_VALUE_IMOD, &imod\);.*?(?=^    /\* Off unless a value of 1 to 4)')
$imodConst = [regex]::Matches($ctlSource, '(?m)^#define HCD_IMOD_ABSENT .*$')
$imodReport = [regex]::Matches((Get-Content -LiteralPath (Join-Path $stage "wdm\rdcu_hcd.h") -Raw), '(?ms)^#define HCD_IMOD_STATUS\(hc\).*?(?=^\r?$)')
$imodDoor = [regex]::Matches((Get-Content -LiteralPath (Join-Path $stage "wdm\rdcu_hcd_door.c") -Raw), '(?m)^ +(?:header->Imod(?:Status|Requested)|fields\[XHQ_FLD_IMOD_(?:STATUS|REQUESTED)\]) = .*;')
$imodPerf = [regex]::Matches($ctlSource, '(?m)^    r->Imod(?:Status|Requested) = .*;')
$imodCore = (& git -C $CoreDir show "$($xhciPin[0]):src/xhci/xhci_init.c") -join "`n"
$imodChoose = [regex]::Matches($imodCore, '(?ms)^ULONG XhciImodIntervalChoose\(.*?^\}')
$imodRange = [regex]::Matches(((& git -C $CoreDir show "$($xhciPin[0]):src/xhci/xhci.h") -join "`n"), '(?m)^#define XHCI_IMOD_INTERVAL_\w+ .*$')
if ($imod.Count -ne 1 -or $imodConst.Count -ne 1 -or $imodReport.Count -ne 1 -or $imodDoor.Count -ne 4 -or
    $imodPerf.Count -ne 2 -or $imodChoose.Count -ne 1 -or $imodRange.Count -ne 3) { throw "xHCI interrupt moderation policy" }
Set-Content -LiteralPath (Join-Path $testDir "xhci_imod_core.h") -Encoding Ascii -Value (@($imodRange.Value) + $imodConst[0].Value + $imodReport[0].Value + $imodChoose[0].Value)
Set-Content -LiteralPath (Join-Path $testDir "xhci_imod_read.h") -Encoding Ascii -Value $imod[0].Value
Set-Content -LiteralPath (Join-Path $testDir "xhci_imod_report.h") -Encoding Ascii -Value (@($imodDoor.Value) + @($imodPerf.Value))

# Compile the real suspend transaction and worker bodies with scheduled
# kernel fakes. The driver source stays intact and each selected definition
# must occur exactly once.
$suspSource = Get-Content -LiteralPath (Join-Path $stage "wdm\rdcu_hcd_susp.c") -Raw
$suspHeader = Get-Content -LiteralPath (Join-Path $Root "src\wdm\rdcu_hcd.h") -Raw
$workMacros = [regex]::Matches($suspHeader, '(?ms)^#if defined\(_M_AMD64\)\r?\ntypedef PIO_WORKITEM HCD_WORK_ITEM;.*?^#endif\b')
if ($workMacros.Count -ne 1) { throw "xHCI work-item definitions" }
Set-Content -LiteralPath (Join-Path $testDir "xhci_work_macros.h") -Value $workMacros[0].Value -Encoding Ascii
$suspTypes = @()
foreach ($name in @("HCD_SUSP_TAKEN", "HCD_SUSP_ITAKEN", "HCD_SUSP_BATCH",
                    "HCD_SUSP_SETTLE", "HCD_SUSP_DONE", "HCD_SUSP_CB")) {
    $source = if ($name -in @("HCD_SUSP_DONE", "HCD_SUSP_CB")) { $suspSource } else { $suspHeader }
    $found = [regex]::Matches($source, "(?ms)^typedef struct _${name} \{.*?^\} ${name}[^;]*;")
    if ($found.Count -ne 1) { throw "suspend bridge test type: $name" }
    $suspTypes += $found[0].Value
}
$suspTypes = @(
    [regex]::Matches($suspSource, '(?m)^#define HCD_SUSP_(?:MAX_FUNCS|TAKE_\w+|DONE_(?:POWER|WAKE|IDLE)) [^\r\n]*') | ForEach-Object { $_.Value }
    [regex]::Match($suspHeader, '(?m)^#define HCD_SUSP_ITAKE_MAX [^\r\n]*').Value
    'typedef VOID (NTAPI *HCD_SUSP_IDLE_CALLBACK)(PVOID context);'
) + $suspTypes
Set-Content -LiteralPath (Join-Path $testDir "suspbridge_types.h") -Value $suspTypes -Encoding Ascii

$suspBodies = @()
foreach ($name in @("hcdSuspPdo", "hcdSuspOwn", "hcdSuspCompletePower",
    "hcdSuspCompleteWake", "hcdSuspReportEnter", "hcdSuspReportLeave",
    "hcdSuspReportD0", "hcdSuspTake", "hcdSuspDoneComplete",
    "hcdSuspDoneKickLocked", "hcdSuspDoneThread", "hcdSuspDefer", "hcdSuspFinishT",
    "hcdSuspClaimWakes", "hcdSuspITake", "hcdSuspIFinishT", "hcdSuspIdleStatus",
    "hcdSuspIdleTriggerLocked", "hcdSuspIdleEndLocked", "hcdSuspIdleOwnD0Locked",
    "hcdSuspIdleDetachLocked", "hcdSuspIdleBatchLocked", "hcdSuspCbKick",
    "RdcuSvcXhciSuspRead", "hcdSuspApply", "hcdSuspCapabilityChanged",
    "hcdSuspCommitFunctions", "RdcuSvcXhciSuspCommit", "RdcuSvcXhciSuspPublish",
    "hcdSuspSlotCloseLocked", "HcdSuspUnlinkLocked", "HcdSuspUnlinkFinish",
    "HcdSuspPdoRundown", "HcdSuspDoneDrain", "HcdSuspSettleStale",
    "HcdSuspSettleLatched", "hcdSuspWakeCancelWork", "hcdSuspWakeCancel",
    "HcdSuspPdoWaitWake")) {
    $found = [regex]::Matches($suspSource, "(?ms)^(?:[\w ]+ ${name}\([^;{}]*\)|static HCD_WORK_ROUTINE\(${name}\))\s*\{.*?^\}")
    if ($found.Count -ne 1) { throw "suspend bridge test function: $name" }
    $suspBodies += $found[0].Value
}
Set-Content -LiteralPath (Join-Path $testDir "suspbridge_bodies.h") -Value $suspBodies -Encoding Ascii

$uxSource = Get-Content -LiteralPath (Join-Path $Root "src\wdm\rdcu_hcd_io.c") -Raw
$uxBodies = @()
foreach ($end in @("DONE", "REFUSED")) {
    $found = [regex]::Matches($uxSource, "(?m)^#define HCD_UX_END_${end} [^\r\n]*")
    if ($found.Count -ne 1) { throw "xHCI transfer end test constant: $end" }
    $uxBodies += $found[0].Value
}
foreach ($name in @("hcdUxFree", "HcdIoUxReleaseKeptWork", "hcdUxDrop",
    "hcdUxBounceFreeWork", "hcdUxEnd", "hcdUxBounceQueue")) {
    $found = [regex]::Matches($uxSource, "(?ms)^(?:[\w ]+ ${name}\([^;{}]*\)|static HCD_WORK_ROUTINE\(${name}\))\s*\{.*?^\}")
    if ($found.Count -ne 1) { throw "xHCI transfer work test function: $name" }
    $body = $found[0].Value
    if ($name -eq "HcdIoUxReleaseKeptWork") {
        $body = "#if defined(_M_AMD64)", $body, "#endif" -join [Environment]::NewLine
    }
    $uxBodies += $body
}
$stageSource = Get-Content -LiteralPath (Join-Path $Root "src\wdm\rdcu_hcd_stage.c") -Raw
foreach ($part in @(
    @{ Source = $stageSource; Pattern = '^NTSTATUS HcdStageOpen\([^;{}]*\)\s*\{.*?^\}'; Name = "stage open" },
    @{ Source = $uxSource; Pattern = '^static HCD_WORK_ROUTINE\(hcdUxBounceWork\)\s*\{.*?^\}'; Name = "bounce worker" },
    @{ Source = $uxSource; Pattern = '^static VOID hcdUxMapPiece\([^;{}]*\)\s*\{.*?^\}'; Name = "map route" }
)) {
    $found = [regex]::Matches($part.Source, "(?ms)" + $part.Pattern)
    if ($found.Count -ne 1) { throw "xHCI transfer work fixture: $($part.Name)" }
    if ($part.Name -eq "bounce worker") {
        $uxBodies = @($found[0].Value) + $uxBodies
    } else {
        $uxBodies += $found[0].Value
    }
}
$wide = [regex]::Matches($uxSource, '(?ms)^        wideIsoIn = hc->StageEnabled.*?;')
$latch = [regex]::Matches($uxSource, '(?m)^        u->WideIsoIn = [^\r\n]+;')
$cancel = [regex]::Matches($uxSource, '(?ms)^    latched = u->Latched;\r?\n    if \(!latched && !RdcuWsvcCallEnter.*?(?=^    XhciControllerLockAcquire)')
if ($wide.Count -ne 1 -or $latch.Count -ne 1 -or $cancel.Count -ne 1) {
    throw "xHCI transfer work fixture: dispatch or cancel"
}
Set-Content -LiteralPath (Join-Path $testDir "xhci_work_iso.h") -Value @(
    'static VOID classify_iso(PHCD_URB_XFER u, PHCD_PIPE pipe, ULONG pipeIn, ULONG pipeType)',
    '{', '    PHCD_CONTROLLER hc = u->Controller;', '    ULONG wideIsoIn;',
    $wide[0].Value, $latch[0].Value, '}',
    'static VOID hcdUxSubmitPiece(PHCD_URB_XFER u)',
    '{', '    PHCD_CONTROLLER hc = u->Controller;', '    TEST_SLOT *s = &Slot;',
    '    ULONG latched;', '    KIRQL oldIrql;',
    '    KeAcquireSpinLock(&hc->XferLock, &oldIrql);', $cancel[0].Value,
    '    CoreSubmits++;',
    '    KeAcquireSpinLock(&hc->XferLock, &oldIrql);',
    '    RdcuWsvcCallLeave(&s->Gate);',
    '    KeReleaseSpinLock(&hc->XferLock, oldIrql);',
    '    hcdUxDrop(u);', '}'
) -Encoding Ascii
Set-Content -LiteralPath (Join-Path $testDir "xhci_work_bodies.h") -Value $uxBodies -Encoding Ascii
$client = [regex]::Matches($uxSource, '(?ms)^PHCD_URB_XFER HcdIoUxOfClient\([^;{}]*\)\s*\{.*?^\}')
if ($client.Count -ne 1) { throw "xHCI transfer work fixture: client" }
Set-Content -LiteralPath (Join-Path $testDir "xhci_work_client.inc") -Value $client[0].Value -Encoding Ascii

$dmaSource = Get-Content -LiteralPath (Join-Path $Root "src\wdm\rdcu_hcd_dma.c") -Raw
# Compile the performance slices with the kernel fakes.
foreach ($part in @(
    @{ Source = $dmaSource; Name = "xhci_work_map.inc";
       First = '    synchronous = hc->MapInCall;'; End = '    u->MapBase = MapRegisterBase;' },
    @{ Source = (Get-Content -LiteralPath (Join-Path $Root "src\wdm\rdcu_hcd_urb.c") -Raw);
       Name = "xhci_work_dispatch.inc"; First = '    function = urb->UrbHeader.Function;\r?\n    dispatch = NULL;';
       End = '    if \(function < HCD_URB_FUNCTIONS\)' },
    @{ Source = (Get-Content -LiteralPath (Join-Path $Root "src\wdm\rdcu_hcd_door.c") -Raw);
       Name = "test_snap_perf.inc"; First = '            if \(word == HCD_PERF_SNAP_ENABLED\)';
       End = '            hcdPut32\(payload, i \* 4, value\);' }
)) {
    $block = [regex]::Matches($part.Source, ('(?ms)^' + $part.First + '.*?(?=^' + $part.End + ')'))
    if ($block.Count -ne 1) { throw "HCD performance fixture: $($part.Name)" }
    Set-Content -LiteralPath (Join-Path $testDir $part.Name) -Value $block[0].Value -Encoding Ascii
}
# Compile the DMA map pump and drain against scheduler and HAL fakes.
$mapParts = @()
foreach ($part in @(
    @{ Source = (Get-Content -LiteralPath (Join-Path $Root "src\wdm\rdcu_hcd.h") -Raw);
       Pattern = '(?m)^#define HCD_MAP_PHASE_[^\r\n]+'; Count = 3 },
    @{ Source = $dmaSource; Pattern = '(?m)^#define HCD_MAP_QUARANTINE_ROUNDS[^\r\n]+'; Count = 1 }
)) {
    $found = [regex]::Matches($part.Source, $part.Pattern)
    if ($found.Count -ne $part.Count) { throw "DMA map pump constants" }
    $mapParts += $found.Value
}
foreach ($name in @("hcdUxVa", "hcdMapProcessor", "hcdMapQueueDone", "hcdMapPumpHandOff", "hcdMapPump", "hcdMapStart",
    "hcdMapDoneDpc", "hcdMapDpc", "HcdDmaMapKick", "hcdMapExecute", "HcdDmaUxQueue",
    "HcdDmaUxUnmap", "HcdDmaMapDrain")) {
    $found = [regex]::Matches($dmaSource, "(?ms)^[\w ]+ $name\([^;{}]*\)\s*\{.*?^\}")
    if ($found.Count -ne 1) { throw "DMA map pump function: $name" }
    $mapParts += $found[0].Value
}
$mapRoute = [regex]::Match($uxSource, '(?ms)^static VOID hcdUxMapPiece\([^;{}]*\)\s*\{.*?^\}')
if (!$mapRoute.Success) { throw "DMA map route fixture" }
$mapParts += $mapRoute.Value
$isoParts = @()
foreach ($name in @("hcdUxIsoCopyOut", "hcdUxIsoCopied", "hcdUxPieceUndo")) {
    $found = [regex]::Match($uxSource, "(?ms)^static \w+ $name\([^;{}]*\)\s*\{.*?^\}")
    if (!$found.Success) { throw "Isochronous copy-back fixture: $name" }
    $isoParts += $found.Value
}
Set-Content -LiteralPath (Join-Path $testDir "test_isocopy.inc") -Value $isoParts -Encoding Ascii
Set-Content -LiteralPath (Join-Path $testDir "test_hcdmap.inc") -Value $mapParts -Encoding Ascii
$drain = [regex]::Match($dmaSource, '(?ms)^VOID HcdDmaMapDrain\([^;{}]*\)\s*\{.*?^\}')
if (!$drain.Success) { throw "xHCI bounce drain fixture" }
Set-Content -LiteralPath (Join-Path $testDir "xhci_work_drain.h") -Encoding Ascii -Value @(
    ($mapParts | Where-Object { $_ -match '^#define HCD_MAP_(PHASE_ASKED|QUARANTINE_ROUNDS)\b' })
    $drain.Value
)

$pumpDispatch = Get-Content -LiteralPath (Join-Path $Root "src\wdm\rdcu_hcd_urb.c") -Raw
$candidate = [regex]::Matches($pumpDispatch, '(?ms)^static ULONG hcdMapPumpCandidate\([^;{}]*\)\s*\{.*?^\}')
$eligibility = [regex]::Matches($uxSource, '(?m)^        u->PumpOk = [^\r\n]+;')
if ($candidate.Count -ne 1 -or $eligibility.Count -ne 1) { throw "DMA map pump eligibility fixture" }
Set-Content -LiteralPath (Join-Path $testDir "test_hcdmap_eligibility.inc") -Encoding Ascii -Value @(
    $candidate[0].Value, "static VOID set_pump_eligibility(PHCD_URB_XFER u, ULONG pumpCandidate, ULONG pipeType)",
    "{", $eligibility[0].Value, "}"
)

$found = [regex]::Matches($dmaSource, '(?ms)^VOID HcdDmaAdapterClose\([^;{}]*\)\s*\{.*?^\}')
if ($found.Count -ne 1) { throw "xHCI DMA adapter close test function" }
Set-Content -LiteralPath (Join-Path $testDir "xhci_dma_close.h") -Value $found[0].Value -Encoding Ascii

# Compile the allocation/attach tails and the REMOVE rundown blocks with
# fake devices. The surrounding initialization and teardown belong to PnP.
$fdoBodies = @()
foreach ($part in @(
    @{ File = "entry"; Name = "AddController"; Params = "PHCD_CONTROLLER hc, PDEVICE_OBJECT fdo, PDEVICE_OBJECT Pdo";
       Local = "NTSTATUS status;"; First = '    HcdMsiAddDevice\(hc\);'; End = '^\}' },
    @{ File = "hubfdo"; Name = "AddHub"; Params = "PHCD_HUB_FDO ext, PDEVICE_OBJECT fdo, PDEVICE_OBJECT pdo";
       Local = ""; First = '    KeInitializeEvent\(&ext->RemoveEvent, NotificationEvent, FALSE\);'; End = '^\}' },
    @{ File = "pnp"; Name = "RemoveController"; Params = "PHCD_CONTROLLER hc";
       Local = ""; First = '    HcdIoLeave\(hc\);\r?\n    \(VOID\)HcdWaitEvent\(&hc->RemoveEvent, 0\);';
       End = '^    if \(hc->ControllerStarted\)' },
    @{ File = "hubfdo"; Name = "RemoveHub"; Params = "PHCD_HUB_FDO fdo";
       Local = ""; First = '        fdo->Common.PnpState = HCD_PNP_REMOVED;\r?\n        hcdHubIoLeave\(fdo\);';
       End = '^        hc = hcdHubControllerEnter\(fdo\);' }
)) {
    $source = Get-Content -LiteralPath (Join-Path $Root "src\wdm\rdcu_hcd_$($part.File).c") -Raw
    $block = [regex]::Matches($source, ('(?ms)^' + $part.First + '.*?(?=' + $part.End + ')'))
    if ($block.Count -ne 1) { throw "xHCI FDO work test block: $($part.Name)" }
    $returnType = if ($part.Name.StartsWith('Add')) { 'NTSTATUS' } else { 'VOID' }
    $fdoBodies += @("static $returnType $($part.Name)($($part.Params))", "{", $part.Local, $block[0].Value, "}")
}
Set-Content -LiteralPath (Join-Path $testDir "xhci_fdo_work_bodies.h") -Value $fdoBodies -Encoding Ascii

# The fake Windows the two installer suites compile their units against
# (test_bootp, test_silentinst): the host has no Windows header, and the
# suites supply every routine the units call. A file missing fails those
# suites by name.
if ($Suite -eq "" -or $selected -contains "test_mark") {
    $markSource = [IO.File]::ReadAllText((Join-Path $Root "src\wdm\mark\rdcumark.c")).Replace("`r`n", "`n")
    $markBodies = foreach ($name in @("mk_bridge_req_at", "mk_bridge_req")) {
        $body = [regex]::Match($markSource, ('(?ms)^static [^\n;]+\b' + $name + '\([^;\n]*\)\n\{.*?^\}'))
        if (!$body.Success) { throw "Mark service reader: missing $name" }
        $body.Value
    }
    [IO.File]::WriteAllLines((Join-Path $testDir "test_mark_bridge.inc"),
        @(($markBodies -join "`n") -split "`n"), [Text.Encoding]::ASCII)
}
$fakeStage = Join-Path $testDir "fakewin"
[void](New-Item -ItemType Directory -Path $fakeStage -Force)
foreach ($f in @(Get-ChildItem -LiteralPath (Join-Path $Root "tests\host\fakewin") -File)) {
    Copy-Item -LiteralPath $f.FullName -Destination $fakeStage
}
# The NT lookup test compiles the worker against its fake kernel declarations.
Copy-Item -LiteralPath (Join-Path $Root "tests\host\fakentddk") -Destination $testDir -Recurse -Force
# The two-model UAS INF used by the helper job suite.
$uasFixture = Join-Path $testDir "fixtures\uasmap"
[void](New-Item -ItemType Directory -Path $uasFixture -Force)
Copy-Item -LiteralPath (Join-Path $Root "tests\host\fixtures\uasmap\rdcuas.inf") -Destination $uasFixture

# Compile the actual D0 wait with a host model and check both completion
# paths enter it after the last power-gate operation, which must be Leave.
$powerSource = [IO.File]::ReadAllText((Join-Path $Root "src\wdm\rdcu_hcd_power.c")).Replace("`r`n", "`n")
$wait = [regex]::Match($powerSource, '(?ms)^static VOID hcdResumeKeepWait\(PHCD_CONTROLLER hc\)\n\{.*?^\}')
$bound = [regex]::Match($powerSource, '(?m)^#define HCD_RKEEP_D0_WAIT_MS[^\n]+')
$waitCallers = @("hcdD0Finish", "hcdDirectTransition")
if (!$wait.Success -or !$bound.Success -or
    [regex]::Matches($powerSource, '(?m)^[ \t]+hcdResumeKeepWait\(hc\);').Count -ne $waitCallers.Count) {
    throw "resume keep wait: expected the wait, bound and two gated call sites"
}
foreach ($caller in $waitCallers) {
    $body = [regex]::Match($powerSource, ('(?ms)^static \w+ ' + $caller + '\([^;{]+?\)\n\{.*?^\}'))
    $operations = [regex]::Matches($body.Value, '(?m)^[ \t]+(HcdPowerGateEnter|HcdPowerGateLeave|hcdResumeKeepWait)\(hc\);')
    $count = $operations.Count
    if ($count -lt 2 -or $operations[$count - 1].Groups[1].Value -ne "hcdResumeKeepWait" -or
        $operations[$count - 2].Groups[1].Value -ne "HcdPowerGateLeave") {
        throw "resume keep wait: $caller does not wait after leaving the gate"
    }
}
$waitSource = $bound.Value + "`n" + $wait.Value + "`n"
[IO.File]::WriteAllText((Join-Path $testDir "test_hcd_keepwait.inc"),
    $waitSource.Replace("`n", "`r`n"), [Text.Encoding]::ASCII)

# Read the Own controller-start settings fill with the class adapter fixture.
$msbvSettings = Get-Content -LiteralPath (Join-Path $Root "src\vxd\msbv\rdcumsbh.c") -Raw
$found = [regex]::Match($msbvSettings, '(?ms)^void RdcuMsBhSettings\([^;{}]*\)\s*\{.*?^\}')
if (!$found.Success) { throw "Own controller settings fixture" }
Set-Content -LiteralPath (Join-Path $testDir "test_msbv_settings.inc") -Value $found.Value -Encoding Ascii

# Run the interrupt, DPC, start and EHCI gate bodies with modelled kernel calls.
$ctlSource = [IO.File]::ReadAllText((Join-Path $stage "wdm\rdcu_hcd_ctl.c")).Replace("`r`n", "`n")
$adaptSource = [IO.File]::ReadAllText((Join-Path $CoreDir "src\xhci\xhci_adapt.c")).Replace("`r`n", "`n")
$pnpSource = [IO.File]::ReadAllText((Join-Path $stage "ehci\rdcu_ehci_pnp.c")).Replace("`r`n", "`n")
$drainTags = [regex]::Matches($ctlSource, '(?m)^#define (?:HCD_DRAIN_FROM_PEEK|HCD_DEFER_(?:RUN|JUDGE|PEEK))[^\n]+')
$deferred = [regex]::Match($ctlSource, '(?ms)^static VOID hcdCtlDeferredRun\([^;\n]+\)\n\{.*?^\}')
$deferredEntry = [regex]::Match($ctlSource, '(?ms)^VOID HcdCtlDeferredRun\([^;\n]+\)\n\{.*?^\}')
$isr = [regex]::Match($ctlSource, '(?ms)^static BOOLEAN NTAPI hcdIsr\([^;\n]+\)\n\{.*?^\}')
$dpc = [regex]::Match($ctlSource, '(?ms)^static VOID NTAPI hcdIsrDpc\([^;\n]+\)\n\{.*?^\}')
$claim = [regex]::Match($adaptSource, '(?ms)^static RDCU_BOOL xhciAdaptCtlInterrupt\([^;\n]+\)\n\{.*?^\}')
$startContract = [regex]::Match($ctlSource, '(?ms)^static RDCU_STATUS hcdStartContract\([^;\n]+\)\n\{.*?^\}')
if (!$startContract.Success) { throw "xHCI start: expected the production wrapper" }
[IO.File]::WriteAllLines((Join-Path $testDir "test_hcdstart.inc"),
    @($startContract.Value -split "`n"), [Text.Encoding]::ASCII)
$gateClasses = [regex]::Match($pnpSource, '(?m)^enum \{ CorePass,[^\n]+')
$enter = [regex]::Match($pnpSource, '(?ms)^static BOOLEAN CoreEnter\(unsigned int Caller\)\n\{.*?^\}')
$gateParts = @(
    [regex]::Match($pnpSource, '(?ms)^typedef struct _CORE_WAITER \{.*?^\} CORE_WAITER;'),
    [regex]::Match($pnpSource, '(?m)^#define CORE_WAKE_BOOST [^\n]+'),
    [regex]::Match($pnpSource, '(?ms)^static void CoreWakeFirst\(int R\)\n\{.*?^\}'),
    $gateClasses, $enter)
$gateRest = @(
    [regex]::Match($pnpSource, '(?ms)^static BOOLEAN CoreTick\(void\)\n\{.*?^\}'),
    [regex]::Match($pnpSource, '(?ms)^static void CoreRelease\(void\)\n\{.*?^\}'),
    [regex]::Match($pnpSource, '(?ms)^static void CoreLeave\(void\)\n\{.*?^\}'),
    [regex]::Match($pnpSource, '(?ms)^static BOOLEAN CoreTry\(void\)\n\{.*?^\}'))
if (@(($gateParts + $gateRest) | Where-Object { !$_.Success }).Count -ne 0) { throw "EHCI gate: expected the production definitions" }
if (($drainTags.Count -ne 4) -or !$deferred.Success -or !$deferredEntry.Success -or !$isr.Success -or !$dpc.Success -or !$claim.Success -or !$gateClasses.Success -or !$enter.Success) {
    throw "interrupt drain or EHCI gate: expected the production definitions"
}
[IO.File]::WriteAllLines((Join-Path $testDir "test_hcddrain.inc"),
    @((($drainTags.Value -join "`n"), $claim.Value, $isr.Value, $deferred.Value, $deferredEntry.Value, $dpc.Value -join "`n") -split "`n"), [Text.Encoding]::ASCII)
[IO.File]::WriteAllLines((Join-Path $testDir "test_ehci_coreenter.inc"),
    @(($gateParts.Value -join "`n") -split "`n"), [Text.Encoding]::ASCII)
# The whole gate for test_coregate, which runs it under a scheduler.
[IO.File]::WriteAllLines((Join-Path $testDir "test_coregate.inc"),
    @((($gateParts + $gateRest).Value -join "`n") -split "`n"), [Text.Encoding]::ASCII)

# Run the xHCI event slice, sleep and timer wait with modelled kernel calls.
$svcSource = [IO.File]::ReadAllText((Join-Path $Root "src\wdm\rdcu_hcd_svc.c")).Replace("`r`n", "`n")
$xhciPnpSource = [IO.File]::ReadAllText((Join-Path $Root "src\wdm\rdcu_hcd_pnp.c")).Replace("`r`n", "`n")
$xhciCtlSource = [IO.File]::ReadAllText((Join-Path $Root "src\wdm\rdcu_hcd_ctl.c")).Replace("`r`n", "`n")
$xhciRhSource = [IO.File]::ReadAllText((Join-Path $Root "src\wdm\rdcu_hcd_rh.c")).Replace("`r`n", "`n")
$coreEnumSource = [IO.File]::ReadAllText((Join-Path $CoreDir "src\xhci\xhci_enumctl.c")).Replace("`r`n", "`n")
$coreCtlSource = [IO.File]::ReadAllText((Join-Path $CoreDir "src\xhci\xhci_ctl.c")).Replace("`r`n", "`n")
$coreDetachSlice = [regex]::Match($coreEnumSource, '(?m)^#define HCD_WAIT_SLICE_MS [^\n]+')
if (!$coreDetachSlice.Success -or
    $xhciCtlSource -notmatch '(?s)hcdThreadStop\(hc\);.*?proven = RdcuCtlStop\(hc->Ctl,' -or
    $coreCtlSource -notmatch '(?m)^    HcdEnumDrop\(hc\);$') {
    throw "xHCI detach: expected the worker join before the core stop and drop"
}
$tmrSource = [IO.File]::ReadAllText((Join-Path $Root "src\wdm\rdcu_hcd_tmr.c")).Replace("`r`n", "`n")
$sleepTags = [regex]::Matches($svcSource, '(?m)^#define HCD_SLEEP_(?:CLOCK_STEP|PIECE)_MS[^\n]+')
$tmrWait = [regex]::Match($tmrSource, '(?ms)^        if \(act == XHCI_POLL_TMR_NONE\) \{\n.*?^            (HcdWaitYield\(&t->Event, NULL\);)')
if ($sleepTags.Count -ne 2 -or !$tmrWait.Success) {
    throw "xHCI waits: expected the sleep constants and idle timer wait"
}
$waitSource = (($sleepTags.Value -join "`n") + "`n" +
    ([regex]::Match([IO.File]::ReadAllText((Join-Path $Root "src\wdm\rdcu_hcd.h")),
                    '(?m)^#define HCD_PNP_WAIT_SLICE_MS [^\r\n]+')).Value)
foreach ($name in @("HcdRelativeMs", "HcdWaitYield", "HcdWaitEvent", "HcdWaitEventBounded", "hcdWaitDecide",
                       "hcdWaitSlice", "RdcuSvcSleep")) {
    $body = [regex]::Match($svcSource, ('(?ms)^(?:static )?\w+ ' + $name + '\([^;\n]+\)\n\{.*?^\}'))
    if (!$body.Success) { throw "xHCI waits: missing $name" }
    $waitSource += "`n" + $body.Value
}
foreach ($name in @("hcdSignalOnComplete", "HcdForwardStart")) {
    $body = [regex]::Match($xhciPnpSource, ('(?ms)^(?:static )?NTSTATUS (?:NTAPI )?' + $name + '\([^;]+?\)\n\{.*?^\}'))
    if (!$body.Success) { throw "xHCI waits: missing $name" }
    $waitSource += "`n" + $body.Value
}
$waitSource += "`n" + $coreDetachSlice.Value
foreach ($group in @(
    @{ Source = $xhciCtlSource; Names = @("HcdPowerGateLeave", "HcdPowerGateWorkerEnter", "hcdThreadStop") },
    @{ Source = $coreEnumSource; Names = @("hcdEnumTeardownDoneLocked", "hcdEnumDetach", "HcdEnumDetachBounded", "HcdEnumDrop") },
    @{ Source = $xhciRhSource; Names = @("hcdRhDetachChildren") }
)) {
    foreach ($name in $group.Names) {
        $body = [regex]::Match($group.Source, ('(?ms)^(?:static )?\w+ ' + $name + '\([^;]+?\)\n\{.*?^\}'))
        if (!$body.Success) { throw "xHCI waits: missing $name" }
        $waitSource += "`n" + $body.Value
    }
}
$tmrCall = $tmrWait.Groups[1].Value.Replace("&t->Event", "event")
$waitSource += "`nstatic void hcdTmrWaitCase(PKEVENT event)`n{`n    $tmrCall`n}`n"
[IO.File]::WriteAllLines((Join-Path $testDir "test_wsvc_wait.inc"),
    @($waitSource -split "`n"), [Text.Encoding]::ASCII)

# The forwarded-read worker, close walk and lifetime transitions.
$ehciDoor = [IO.File]::ReadAllText((Join-Path $stage "ehci\rdcu_ehci_door.c")).Replace("`r`n", "`n")
$hubTags = [regex]::Matches($ehciDoor, '(?m)^#define DOOR_(?:SEEN_\w+|K_\w+|FWD_TIMEOUT_MS)[^\n]*')
$hubWalk = [regex]::Match($ehciDoor, '(?ms)^static void DoorWalk\([^;\n]+\)\n\{.*?^\}')
$hubRead = [regex]::Match($ehciDoor, '(?ms)^typedef struct _DOOR_HUB_READ \{.*?(?=^/\* IRP_MJ_DEVICE_CONTROL)')
if ($hubTags.Count -ne 9 -or !$hubWalk.Success -or !$hubRead.Success) {
    throw "EHCI hub reads: expected the production definitions"
}
[IO.File]::WriteAllLines((Join-Path $testDir "test_ehci_hubread.inc"),
    @((($hubTags.Value -join "`n"), $hubWalk.Value, $hubRead.Value -join "`n") -split "`n"),
    [Text.Encoding]::ASCII)

# Keep the caller bodies intact, with the kernel boundary supplied by the host.
$ehciTree = [IO.File]::ReadAllText((Join-Path $Root "src\wdm\ehci\rdcu_ehci_tree.c")).Replace("`r`n", "`n")
$ehciUsbdi = [IO.File]::ReadAllText((Join-Path $Root "src\wdm\ehci\usbdi.c")).Replace("`r`n", "`n")
function Get-EhciBody([string]$Source, [string]$Name) {
    $body = [regex]::Match($Source, ('(?ms)^\w[^;\n]*\b' + $Name + '\([^;]*?\)\n\{.*?^\}'))
    if (!$body.Success) { throw "EHCI callers: missing $Name" }
    return $body.Value
}
[IO.File]::WriteAllLines((Join-Path $testDir "test_ehci_release.inc"),
    @(((Get-EhciBody $pnpSource "HcClose"), (Get-EhciBody $pnpSource "HcRelease") -join "`n") -split "`n"),
    [Text.Encoding]::ASCII)
$ehciOs = [IO.File]::ReadAllText((Join-Path $Root "src\wdm\ehci\rdcu_ehci_os.c")).Replace("`r`n", "`n")
$powerHeader = [regex]::Match($pnpSource, '(?ms)^#define EHCI_PCI_BUS_MASTER[^\n]+\n.*?^\} EHCI_POWER_HEADER;')
if (!$powerHeader.Success) { throw "EHCI power: missing PCI header definitions" }
$watchdog = @(
    foreach ($name in @("Isr", "IntSyncGate", "IntSync", "IntMaskLine", "IntDisconnect", "IntConnect", "IntCompletions",
                        "IntObserve", "IntBaseline", "IntRestoreLine", "IntWatch",
                        "PowerHeader", "ReadPowerHeader", "IntDropForDx", "PmState", "PowerAtStart",
                        "HeaderCheck", "IntRearmAfterDx", "IntReturnFromDx", "IntLineActive", "RdcuEhciPollAll", "IntWatchAll", "WorkAll",
                        "HcClose", "IntFinalMask", "HcStopCore", "HcStop", "HcSuspend", "HcResume", "HcRelease", "HcStart",
                        "RunSteps", "StopPresent", "WakeHandle")) {
        Get-EhciBody $pnpSource $name
    }
)
[IO.File]::WriteAllLines((Join-Path $testDir "test_ehci_notice.inc"),
    @((Get-EhciBody $ehciOs "RdcuSvcDeliveryPolled") -split "`n"), [Text.Encoding]::ASCII)
[IO.File]::WriteAllLines((Join-Path $testDir "test_ehci_watchdog.inc"),
    @(($watchdog -join "`n") -split "`n"), [Text.Encoding]::ASCII)
$config = [regex]::Match($ehciOs, '(?ms)^#define EHCI_MACHINE_KEY[^\n]*\n.*?^#define EHCI_SFR_VALUE')
if (!$config.Success) { throw "EHCI settings: missing registry reader definitions" }
$reader = $config.Value.Substring(0, $config.Length - "#define EHCI_SFR_VALUE".Length)
$reader = $reader.Replace("static ULONG EhciSmbusAnswer(ULONG Default);", "")
[IO.File]::WriteAllLines((Join-Path $testDir "test_ehci_config.inc"),
    @(($reader, (Get-EhciBody $ehciOs "RdcuEhciOsIrqPreference") -join "`n") -split "`n"),
    [Text.Encoding]::ASCII)
$callers = @(
    $powerHeader.Value
    foreach ($period in @("POLL_PERIOD_MS", "WORKER_PERIOD_MS")) {
        $define = [regex]::Match($pnpSource, ('(?m)^#define ' + $period + '\s+\d+$'))
        if (!$define.Success) { throw "EHCI callers: missing $period" }
        $define.Value
    }
    foreach ($name in @("RdcuEhciCoreEnter", "WdmRunInWorker", "Complete",
                        "PollTimerArm", "QuietWorkerWait", "WorkerThread",
                        "PowerDone", "StartNextAt", "PowerSuspend", "PowerResume",
                        "SysPassDown", "SysWork")) { Get-EhciBody $pnpSource $name }
    foreach ($name in @("DoorEnter", "DoorLeave", "RdcuEhciDoorControl")) { Get-EhciBody $ehciDoor $name }
    $pnpVersion = [regex]::Match($ehciTree, '(?m)^enum \{ PnpVersionUnread,[^\n]+')
    if (!$pnpVersion.Success) { throw "EHCI callers: missing PnP version classes" }
    $pnpVersion.Value
    foreach ($name in @("ReadPnpHasFinalRemove", "NodeDelete", "PassInvalidate", "PassDeleteDue",
                        "RdcuEhciTreeRelations", "RdcuEhciTreeDropChildren", "NodePnp",
                        "DeletedPnp", "DevPnp", "RdcuEhciTreePdoPnp", "RdcuEhciTreePdoPower")) { Get-EhciBody $ehciTree $name }
    Get-EhciBody $ehciUsbdi "JobWork"
)
$relations = [regex]::Match((Get-EhciBody $pnpSource "RootHubFdoPnp"),
    '(?ms)^    case IRP_MN_QUERY_DEVICE_RELATIONS:\n(.*?)(?=^    case )')
if (!$relations.Success) { throw "EHCI callers: missing root-hub BusRelations arm" }
$callers += "static NTSTATUS HubRelations(PRDCU_EHCI_EXT Ext, PIRP Irp)`n{`n" +
    "    PIO_STACK_LOCATION stack = IoGetCurrentIrpStackLocation(Irp);`n    NTSTATUS st;`n" +
    $relations.Groups[1].Value + "}"
[IO.File]::WriteAllLines((Join-Path $testDir "test_ehci_callers.inc"),
    @(($callers -join "`n") -split "`n"), [Text.Encoding]::ASCII)

if ($suites.Name -contains "test_cm_pdo_lifetime" -or $suites.Name -contains "test_cm_dma_close" -or
    $suites.Name -contains "test_cm_kept_work" -or $suites.Name -contains "test_coex") {
    function Get-CmBody([string]$Source, [string]$Name) {
        $body = [regex]::Match($Source, ('(?ms)^\w[^;\n]*\b' + $Name + '\([^;]*?\)\n\{.*?^\}'))
        if (!$body.Success) { throw "CM callers: missing $Name" }
        return $body.Value
    }
    $cmDir = Join-Path $Root "src\wdm\cm"
}
if ($suites.Name -contains "test_coex") {
    $cmReg = [IO.File]::ReadAllText((Join-Path $cmDir "rdcu_cm_reg.c")).Replace("`r`n", "`n")
    [IO.File]::WriteAllLines((Join-Path $testDir "test_coex_cm_page.inc"),
        @((Get-CmBody $cmReg "CmPageVersion") -split "`n"), [Text.Encoding]::ASCII)
}
if ($suites.Name -contains "test_cm_pdo_lifetime" -or $suites.Name -contains "test_cm_dma_close") {
    $cmNet = [IO.File]::ReadAllText((Join-Path $cmDir "rdcu_cm_net.c")).Replace("`r`n", "`n")
}
if ($suites.Name -contains "test_cm_kept_work") {
    $cmFilt = [IO.File]::ReadAllText((Join-Path $cmDir "rdcu_cm_filt.c")).Replace("`r`n", "`n")
    $cmWork = [regex]::Match($cmFilt,
        '(?ms)^#if defined\(_M_AMD64\)\nstatic VOID cmKeptWork\([^\n]*\)\n#else\nstatic VOID cmKeptWork\([^\n]*\)\n#endif\n\{.*?^\}')
    if (!$cmWork.Success) { throw "CM callers: missing cmKeptWork" }
    $keptBodies = @(
        Get-CmBody $cmFilt "cmKeptDestroy"
        $cmWork.Value
        Get-CmBody $cmFilt "cmKeptLast"
        Get-CmBody $cmFilt "CmKeptInit"
    )
    $cmReenum = [IO.File]::ReadAllText((Join-Path $cmDir "rdcu_cm_reenum.c")).Replace("`r`n", "`n")
    $keptBodies += '#if defined(_M_AMD64) && defined(XHCI_FLAVOUR_QEMU)'
    $keptBodies += Get-CmBody $cmReenum "CmKeptQemuInit"
    $keptBodies += Get-CmBody $cmReenum "cmChildCreate"
    $keptBodies += '#endif'
    [IO.File]::WriteAllLines((Join-Path $testDir "test_cm_kept_work.inc"),
        @(($keptBodies -join "`n") -split "`n"), [Text.Encoding]::ASCII)

    # Track the positive QEMU arm through nested architecture and other guards.
    # Check the test note, registry strings and every reference to the switches.
    foreach ($file in (Get-ChildItem -LiteralPath $cmDir -File | Where-Object { $_.Extension -in '.c', '.h', '.inf' })) {
        $guards = New-Object 'System.Collections.Generic.List[bool]'
        $source = [IO.File]::ReadAllText($file.FullName) -creplace '(?s)/\*.*?\*/|//[^\r\n]*', ''
        foreach ($line in ($source -split '\r?\n')) {
            if ($line -cmatch '^\s*#\s*if(?:n?def)?\b') {
                $guards.Add($line -cmatch '^\s*#\s*if\s+defined\(XHCI_FLAVOUR_QEMU\)(?:\s*&&\s*defined\(_M_AMD64\))?\s*$')
            } elseif ($line -cmatch '^\s*#\s*(?:else|elif)\b' -and $guards.Count -gt 0) {
                $guards[$guards.Count - 1] = $false
            } elseif ($line -cmatch '^\s*#\s*endif\b' -and $guards.Count -gt 0) {
                $guards.RemoveAt($guards.Count - 1)
            }
            if ($line -match 'Qemu(?:ForceQueuedRelease|FailWorkItemAlloc)|CmKeptQemuInit|cm\.kept\.switch' -and
                !$guards.Contains($true)) {
                throw "Kept-child test switch outside the QEMU guard in $($file.Name): $line"
            }
        }
    }
}
if ($suites.Name -contains "test_cm_dma_close") {
    # Exercise the driver bodies with fake WDM DMA operations and rundown.
    $cmPool = [IO.File]::ReadAllText((Join-Path $cmDir "rdcu_cm_pool.c")).Replace("`r`n", "`n")
    $cmThr = [IO.File]::ReadAllText((Join-Path $cmDir "rdcu_cm_thr.c")).Replace("`r`n", "`n")
    $cmNhi = [IO.File]::ReadAllText((Join-Path $cmDir "rdcu_cm_nhi.c")).Replace("`r`n", "`n")
    $cmEntry = [IO.File]::ReadAllText((Join-Path $cmDir "rdcu_cm_entry.c")).Replace("`r`n", "`n")
    $cmProof = [regex]::Match($cmThr,
        '(?m)^#define cmProofAdmits\([^\n]*\\$\n[^\n]*\\$\n[^\n]*[^\\\n]$')
    if (!$cmProof.Success) { throw "CM callers: missing cmProofAdmits" }
    $dmaBodies = @(
        $cmProof.Value
        foreach ($name in @("cmConfigRequest", "cmRetireRead", "CmCfgBusMasterRetire")) {
            Get-CmBody $cmThr $name
        }
        foreach ($name in @("CmDmaOpen", "cmDmaCommonBytes", "CmDmaCommonAlloc",
                            "CmDmaCommonFree")) { Get-CmBody $cmPool $name }
        foreach ($name in @("CmNetMemFree", "cmNetMemAlloc", "CmNetStopWork")) { Get-CmBody $cmNet $name }
        Get-CmBody $cmPool "CmDmaClose"
        foreach ($name in @("CmNhiStopWork", "cmNhiStop", "CmNhiPnp")) { Get-CmBody $cmNhi $name }
        Get-CmBody $cmEntry "cmUnload"
    )
    [IO.File]::WriteAllLines((Join-Path $testDir "test_cm_dma_close.inc"),
        @(($dmaBodies -join "`n") -split "`n"), [Text.Encoding]::ASCII)
}
if ($suites.Name -contains "test_cm_pdo_lifetime") {
    $cmEntry = [IO.File]::ReadAllText((Join-Path $cmDir "rdcu_cm_entry.c")).Replace("`r`n", "`n")
    $cmPlatform = (Get-CmBody $cmEntry "cmRead9xPlatform").Replace("#if defined(_X86_)", "#if !defined(_WIN64)")
    [IO.File]::WriteAllLines((Join-Path $testDir "test_cm_9x_platform.inc"),
        @($cmPlatform -split "`n"), [Text.Encoding]::ASCII)
    $cmNvLinkOs = [IO.File]::ReadAllText((Join-Path $cmDir "rdcu_cm_nvlinkos.c")).Replace("`r`n", "`n")
    $cmHasHost = Get-CmBody $cmNvLinkOs "CmVmmHasHost"
    $asm = [regex]::Match($cmHasHost, '(?ms)^    __asm \{.*?^    \}')
    if (!$asm.Success) { throw "CM callers: missing Get_DDB dynalink" }
    $cmHasHost = $cmHasHost.Replace($asm.Value, '    ddb = FakeGetDdb(thunk, name);')
    [IO.File]::WriteAllLines((Join-Path $testDir "test_cm_vmm_host.inc"),
        @($cmHasHost -split "`n"), [Text.Encoding]::ASCII)
    # Stage the live CM callers, including the PDO START and REMOVE dispatch.
    $cmHeader = [IO.File]::ReadAllText((Join-Path $cmDir "rdcu_cm_net.h"))
    $cmTags = [regex]::Matches($cmNet, '(?m)^#define CM_NET_REL_\w+[^\n]*')
    $cmApplyWait = [regex]::Match($cmHeader, '(?m)^#define CM_NET_ACK_MS[ 	]+[0-9]+UL')
    $cmNhi = [IO.File]::ReadAllText((Join-Path $cmDir "rdcu_cm_nhi.c")).Replace("`r`n", "`n")
    $cmWait = [regex]::Match($cmHeader, '(?m)^#define CM_NET_REF_WAIT_MS[ \t]+[0-9]+UL')
    $cmRetry = [regex]::Match($cmHeader, '(?m)^#define CM_NET_MBOX_RETRY_MS[ 	]+[0-9]+UL')
    $cmReportLimit = [regex]::Match($cmHeader, '(?m)^#define CM_NET_MBOX_REPORT_LIMIT[ 	]+[0-9]+UL')
    $cmPnp = Get-CmBody $cmNet "CmNetPdoPnp"
    $cmStart = [regex]::Match($cmPnp, '(?ms)^NTSTATUS .*?(?=^    case IRP_MN_QUERY_STOP_DEVICE:)')
    $cmStop = [regex]::Match($cmPnp, '(?ms)^    case IRP_MN_QUERY_STOP_DEVICE:.*?(?=^    case IRP_MN_REMOVE_DEVICE:)')
    $cmQuery = [regex]::Match($cmPnp, '(?ms)^    case IRP_MN_QUERY_INTERFACE:.*?(?=^    case IRP_MN_QUERY_PNP_DEVICE_STATE:)')
    $cmRemove = [regex]::Match($cmPnp, '(?ms)^    case IRP_MN_REMOVE_DEVICE:\n.*?(?=^    case IRP_MN_QUERY_ID:)')
    $cmCaps = [regex]::Match($cmPnp, '(?ms)^    case IRP_MN_QUERY_CAPABILITIES:\n.*?(?=^    case IRP_MN_QUERY_INTERFACE:)')
    if ($cmTags.Count -ne 4 -or !$cmApplyWait.Success -or !$cmWait.Success -or !$cmRetry.Success -or !$cmReportLimit.Success -or
        !$cmStart.Success -or !$cmStop.Success -or !$cmRemove.Success -or
        !$cmCaps.Success -or !$cmQuery.Success) {
        throw "CM callers: missing PDO relations, rundown, retry or PnP definitions"
    }
    $cmOwner = [regex]::Match($cmNet, '(?m)^enum \{ CM_NET_OPEN_INTERFACE[^\n]+')
    $cmGuid = [regex]::Match($cmNet, '(?m)^static const GUID cmNetGuid = XHCI_CM_NET_GUID_INIT;')
    if (!$cmOwner.Success -or !$cmGuid.Success) {
        throw "CM callers: missing session ownership or interface definitions"
    }
    $cmThr = [IO.File]::ReadAllText((Join-Path $cmDir "rdcu_cm_thr.c")).Replace("`r`n", "`n")
    $netCmIf = [IO.File]::ReadAllText((Join-Path $Root "src\wdm\net\rdcu_net_cmif.c")).Replace("`r`n", "`n")
    $cmQryOs = [IO.File]::ReadAllText((Join-Path $cmDir "rdcu_cm_qryos.c")).Replace("`r`n", "`n")
    # Exercise the diagnostic endpoint's admission before the rest of
    # CmQueryOpen, which requires the NHI's diagnostics and status tables.
    $cmQueryOpenGuard = [regex]::Match((Get-CmBody $cmQryOs "CmQueryOpen"),
        '(?m)^    if \([^\n]+\) \{\n        return;\n    \}')
    if (!$cmQueryOpenGuard.Success) { throw "CM callers: missing diagnostic query device guard" }
    $tbtXdp = [IO.File]::ReadAllText((Join-Path $cmTo "tbt_xdp.c")).Replace("`r`n", "`n")
    $cmCallers = @(
        Get-CmBody $tbtXdp "tbtBitSwap16"
        Get-CmBody $tbtXdp "TbtNetMacFromUuid"
        $cmOwner.Value
        $cmGuid.Value
        $cmTags.Value
        $cmWait.Value
        $cmApplyWait.Value
        $cmRetry.Value
        Get-CmBody $cmNet "cmNetDsn"
        Get-CmBody $cmNet "cmNetStartSerial"
        Get-CmBody $cmNet "CmNetBindOps"
        Get-CmBody $cmNet "CmNetPass"
        Get-CmBody $cmNet "CmNetApplyRequest"
        Get-CmBody $cmNet "CmNetAck"
        Get-CmBody $cmNhi "CmNhiNetWork"
        $cmReportLimit.Value
        "#define CM_NET_NO_ORDINAL 0xFFFFFFFFUL"
        foreach ($name in @("cmNetFinalRemove", "cmNetRelationHas", "cmNetCompleteRelations",
                            "CmNetInit", "cmNetHosted", "CmNetOrdinalInit", "CmNetOrdinalTake",
                            "CmNetOrdinalRelease", "cmNetName", "cmNetUnlink", "cmNetCapabilities",
                            "cmNetPdoCreate", "cmNetPdoEnsure", "cmNetReportReady", "CmNetStarted",
                            "cmNetIsGuid", "cmNetApply", "cmNetPdoCurrent", "cmNetCbEnter",
                            "cmNetCbLeave", "cmNetWaitCallbacks",
                            "cmNetOpenImpl", "cmNetBeginClose",
                            "cmNetDrainClose", "cmNetCloseNhi", "cmNetPdoRevoke",
                            "cmNetOpen", "cmNetClose", "cmNetRef", "cmNetDeref", "cmNetQueryInfo",
                            "cmNetTxReserve", "cmNetTxCommit", "cmNetFill", "cmNetAcquireTable", "CmNetPdoOther",
                            "cmNetQueryInterface", "cmNetServicePass", "cmNetRefsGone",
                            "cmNetDelete", "cmNetReapRetired", "cmNetOrphan", "CmNetRemove",
                            "CmNetBusRelations")) {
            (Get-CmBody $cmNet $name).Replace("#if defined(_X86_)", "#if !defined(_WIN64)")
        }
        '#if !defined(_WIN64)'
        foreach ($name in @("cmNetPin",
                            "cmNetMboxLookup", "cmNetMboxOpen", "cmNetMboxClose",
                            "cmNetMboxWithdraw", "cmNetMboxReport", "cmNetMboxWork",
                            "CmNetMboxActive", "CmNetMboxWork", "CmNetMboxStop")) {
            (Get-CmBody $cmNet $name).Replace("#if defined(_X86_)", "#if !defined(_WIN64)")
        }
        (Get-CmBody $cmThr "cmThrMboxWait").Replace("#if defined(_X86_)", "#if !defined(_WIN64)")
        '#endif'
        $cmStart.Value.Replace("    PWCHAR text;`n", "").Replace("    PDEVICE_RELATIONS rel;`n", "").Replace("#if defined(_X86_)", "#if !defined(_WIN64)")
        $cmStop.Value
        $cmRemove.Value
        $cmCaps.Value
        $cmQuery.Value
        "    default: return STATUS_NOT_SUPPORTED;`n    }`n}"
        Get-CmBody $netCmIf "netCmIfZero"
        Get-CmBody $netCmIf "NetCmIfAcquire"
        "static VOID CmQueryOpen(PCM_NHI nhi)`n{"
        $cmQueryOpenGuard.Value
        "    QueryCreateAttempts++;`n}"
    )
    [IO.File]::WriteAllLines((Join-Path $testDir "test_cm_pdo_lifetime.inc"),
        @(($cmCallers -join "`n") -split "`n"), [Text.Encoding]::ASCII)
}
$eventWait = [regex]::Match($ehciOs, '(?ms)^RDCU_U32 RdcuSvcEventWait\([^;\n]+\)\n\{.*?^\}')
if (!$eventWait.Success) { throw "EHCI transfer wait: expected the production definition" }
[IO.File]::WriteAllLines((Join-Path $testDir "test_ehci_eventwait.inc"),
    @($eventWait.Value -split "`n"), [Text.Encoding]::ASCII)

if ($CheckStage) {
    $absent = 0
    foreach ($s in $suites) {
        Write-Host ("row: {0} {1}" -f $s.Name, $s.Src)
        foreach ($tok in @($s.Src -split "\s+" | Where-Object { $_ -ne "" }) + @($s["Resource"] | Where-Object { $_ })) {
            $rel = $tok
            if ($tok -like "/I*") { $rel = $tok.Substring(2) } elseif ($tok -like "/*") { continue }
            if (-not (Test-Path -LiteralPath (Join-Path $testDir $rel))) { Write-Host ("missing: {0} {1}" -f $s.Name, $tok); $absent++ }
        }
    }
    Write-Host ("staged: {0} suites, {1} missing" -f @($suites).Count, $absent)
    if ($absent -ne 0) { exit 1 }
    exit 0
}

$legs = @()
foreach ($s in $suites) {
    $flags = if ($s.ContainsKey("WindowsHeaders") -and $s.WindowsHeaders) { "" } else { "/Za" }
    if ($s["Optimize"]) { $flags += " /O2" }
    if (!$s["Amd64Only"]) { $legs += @{ Suite = $s; Name = $s.Name; Tool = "msvc6"; Flags = $flags } }
    if ($s["Amd64"] -or $s["Amd64Only"]) { $legs += @{ Suite = $s; Name = "$($s.Name)-amd64"; Tool = "wdk71"; Flags = "" } }
}

# One leg (a suite on one toolchain) is built, run and read in its own runspace, so the independent legs
# run side by side (-Jobs; 1 is the old one-at-a-time order). A leg writes through Write-Host as it always
# did; its lines are collected from the runspace's information stream and printed here in leg order, so
# the output is the same whatever the number of jobs. A leg returns its own failed and skipped counts.
$legBlock = {
    param($l, $ctx)
    $ErrorActionPreference = "Stop"
    Set-StrictMode -Version 2.0
    if (-not (Get-Command Test-TestReuse -ErrorAction SilentlyContinue)) {
        Import-Module $ctx.CommonModule -Force
        Import-Module $ctx.ProgramsModule -Force
        . $ctx.CacheScript
    }
    $kits = $ctx.Kits
    $testDir = $ctx.TestDir
    $cache = $ctx.Cache
    $python = $ctx.Python
    $Rebuild = $ctx.Rebuild
    $hasClassHeaders = $ctx.HasClassHeaders
    $legRes = [pscustomobject]@{ Name = $l.Name; Failed = $false; Skipped = 0; Seconds = 0.0 }
    $legWatch = [Diagnostics.Stopwatch]::StartNew()
    try {
        $s = $l.Suite
        Write-Step "host suite $($l.Name)"
        if ($s["RequiresClass"] -and !$hasClassHeaders) {
            Write-Host "SKIP $($l.Name): no function-driver class headers (-ClassDir)"
            $legRes.Skipped++
            return $legRes
        }
        if ($l.Tool -ne "msvc6") {
            $why = Test-ToolKit $kits $l.Tool
            if ($null -ne $why) { Write-Err "$($l.Name): $why"; $legRes.Failed = $true; return $legRes }
        }
        $obj = Join-Path $testDir "obj-$($l.Name)"
        [void](New-Item -ItemType Directory -Path $obj -Force)
        $headerFlags = "/DXHCI_HOST_TEST"
        $kitIncludes = @()
        if ($s["KernelHeaders"]) {
            if ($l.Tool -eq "msvc6") {
                $kitIncludes = @((Join-Path $ctx.Ddk "inc"), (Join-Path $ctx.Ddk "inc\ddk"))
                $headerFlags = "/D_X86_=1 /Di386=1"
            } else {
                $kitIncludes = @(Join-Path $kits.Wdk "inc\ddk")
                $headerFlags = "/D_AMD64_=1"
            }
            $headerFlags += " /Zp8 " + (($kitIncludes | ForEach-Object { '/I"' + $_ + '"' }) -join " ")
        }
        $cmd = "cl /nologo /W3 /WX $($l.Flags) $headerFlags /Fe""$obj\$($l.Name).exe"" /Fo""$obj\\"" $($s.Src)"
        $cexe = Join-Path $cache "$($l.Name).exe"
        $toks = @($s.Src -split "\s+" | Where-Object { $_ -ne "" })
        $resource = $s["Resource"]
        # A suite with extra resources includes host-test.rc in its own script
        # so the MSVC 6 link receives both resources in a single .res file.
        $rc = if ($resource) { $resource[0] } else { "host-test.rc" }
        $res = Join-Path $obj "$($l.Name).res"
        $resourceCmd = "rc /fo""$res"" $rc"
        $cmd += " ""$res"""
        if ($l.Tool -eq "wdk71") { $cmd += " /link /MANIFEST:NO" }
        $cc = if ($l.Tool -eq "msvc6") { "$($kits.Msvc6)\VC98\Bin\cl.exe" } else { "$($kits.Wdk)\bin\x86\amd64\cl.exe" }
        # The compiler runs in a child cmd with the toolchain's own PATH, INCLUDE
        # and LIB (Invoke-ToolCmd), so its stamp is of that environment.
        $te = Get-ToolEnvTable $kits $l.Tool
        $inputs = @($toks | Where-Object { $_ -notlike "/*" }) + @("host-test.rc", "host-test.manifest")
        if ($resource) { $inputs += $resource }
        # A stamp lists the stage folder when an include is found nowhere; a running suite may create and remove
        # files there. Stamps share the lock (read), a run holds it alone (write), so no stamp sees a run's files.
        $ctx.Lock.EnterReadLock()
        try {
            $stamp = Get-TestStamp $cc @($inputs | ForEach-Object { Join-Path $testDir $_ }) `
                ($kitIncludes + @($toks | Where-Object { $_ -like "/I*" } | ForEach-Object { Join-Path $testDir $_.Substring(2) })) `
                "$($kits.Msvc6)|$($kits.Wdk)|$resourceCmd|$cmd" -ToolDirs $te.ToolDirs -Environment $te.Vars -WorkDir $testDir
        } finally {
            $ctx.Lock.ExitReadLock()
        }
        # The cached image's lock, taken by the reuse check, is held through the
        # build, the run, the move into the cache and the stamp, so the image built
        # or checked is the one run, and let go on every path, a throw included.
        try {
            $buildLog = if ($env:RDCU_RELEASE_BUILD -eq "1") { "$cexe.log" } else { "" }
            $reuse = Test-TestReuse $cexe $stamp -Log $buildLog -Rebuild:$Rebuild -Hold
            $r = @{ Code = 0; Output = @() }
            $since = [DateTime]::UtcNow
            if (-not $reuse) {
                $r = Invoke-ToolCmd $kits $l.Tool $testDir $resourceCmd -ScriptDir $obj -TempDir (Join-Path $obj "tmp")
                $compileOutput = @($r.Output)
                if ($r.Code -eq 0) {
                    $r = Invoke-ToolCmd $kits $l.Tool $testDir $cmd -ScriptDir $obj -TempDir (Join-Path $obj "tmp")
                    $compileOutput += @($r.Output)
                }
                if ($buildLog) { [IO.File]::WriteAllLines($buildLog, [string[]]$compileOutput) }
            }
            if ($buildLog) { Get-Content -LiteralPath $buildLog | Write-Host }
            $exe = if ($reuse) { $cexe } else { Join-Path $obj "$($l.Name).exe" }
            # An image this build did not make (a failed build that could not
            # replace an older one) is a failed build.
            if (-not $reuse -and -not (Test-TestBuilt $exe $since $r.Code)) {
                Write-Err "$($l.Name): does not build: $(Get-FirstError $r.Output)"
                $legRes.Failed = $true
                return $legRes
            }
            # Check fresh and cached images before either can reach Windows' loader.
            $manifestCheck = & $python -I -B (Join-Path $ctx.TestsDir "host\check_test_manifest.py") $exe 2>&1
            if ($LASTEXITCODE -ne 0) {
                Write-Err "$($l.Name): refusing to run: $manifestCheck"
                $legRes.Failed = $true
                return $legRes
            }
            # Run from the suite's own folder: a suite that reads a file of the
            # tree (test_silreg, the package's list) names it relative to the stage.
            $ctx.Lock.EnterWriteLock()
            try {
                Push-Location -LiteralPath $testDir
                try {
                    $out = & $exe 2>&1 | ForEach-Object { "$_" }
                    $code = $LASTEXITCODE
                } finally {
                    Pop-Location
                }
            } finally {
                $ctx.Lock.ExitWriteLock()
            }
            # No image is left under out\: the import check reads every binary
            # there, and a suite has no list. A built image is moved to
            # obj\testcache with its stamp, to be run from there when its inputs
            # are unchanged.
            if (-not $reuse) {
                [void](New-Item -ItemType Directory -Path (Split-Path -Parent $cexe) -Force)
                Move-Item -LiteralPath $exe -Destination $cexe -Force
                Set-TestStamp $cexe $stamp $since $r.Code -Log $buildLog -Hold
            }
        } finally {
            Exit-TestLock $cexe
        }
        $verdict = @($out | Where-Object { $_ -match "\d+ checks, \d+ failures" })
        $fails = @($out | Where-Object { $_ -match "^\s*FAIL" })
        foreach ($f in $fails) { Write-Host $f }
        foreach ($note in @($out | Where-Object { $_ -match "^SKIP |^Pinned UAS INF:" })) {
            if ($note -match "^SKIP ") { $legRes.Skipped++ }
            Write-Host $note
        }
        if ($verdict.Count -eq 0) {
            Write-Err "$($l.Name): ran (exit $code) and printed no result line"
            $legRes.Failed = $true
        } elseif ($code -ne 0 -or $verdict[-1] -notmatch " 0 failures") {
            Write-Err "$($l.Name): $($verdict[-1].Trim()) (exit $code)"
            $legRes.Failed = $true
        } else {
            Write-Ok "$($l.Name): $($verdict[-1].Trim())"
        }
    } finally {
        $legRes.Seconds = $legWatch.Elapsed.TotalSeconds
    }
    return $legRes
}

$ctx = @{
    Ddk = if ($env:RDCU_W2KDDK) { $env:RDCU_W2KDDK } else { Join-Path $Root "tools\ntddk" }
    CommonModule = (Join-Path $scripts "common.psm1"); ProgramsModule = (Join-Path $scripts "build-programs.psm1")
    CacheScript = (Join-Path $PSScriptRoot "testcache.ps1"); Kits = $kits; TestDir = $testDir; Cache = $cache
    Python = $python; Rebuild = [bool]$Rebuild; HasClassHeaders = [bool]$hasClassHeaders; TestsDir = $PSScriptRoot
    Lock = (New-Object System.Threading.ReaderWriterLockSlim)
}
if ($Jobs -le 0) {
    $Jobs = [Math]::Max(2, [Math]::Min(10, [int]([Environment]::ProcessorCount / 3)))
}
Wait-ReleaseGateTests
$failed = 0
$skipped = 0
if ($Suite -eq "") {
    & $python -B $iconCheck $Root
    if ($LASTEXITCODE -ne 0) { $failed = 1 }
    . (Join-Path $Root "scripts\driverver.ps1")
    $trustSource = [IO.File]::ReadAllText((Join-Path $Root "src\installer\rdcu_inst_eng.c"))
    $trustFaults = @(Test-InstallerClassTrustPins $trustSource (Get-ClassReleaseFiles $script:ClassReleasePin))
    if ($trustFaults.Count) {
        foreach ($fault in $trustFaults) { Write-Err $fault }
        $failed = 1
    } else {
        Write-Host "Installer trust digests match the function-driver release inventory."
    }
    try {
        & (Join-Path $Root "tests\host\check_wizard_resources.ps1") $Root
        & (Join-Path $Root "tests\host\check_wizard_sheet_sizes.ps1") $Root
    } catch {
        Write-Err "wizard source check: $_"
        $failed = 1
    }

    try {
        & (Join-Path $Root "tests\host\check_release_metadata.ps1") -WorkDir $testDir -CoreDir $CoreDir -Msvc6 $kits.Msvc6 -Wdk $kits.Wdk
    } catch {
        Write-Err "release metadata fixture: $_"
        $failed = 1
    }

    try {
        & (Join-Path $Root "tests\host\check_release_files.ps1") -WorkDir $testDir
    } catch {
        Write-Err "release files fixture: $_"
        $failed = 1
    }
}


if ($Suite -eq "" -or $Suite -eq "test_m4gate") {
    . (Join-Path $scripts "altpar.ps1")
    $resolverScript = Join-Path $Root "tests\test-m4resolve.py"
    $resolverScratch = Join-Path $testDir "m4resolve"
    $resolverArgs = @("-B", "-I", $resolverScript, "--msvc6", $kits.Msvc6, "--core", $CoreDir)
    & $python @resolverArgs --scratch (Join-Path $resolverScratch "original")
    if ($LASTEXITCODE -ne 0) {
        Write-Err "test_m4resolve failed"
        $failed = 1
    } else {
        $copies = @("filter-always-on", "filter-always-off", "allow-major-5",
                    "ignore-names", "ignore-system-class", "always-share",
                    "never-exclusive", "exclusive-major-5", "ignore-version",
                    "ignore-affinity", "ignore-active", "ignore-processor",
                    "flags-always-set", "literal-cap", "bypass-options")
        $caught = Invoke-AlteredCopies -Items $copies -Jobs $Jobs -WorkDir $resolverScratch -Body {
            param($copy)
            & $python @resolverArgs --scratch (Join-Path $resolverScratch $copy) --altered $copy |
                ForEach-Object { Write-Host $_ }
            return ($LASTEXITCODE -eq 0)
        }
        $count = @($caught | Where-Object { $_ }).Count
        Write-Host "test_m4resolve altered copies: $count of $($copies.Count) caught"
        if ($count -ne $copies.Count) { $failed = 1 }
    }
}

# The legs start after the fixture checks above: those change TMP and the working folder for the process,
# which a leg's compiler would inherit.
$wallWatch = [Diagnostics.Stopwatch]::StartNew()
$pool = [runspacefactory]::CreateRunspacePool(1, $Jobs)
$pool.Open()
$handles = @()
foreach ($l in $legs) {
    $ps = [powershell]::Create()
    $ps.RunspacePool = $pool
    [void]$ps.AddScript($legBlock.ToString()).AddArgument($l).AddArgument($ctx)
    $handles += @{ Name = $l.Name; PS = $ps; Result = $ps.BeginInvoke() }
}

$timing = @()
foreach ($h in $handles) {
    $leg = $null
    try {
        $leg = @($h.PS.EndInvoke($h.Result) | Where-Object { $_ -is [pscustomobject] -and $_.PSObject.Properties["Seconds"] })[-1]
    } catch {
        Write-Step "host suite $($h.Name)"
        Write-Err "$($h.Name): the leg stopped: $($_.Exception.InnerException)"
        $failed = 1
    }
    foreach ($rec in $h.PS.Streams.Information) { Write-Host "$($rec.MessageData)" }
    foreach ($err in $h.PS.Streams.Error) { Write-Host "ERROR: $($h.Name): $err"; $failed = 1 }
    if ($null -ne $leg) {
        if ($leg.Failed) { $failed = 1 }
        $skipped += $leg.Skipped
        $timing += ("{0,8:N1}  {1}" -f $leg.Seconds, $leg.Name)
    }
    $h.PS.Dispose()
}
$pool.Close()
$pool.Dispose()
# The per-suite timing log: wall seconds of each leg, and the run's wall time against the legs' sum. It is a
# separate file; the printed output carries no time, so it is the same on every run.
$timingLog = if ($TimingLog -ne "") { $TimingLog } else { Join-Path (Split-Path -Parent $stage) "host-timing.txt" }
$sum = ($timing | ForEach-Object { [double]($_.Substring(0, 8)) } | Measure-Object -Sum).Sum
$timing = @("jobs $Jobs; legs $($handles.Count); wall $([Math]::Round($wallWatch.Elapsed.TotalSeconds, 1)) s; sum of legs $([Math]::Round($sum, 1)) s") + @($timing | Sort-Object -Descending)
[IO.File]::WriteAllLines($timingLog, [string[]]$timing, [Text.Encoding]::ASCII)
Write-Host "timing log: $timingLog"

Write-Host "$skipped host cases skipped."
if ($failed) { exit 1 }
exit 0
