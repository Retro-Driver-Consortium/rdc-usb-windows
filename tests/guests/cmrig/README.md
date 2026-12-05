# tests/guests/cmrig

Readings of the connection manager `rdcucm.sys` (`src/wdm/cm`) on usb4-emu's Thunderbolt host model, one leg to a run: the image of the branch under test installed by hand on a q35 guest, the driver's log read from the emulator's debug console and the device tree read from the guest. They are the legs L1 to L6 of task 2.12 (design record 0025, section 9, stage 5): the driver asks the platform by fact, and each leg shows which kernel it took (`cm.plat.facts`) and that its paths on that system still ran. Every run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done"). Python 3, standard library only; the emulator, its launcher and the guests' bases are the user's own and are passed as arguments, never named here.

| File | What it does |
|---|---|
| `run_cm.py` | One leg: the medium (the image, its INFs, the guest tool and the leg scripts), the guest started from the q35 launcher's own command line (its `-DryRun`, started as this process's child so that a queue's kill reaches it), the starts of the leg, the host's plug and pull of the enclosure, the record `result.json`. Exit 0 PASS, 2 FAIL or INCOMPLETE, 3 the rig itself failed |
| `cm_eval.py` | The checks and the verdict, pure: what each leg expects and from which record of the log or line of the guest it is read |
| `test_cm_eval.py` | The host self-test of the checks, of the INF's two log values, of the medium and of the guest scripts' markers (`python test_cm_eval.py`) |
| `test_nvchk.py` | The host self-test of the NVCHK attempt tokens (each attempt's begin and end lines carry its own token, so a late end of an earlier attempt neither ends the retry's wait nor ends the step the judge reads) and of a leg whose QEMU ended, which is judged on what was captured and fails cleanly (`python test_nvchk.py`) |
| `guest/CMLEG.CMD` | The NT legs' steps in the guest: `inst` (the controller by Have Disk, its four switch ports by Update), `instasm` (the same on the ASM4242 host), `tree TAG` (the device tree and the controller's own report on COM1), `off` |
| `guest/CMLEG9.BAT` | The 98 SE and ME legs' steps: `copy` (the INF and image staged, the INF into the system's INF folder), `snap` (the configuration manager's devnodes on COM1), `snapu TAG` (the same with the tag in its markers), `off` |

## What a leg is

| Leg | System | Expects |
|---|---|---|
| L1 | XP SP3 x86 | `cm.plat.facts=00080202` (answer NT, form NT, selector 0x0008); the start bound (`cm.bind` 0, `cm.driver-ready`); the controller at problem 0; a device behind the tunnel appears when the enclosure is plugged (absent in the tree before, listed after); a child filter started (`cm.chain.start`) |
| L2 | 7 SP1 x86 | The same facts; the drive appears and is pulled; no `cm.kept.pdo` (the kept child is 8.1's alone; an address record, so the leg reads at log level 4) |
| L3 | 98 SE | `cm.plat.facts=00280101` (answer VMM, form VMM, selector 0x0028); the start bound as above and the devnodes read; the NHI role alone: no filter record |
| L4 | ME | As L3 |
| L5 | 2000 SP4 x86 | As L1 (the 2000 gates read the shared data page: 5.0) |
| L7 | Vista SP2 x86 | As L2 (level 4); the consent is Continue (`alt-c`) |
| L8 | 8 x86 | As L2 at level 2 (no kept-child check: the kept child is 8.1's); the elevated prompt from the Win+X menu |
| L9 | 8.1 x86 | As L8 |
| L10 | 10 x86 | As L8; the elevated line from the Run box with Ctrl+Shift+Enter |
| L11 | 7 SP1 x64 | As L2, on the signed package's qemu flavour (`--images` holds `amd64\cm` as the package's `nt-x64\cm` and `amd64\rdcutest.cer`; `--rdcudev` the amd64 tool): the certificate added to Root and TrustedPublisher, the INFs as signed (`rdcucmf.inx` put back as `rdcucmf.inf`), the log's two values under `Services\RdcUsb`; no NVMe step |
| L12 | 10 x64 | As L11 with L10's way to the elevated line, and the NVMe step on Windows' own stornvme |
| L6 | NT 4.0 under rdc-winwdm's `WDMHOST.SYS` | Not queueable: there is no q35 base of NT 4.0, and the launcher gives a usb4-emu NHI only to the q35 bases (`cm_eval.NOT_QUEUEABLE`) |

The expected strings are the ones the driver writes: `cm.start`, `cm.plat.facts` and `cm.cfg.ids` in `cmNhiStart` (`src/wdm/cm/rdcu_cm_nhi.c`), `cm.bind`, `cm.driver-ready` and `cm.failed` in the bind, `cm.chain.start` in `CmRegChainNote` (`rdcu_cm_reenum.c`, written when a child filter's start completed with success, `rdcu_cm_filt.c`), `cm.chain.attach` (`rdcu_cm_reenum.c`), `cm.chain.bind` (`rdcu_cm_nhi.c`) and the address records `cm.chain.attach.pdo`, `cm.chain.id.pdo` and `cm.kept.pdo` (level 4 alone); a record is `label=XXXXXXXX` (rdc-usb-core's `XhciLogAppend`). `cm.plat.facts` is `RdcuPlatFacts` (`src/wdm/rdcuplat.h`). The controller is read from `cm.cfg.ids` (the configuration space's id word, `15BF8086`), not from `cm.nhi.vendor` and `cm.nhi.device`, which are 0 on 98 SE and ME: the role is chosen there with no ids read (`cmAddDevice`). A check that an absence holds (no `cm.failed`, no kept child, no filter on 98) is judged only on a capture the ring's own `flush.dropped` and `flush.truncated` say lost nothing; otherwise it is not read. A device tree counts only when read whole: both markers, the tool's own exit code 0, and the controller listed.

For a 98 SE or ME no-interrupt start, `cm.reenum.9x.noirq.timeout` marks an ACTIVE function whose attempt reached its deadline. The value carries its PCI BDF in bits 31:16, FAILED (`06`) in bits 15:8 and TIMEOUT (`0C`) in bits 7:0. Other ACTIVE failures use `cm.reenum.9x.noirq.refused` with the same layout and their own reason.

Three things a leg cannot read, and the verdict does not pretend to. The two gates of 2000 and XP (`CmReadIrqGate`, `CmReadBreqGate`, which read the shared data page) leave no record at this topology (the stage's note says what was seen), so they are not judged, and the only trace is the filter role's records, since the bridge gate is one of `CmRolePlace`'s inputs (`cmAddDevice`, `rdcu_cm_entry.c`). The resident object of 98 SE and ME (`cmResidentCreate`) is unnamed and has no record: only the start of the controller that came after it is read. A leg at log level 2 cannot show that the kept child is absent (its record is an address record, level 4 alone), so only L2 asks it, and only once an address record of another kind (an attach's or an id's) shows that the level took.

A prepared kept child records `cm.kept.made` before attach. On amd64, a
work-item allocation refusal records `cm.kept.allocfail` before the
unattached device is deleted. For kept-child destruction, the inline path
records `cm.kept.final`. The queued path records `cm.kept.queued` before
submission, then `cm.kept.work` and `cm.kept.final` in the worker.
For an amd64 QEMU-flavour kept-child run, set the REG_DWORD values under
`HKLM\System\CurrentControlSet\Services\RdcUsb` before the driver loads.
`RdcUsbCmQemuForceQueuedRelease=1` exercises that queued sequence at
PASSIVE_LEVEL. `RdcUsbCmQemuFailWorkItemAlloc=N` exercises
`cm.kept.allocfail` on the first N new PDO preparations under an active
tunnel port, before attachment. `cm.kept.switch` precedes the allocation
decision and reports the force-queue flag in bit 31 and the pending refusal
count's low 16 bits in bits 15:0. Before a log domain is available the image
writes the same label and value to port 0xE9 as `cm.kept.switch 0xXXXXXXXX`.

## The USB4 software-CM legs (issues 17, 18 and 19)

These legs read the software-CM route (the driver's USB4 profile).
`-Usb4 asm4242 -Enc orico` gives the
ASM4242 host model and the ORICO enclosure model (the ASM2464's own two-level
switch, `1B21:2463`, with the emulator's NVMe `1B36:0010` behind it). The leg
boots with the tunnel port empty and hot-adds the enclosure over QMP after the
desktop (`device_add` of the launcher's `enc:` line). The re-plug legs then
pull the enclosure and plug it in again (issue 18's re-open).

| Leg | System | Expects |
|---|---|---|
| x17chain | 98 SE | `cm.hw.profile` 5 (the USB4 software CM; `cm.profile` is 0 on 9x); `cm.bridge.numbering` on and found; in the plug phase `cm.brnum.9x.outcome` done (the chain numbered), `cm.brnum.9x.win-outcome` done (every window written), `cm.brnum.9x.irq` done and `cm.brnum.9x.irq-counts` with a function given the line at the plug (the initial assignment); in the re-plug phase a numbering outcome done or re-opened (outcome 12) for the same tunnel port, its windows and its interrupt (written or kept); the ASM2464 switch and the NVMe in the devnodes at the plug, the switch back after the re-plug |
| x17w2k | 2000 SP4 x86 (Standard PC) | `cm.profile` 5; the child filter's interrupt addition (`cm.chain.irq` or `cm.chain.irq.filter`), with no refusal/allocation-failure record for that function and a matching `cm.chain.irq.start.stripped` where the start is exercised; the NHI at problem 0 and the NVMe appearing after the plug; over the re-plug, the removal and re-add done, a whole `replug` tree with the chain and the NVMe, and the interrupt added again for that phase's NVMe BDF, with the same refusal and stripping checks |
| x18place | 98 SE q35 TCG | `--case alignment` checks largest-first placement against the pre-plug tunnel aperture. `budget` and `budget-dsp` check the rounded child window beside a 16 KiB bridge BAR on the USP or DSP. |
| x18reopen | 98 SE q35 TCG | `--case overlap`, `hide`, `active`, `norestore` or `idswap` selects overlapping retained bus ranges, 600 ms of hidden endpoints, a retained active DSP BAR, a skipped BAR restore or an identity change during decode pause. The cable is pulled and inserted through QMP. |

## The NVMe-driver legs on 98 SE and ME (rdc-nvmewin 3.6)

On the 9x legs the connection manager does not read the controller's ids at AddDevice (`cmAddDevice`, `RdcuPlatIsVmm`), so `cm.profile` is 0 there by design; the profile the configuration read chose is `cm.hw.profile`, and the USB4 legs' `usb4-profile` check reads that on 9x (`cm_eval.u4_checks`). `cm.profile` stays the record read on NT.

| Leg | System | What it reads |
|---|---|---|
| prep98, prepme | 98 SE, ME on q35 | Bakes a q35 base: the chipset redetection and its restarts are answered until the guest settles, and the disk is converted to `NV36_PREP_OUT`. No enclosure, no verdict beyond the rig's own |
| nv98, nvme | 98 SE, ME on q35 | The USB4 software CM leg with the NVMe driver package of `NV36_PKG` (its `9X` folder: `nvmew9x.inf`, `NVMEW9X.MPD`, `NVMEWVSD.VXD`) on the medium. The enclosure is hot-added after the desktop; the guest's `CMLEG9.BAT <letter> nvchk` step (run once, and again where its end marker did not come, twice at most; a step with no end marker fails the leg as `nvchk-step`) lists the volumes, finds the `NV34DATA` drive, copies `NVMEW9X.MPD` to it and compares the copies. With `NV36_COLD=1` the leg then powers the guest off and starts it again (tag `d`) with the enclosure already attached and reads `nvchk` again. The chain checks (they read the ring snapshot a re-plug leg takes) and the accepted stop are not asked; the devnode snapshot checks are; `nvchk-mpd` and `nvchk-data` are read from the last `nvchk` step |

The launcher takes `-Base` (the prepared image) and `-Iso` for these legs, as for the X18 ones. The no-interrupt start itself is only reachable when the function is left unrouted: with `RDC_ASM_NO_INTX=1` in the environment the cmnv130 emulator build gives the switch ports no Interrupt Pin, and `noirq-start` then reads the `cm.reenum.9x.noirq.after` record for both the 3.5 miniport (the build read still carries file version 3.6.0.0) (`NV36_MPDKIND=new`) and an older one (`old`), which record 0219 admits on the assumption that it can poll; a refusal record fails either. With `old`, `nvchk-old-outcome` records whether the data drive appeared (an older miniport may fail to start with Code 10 and give none, or poll and give it) and passes either way; a hang or a blue screen fails the leg by its timeout.

For X18, use the G4 QEMU model and a q35 launcher with an ASM4242 host
that prints the ASM2464 enclosure as `enc:`. The runner uses its firmware padding and
accepts `--base` and `--cdrom` to pass to the launcher as `-Base` and `-Iso`.
`--qemu-exe` selects the G4 executable. The local default is the executable
in `E:/rdc-usb-vm/x98simg4/qemu`. The launcher supplies its boot assets and
firmware paths. `--qemu-dll` points at the G4 DLLs. `result.json` includes
`x98_state` and, for re-open, `x98_state_before`. `pci-config.trace` holds
the placement or re-plug phase's PCI config and trigger events. Run the
host-only launcher checks with `python tests/guests/cmrig/test_x18_runner.py`.
See [placement evidence](../../../docs/design/0160-x18-placement-evaluator.md)
and [guest fixtures](../../../docs/design/0161-x18-guest-fixtures.md).

These are the xHCI98 issues where a bridge chain is hot-added behind a tunnel
and left unconfigured: 98 SE's PCI.VXD leaves it at Code 29 until the 9x
worker numbers it, gives it windows and interrupt lines, and 2000's Standard
PC HAL gives a hot-added function no interrupt until the child filter adds
one. The chain's records (`cm.brnum.9x.*`, written by rdcu_cm_cfgwk.c around
tbt_brnum.c) are this project's report of what it numbered, windowed and
wired, the same role as xHCI98's `XhciCmBridgeDiag`, and they reach the debug
console through `CmLogEmit` like the other records. The child filter's
interrupt route is read from its own records (`cm.chain.irq`,
`cm.chain.irq.filter`, `cm.chain.irq.start.stripped` and the refusal and
allocation-failure records, `CmRegIrqNote` in rdcu_cm_filt.c), so issue 19's
evidence is the interrupt added, not the filter's start.

For each NT phase the NVMe must be below the ASM2464 switch in the whole
device tree. `CMLEG.CMD tree` also captures `RDCUDEV show` for `1B36:0010`
between tagged `CM NVME-SHOW-BEGIN` and `CM NVME-SHOW-END` markers, including
the command's exit code. The evaluator matches that instance's `location`
property (`PCI bus N, device N, function N`) to the tree, then checks only
its BDF's additions, refusals and stripping records. Instance-ID suffixes
are never interpreted as PCI locations. Missing, ambiguous or unsupported
location text leaves the interrupt checks NOT READ; unrelated functions'
records cannot supply the evidence. This parser reads the English location
form; other forms are NOT READ.

The plug and the re-plug are judged apart. The runner reads the debug console
again after the plug and before the pull (the snapshot is a prefix of the
whole capture, the console being append-only), and the checks tie the re-plug
phase to the same tunnel port's BDF (the outcome record's high bits): an
unrelated port's re-open does not satisfy the re-open. Where the emulator
preserves the bridge configuration across the pull, the re-plug's numbering is
re-opened (outcome 12) and its interrupt lines are kept (`IrqKept`), not newly
written (`IrqSet`); where it resets, the re-plug numbers afresh (outcome 1).
A written line is read, and the initial assignment is required from the plug
phase alone. Kept counts alone leave `reopen-irq-set` NOT READ: the current
9x capture holds the anchor's line and pin and aggregate function counts,
not the NVMe function's BDF, pin and line in both phases. Equal anchor
interrupts do not establish that the NVMe kept its assigned line.

**No NVMe step.** This project ships no NVMe driver, so these legs judge the
PCI side alone: the devnodes and the records above, never a drive letter. The
NVMe function's own memory and interrupt are the 9x worker's windows and lines
(`cm.brnum.9x.win-outcome`, `cm.brnum.9x.irq`); on 2000 the child filter's
interrupt addition is read from `cm.chain.irq` and its kin. The NVMe's drive
side (a volume, a write and a read back) is not read on either system: 98 SE
has no NVMe install step, and 2000's SCSIport has no driver for `CC_010802`,
so no volume appears. The guest install is `CMLEG.CMD instasm` (the NHI
`1B21:2425` by Have Disk, the tunnel ports `1B21:2423` by Update) and, on 98
SE, `CMLEG9.BAT snapu` for the tagged devnode snapshots of the plug and the
re-plug.

**The accepted stop is not read on 98 SE.** Issue 18's re-open starts from a
chain the guest stopped by safe removal, and its acceptance is verified
before the pull. On 98 SE there is no drivable route for that: the driver's
filter role does not run there (`cmAddDevice`, `RdcuPlatIsVmm`), so no device
answers Removable and the shell's unplug-or-eject has no entry for the chain.
The enclosure is pulled by the host (`device_del`) without a guest Safely
Remove, and the `accepted-stop` check reports that half NOT READ.

## Windows 98 SE USB4 configuration fault legs

Use the non-ACPI i440FX base, the M4 USB4 model and the QEMU-flavour
x86 CM and helper. Give the runner `--base`, `--cdrom`, `--package-9x`
(the candidate's 98-me folder), `--qemu-dll` (the model's bin directory)
and `--case` in place of the q35 launcher. The base is read through a
private overlay. CMLEG9.BAT stages the images and captures the exports
on COM1.

| Leg | Cases | Evidence |
|---|---|---|
| x21line | on, off | Both model `fwline` actions are armed at boot. The NHI is alone at slot 1 below the INTA parent. `--pfwq` supplies the debug-port PFW VxD. The registry gives both selected BDFs with WRITTEN and FF readback for on, or LEFT with the original bytes for off. For on the two devnodes must be started with problem 0. A pre-PFW PCI snapshot, the writes and the final snapshot check the lines of both tunnel ports and the xHCI. |
| x17route | mismatch, transient, vendor-ffff | The rig stops the VM, arms `tp0` using QMP, reads back the rule and its zero count, attaches the enclosure and resumes. It checks the fault and PCI traces, worker log and NHI registry diagnostic. If needed, it requests a second plug after both transient reads have been consumed. |

The mismatch value is `24261b21`. The original plan's `1b21ffff` has
vendor FFFF and exercises the same retry decision as the all-ones
`ffffffff` case. For a usable mismatch the driver stores PCI refusal
flag 2, numbering outcome 0 and the mismatched ID in a fresh
`RdcUsbCmBridgeDiag`. The verdict requires one refusal, no open and no
bus-number write in the port's range. For an unusable ID, the check
requires a later successful open and new numbering evidence.

The fault trace identifies the access order and BDF. A pre-insertion
read or an intervening PCI access makes the pair unsuitable and yields
RIG. Two adjacent reads have no caller identity in the model trace.
The evaluator also checks the worker's response and the diagnostic to
avoid treating the served count alone as a reading.

The delivered M4 conventional tunnel produces a direct NVMe endpoint
for ASM2464. The PCIe tunnel implementation produces its two-level
switch, and it lacks the M4 fault property. A direct endpoint yields
RIG for the numbering cases. The registry and traces are retained for
inspection. Run the host-only rig checks with
`python tests/guests/cmrig/test_g3.py`.

## How the log reaches the host

The qemu flavour mirrors the ring to port 0xE9 when the thread emits it (`CmLogEmit`, `cmLogLine`, `src/wdm/cm/rdcu_cm_log.c`), and the emission needs `RdcUsbCmLogDebugView` 1 (`CmLogApply`: the sink is the value unless the build is a checked one). The package's INF carries 0, so `run_cm.py` sets the value to 1 in the copy of `rdcucm.inf` it puts on the medium, and for L2 the level `RdcUsbCmLogVerbosity` 4; the two lines are written as a plain `REG_DWORD` (`0x00010001`) in place of the INF's no-clobber `0x00010003`, so that a value already in the driver key is written over; every other value is the INF's. The guest's own reports (the device tree, the install steps) go to COM1.

## What a leg does

NT legs (L1, L2, L5): start `a` installs (`CMLEG.CMD inst`) and switches off; start `b` waits for the desktop, reads the tree (`b0`), plugs the enclosure with the monitor's `device_add` (the spec is the launcher's own `enc:` line), waits, reads the tree (`plug`), and on L2 pulls it (`device_del enc0`) and reads the tree once more (`pull`). Dialogs are answered by `screens.py` as `run_e0.py` does (the unsigned-driver question, the Found New Hardware wizard); on 7 the install line is typed into the Start menu search and run elevated.

98 SE and ME legs (L3, L4): start `a` escapes the Add New Hardware wizard and stages the INF and image; start `b` is the wizard again, with the INF now in the system's INF folder, the files asked for from the medium (`screens.py`'s copy-files answer); start `c` reads the log and the devnodes. What is known of this route is in the stage's note.

## The NVMe drive behind the tunnel

The tb3 enclosure carries the launcher's NVMe test disk (a FAT volume ORICO with `TESTDATA.BIN`, 1 MiB). On the NT legs, after the tree read at the plug, `CMLEG.CMD instnvme` (elevated on 6.x) uses the drive: where the leg's `nvme` is `nvment` (2000, XP, Vista and 7, which have no NVMe driver of their own) NVMENT 3.3's 2000/XP x86 driver, given by `--nvment` (its release's `bin\2KXP`: `nvment.inf`, `nvment.sys`, `nvmentpp.dll`, copied to the medium's `NVMENT\`), is installed on `PCI\CC_010802` by `RDCUDEV update`; on 8, 8.1 and 10 (`inbox`) Windows' own `stornvme` serves it. The volume holding `TESTDATA.BIN` is then looked for for 2 minutes, the file copied on the drive as `NVMWRITE.BIN` and the copy compared with it by `fc /b` (`CM NVME DRIVE`, `CM NVME WRITE ok|fail`); `cm_eval.py` judges `nvme-volume` and `nvme-write-read`. The 98 SE and ME legs plug no enclosure and take no NVMe step: NVMENT's 9x install is the Add New Hardware wizard, which no leg drives yet. `run_cm.py` takes `--nvment <folder>` for the legs whose `nvme` is `nvment`.

## Running it

```
python tests\guests\cmrig\run_cm.py --leg L1 --images <build out folder> --rdcudev <RDCUDEV.EXE> --launcher <launch-q35.ps1> --qemu-dll <folder> --work <new folder> --port <qmp port> [--keep <folder>]
python tests\guests\cmrig\test_cm_eval.py
```

`--images` is a `scripts/build-wdm.ps1` out folder holding `x86\qemu\cm\rdcucm.sys`, `rdcucm.inf`, `rdcucmf.inf` and `x86\qemu\rdcuhlpr.sys`; only the qemu flavour mirrors the log. `--rdcudev` is `tests/guests/rdcu-nt`'s device tool built for x86 (the NT legs). The leg's folder under `--work`, `<work>\<leg>`, must not exist (`--work` itself may); `--keep` receives the logs, screens and `result.json`, and that leg's folder is then deleted.

## What has been read with it

What the rig has read, and what it has not, is recorded in `docs/testing/platform-stage5.md` ("The rig for the guest legs"), with the runs' results.

`inst_run.py --tb` (the installer's Thunderbolt reading) is a separate rig on another branch; this one takes no part of it.
