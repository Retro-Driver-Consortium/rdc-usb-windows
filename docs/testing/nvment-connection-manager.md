# NVMENT behind the connection manager: the first readings, and the facts for question 5

**Status: Historical.** Question 2020 superseded task 9.13 and closed the remaining guest work for the speed layer. NVMENT ships the layer with its own INF.

The 98 SE and ME admission rule since design record 0219 also takes
`*IOS` and `NVMEW9X.MPD` with no version test (assumed polling-capable). The Stor98-only no-interrupt rule below describes the build read
here. Guest readings of the new rule on 98 SE and ME are in `0219-nvmew9x-noirq-guest.md`.

## The NVMEW9X version rule on the host (an earlier build, removed)

This section reads a build that checked the installed file's version. Record 0219 no longer does: the file read, the parser and the gate are gone, and the guest record `0219-nvmew9x-noirq-guest.md` holds the readings of the current rule.

`tests/run-host-tests.ps1 -Suite test_cm_noirq` with MSVC 6.0 ran 1596
checks with no failures. It read the version boundary, malformed and
oversized images, every truncation of the synthetic image, and language
versions that disagree. The state-machine cases read a failed file read
followed by a retry, a failed read through the end of the window, a version
change before commit, a routed line, and the existing Stor98 and xHCI rules.

A separate MSVC 6.0 host program called `CmNiNvmeVersion` on two distinct
`NVMEW9X.MPD` images. It refused rdc-nvmewin 3.4's release binary (92,672
bytes, SHA-256 `34d902efe5191add355b7851b5d2098d07ec9326259ce00c28e1991fe6828683`)
and accepted the 3.6.0.0 build in `P14S-36` (93,696 bytes, SHA-256
`c59736b2405f9826ccc310ebba6b8af1da60090227be8d55757b56ef6366688d`).
`build-wdm.ps1 -Target Cm` linked `rdcucm.sys` for x86 and amd64, in
release and qemu. All four images passed `check-imports.ps1` with
`-ReleaseScope 98-up`.

## The earlier NVMENT readings

Question 5 (an NVMe drive behind Thunderbolt or USB4 with NVMENT, which has no link to the connection manager) is answered "Test NVMENT, then decide (Recommended)" (maintainers). This record holds the test as far as it goes: `rdcucm.sys` loaded on a guest for the first time, NVMENT 3.3 read behind it on Windows XP and 7, NVMENT alone on Windows 98 SE, what xHCI98 read of Stor98 and Windows' own NVMe driver, what WINUSB 1.4-pre does, whether NVMENT handles a disconnect with no notification ("No notification"), whether it wants a vendor-supplied driver as Stor98 has one ("The VSD"), and the plan for the rest. **Every guest reading is an emulator reading, single unless a count is given, on a model by the author of the connection manager this project inherits.** Nothing was read on a real machine. What was read in source and not run is said so.

## Answer

| Asked of NVMENT under our connection manager | XP SP3 | 7 SP1 x86 | 98 SE | 2000, ME, 95, NT 3.1 to 4.0, x64 |
|---|---|---|---|---|
| The drive appears after the plug | Yes | Yes | Not read with the connection manager | Not read |
| Pulled while idle | Removed, back at the plug | The same | Not read | Not read |
| Pulled during writes | 3 of 3: the copy fails within about 4 s, no hang, the drive back at the plug | 3 of 3: within about 1 s, the same | Without the connection manager: "98 SE" below | Not read |
| Orderly removal | Yes; refused while in use (veto 6) | Yes, idle; the answer while in use was lost | Not read | Not read |
| Standby | Not readable in this emulator | 6 legs woken (s1, s3 to s7): with a drive there every I/O after the wake was good, with it pulled in the sleep it was removed; in one a shutdown asked for after further sleeps did not finish, not diagnosed | Not read | Not read |
| Another drive put in its place | Not read | While running 2 of 2, in the sleep 1 of 1: no stray write found on the other drive | Not read | Not read |

**What this gives question 5.** Nothing read on XP or 7 failed for want of a link-state channel. Two things did show, and neither is the missing channel:

1. **Two parts of `src/wdm/cm` acted for Stor98 alone in this build** ("The couplings that remain"): the wake power-up (`RdcUsbCmWakePowerUp`) and 98 SE and ME's start with no interrupt (`RdcUsbCmNoIrqStart`) did not act for NVMENT 3.3.
2. **On Windows 98 SE, at NVMENT's default, a write in flight at a drop failed only after 43.3 s with the processor busy at one ring 0 address in every sample taken**; with `HOTPLUG=1` in `AdapterSettings` the same drop failed the write after 0.9 s with the system idle.

Recommended, for the maintainers, whose decision question 5 is: (a), no channel, its limits written wherever NVMENT is recommended, with questions 760 to 763 below. Before it is final: standby with a write in flight repeated (xHCI98's fault came in about half of the wakes), 98 SE and ME under the connection manager, 2000, and real hardware (the plan, P1 to P8).

## The state of the connection manager here

Read before anything was run. Of design record 0017's order of work, steps 1 to 5 and 9 are in (`src/wdm/cm`, tier B and its suites, the value `2` of `RdcUsbCmRingInterrupt`); steps 6 and 7 (`RDCUPFW.VXD`, `RDCUPFW.SYS`) are on branches of their own; step 8 (the mark service), 10 (the packages), 11 (E1 to E7) and 12 (U1 to U9) are not done. `src/wdm/cm/README.md` says nothing had been loaded on any machine or guest. Tiers A and P are in rdc-usb-core's `src/usb4`; rdc-usb-core's record 0048 (branch `wt/rec48` in both repositories) moves xHCI files and changes nothing in `src/wdm/cm` but three lines that name their place. Record 0017 makes every reading wait for step 9, which is done; the filter and the driver build, their INFs install, and usb4-emu models the hosts: **it can run**. What was read here is a hand install, with no package, no installer, no mark service and no `RDCUPFW`.

## What was run

| Item | Value |
|---|---|
| `rdcucm.sys`, x86 release | 644,016 bytes, SHA-256 `7a359b357d77a5c526ca0b96e2fbcacbf205dc71aa1a5fa8a6b15b66a9d756e8`, built by `scripts\build-wdm.ps1 -Arch x86 -Flavour release` from `dev` `c06d146` against rdc-usb-core `f32a14bff4abfdbef71220867274ce038e2408e4`; `rdcucm.inf` `d5f120cbe9bc635e9139bd923aef0066ebc72b9ebbe1cc46ecc90b669d9d2e85`, `rdcucmf.inf` `1e5a2efc794fb0254c3db9699c4501a90b7f12b475867e3865645fad0b06ec32`, `rdcuhlpr.sys` `d70653e9b172669613cb180cbe826cec1b494641b631e1d49ac0a24107bb9aeb`. Every setting at the INF's default (`RdcUsbCmApprove` 1, `RdcUsbCmSafeEject` 1, `RdcUsbCmWakePowerUp` 1, `RdcUsbCmWakeOrder` 0, `RdcUsbCmRingInterrupt` 0) |
| NVMENT | https://github.com/ages2001/NVMENT, version 3.3, commit `3f33f5af552a161bb4d94051875aa0bd9ff05a9d` (3-Clause BSD); `NVMENT-v3.3.zip` from that repository's releases page, SHA-256 `9db60830761821744aade1327d2564e194ecb78e45c5a693af695a90bb0b782f`; `nvment.sys` for 2000 and XP, x86, `4a3ca8122877452625a9f9bb7a323f0a4eaf1680ff56ea1022fcff6b1ab4f1bb`; `nvment9x.mpd` `e9e9c83b0d0398870e3e03c1dd9a66fcb54ce5e4d59c0ac8bce6d090df2bf729`. Its page, as read: Windows 95, 98 and ME, NT 3.1 to 4.0, 2000, XP, Server 2003, XP x64 and, test-signed, Vista and 7 x64; "PCIe hot plug needs the system's support for it, which these Windows versions do not have; the driver only makes sure a controller that is gone does not hang the requests". Task 9.11's facts were read at 3.2.0.0. No `DriverParameters` on XP and 7 |
| Emulator | usb4-emu commit `043bd51623e1f1a4e2d343f44d0edd7358accced`, QEMU 11.1.2 tree `76e89a5` (its full commit not held), `qemu-system-x86_64.exe` SHA-256 `4959a9ab5f0b8bddb327cab6ef5951843d35d3843ae6ac3ff35920ba2a2a4674`; standby legs on the fork's `bios-256k.bin` `e5dc0550ec5e8613e1abaeae8b5102b660e451e78c55c8f5746dca9b8619138b`, `-vga none` (the standard VGA driver refuses standby) and `ICH9-LPC.disable_s3=0` |
| Guests | Overlays of xHCI98's q35 bases, read only: XP SP3 `64ada103fcdc03215e38f7a6fb407536a9c92280d20468cda0af0a12ffabd5f0` (two processors, ACPI), 7 SP1 x86 `958931775c42c6bf29e8b170f626eb42618b86315c8134349a0854398def2a7d` (two processors), 98 SE `ab1d4d65d562ae6d326f3af209861b22c3ad9184021113f5366e23f29abe5c8a` (one processor) |
| Host model | Alpine Ridge (`tb3ar`), its firmware connection manager, pre-boot off unless stated, as in `usb4emu-readings.md`; no `qemu-xhci` in the guest, the host router's UUID fixed; the device `usb4-device,id=enc0,bus=u4.0,port=1,serial=USB4EMU01,dialect=tb3,drive=nvme0`, plugged after the desktop unless stated. A pull is `device_del enc0` |
| Drive | QEMU's `nvme` with a 128 MB FAT volume. The second drive of the swaps is a copy of the same disk behind another device serial, so that both FAT volumes have one volume serial, the harder case |
| Loads | `CLOOP`: a 4 MiB file copied in a loop, each copy's result and time on COM1; `CHK`: a copy and an `fc /b`; `DROP`: unbuffered write-through 64 KiB writes, one at a time, the slow and failed ones logged; `RDSZ`: unbuffered reads and writes of 64 KiB to 2 MiB. Test programs of these readings, not tracked |

Logs: 7's readings and the `HOTPLUG=1` row of 98 SE's are kept as files. XP's, 98 SE's other readings (the 43,271 ms and the address samples with them) and the VSD's command sizes are kept as they were printed when read; their raw logs (serial ports, command traces) were deleted with the guests.

The host was shared and loaded (80 to 99 % of its processors) throughout: the guests' times show order, not speed. `device_del` on the emulator and the guest's clock are different clocks.

## XP SP3 and 7 SP1 x86 under the connection manager

The install, on both: `rdcucm.inf` on the NHI, `rdcucmf.inf` on the four switch ports (`8086:15C0`), a restart; both INFs unsigned, the questions answered. This is the first reading of `rdcucm.sys`: the NHI "TB3 Controller (Intel Alpine Ridge) (RDC)" and the four "Thunderbolt PCI Bridge (RDC)" ports at problem 0, at that start and every start after it, no bugcheck.

| Reading | XP SP3 | 7 SP1 x86 |
|---|---|---|
| Plug after the desktop | The device approved, the tunnel up, `1B36:0010` listed behind the tunnel port with no refresh (problem 1, no driver) | The same (problem 28) |
| NVMENT installed for `PCI\CC_010802`, no restart asked for | problem 0, IRQ 21, its disk and volume, D: | problem 0, IRQ 21, the volume "ORICO (D:)" |
| Transfers | `CHK` and 20 copies, no difference | The same |
| Pull while idle, 5 s after copies; plug | Controller, disk and volume gone within 15 s; "Delayed Write Failed" for a file written just before; back, problem 0, `CHK` no difference | Gone; back, `CHK` no difference |
| Pull during copies, 3 times; plug after each | The copy failed 0.5 to 4 s after ("The volume for a file has been externally altered", "The specified network resource or device is no longer available"); every device gone; no hang. After runs 1 and 2 `CHK` clean; after run 3 the drive came back and the next reading's copies ran | The copy failed within about 1 s ("The specified network resource or device is no longer available") in all 3; devices gone; no hang; back and `CHK` clean after each |
| Orderly removal (`CM_Request_Device_Eject` on the controller) during 300 copies | Refused: veto 6, an open handle, the volume named; the 300 copies ended with none failed | Its answer was lost (COM1 in use by the loop) |
| Orderly removal, idle | Accepted: capabilities `4` (removable, from the child filter); problem 47, disk and volume gone; pull, no notice; plug: back, `CHK` clean and a file written before the removal compared equal | Accepted (capabilities `84`); problem 47; pull, plug, back, `CHK` clean |
| Shutdown with the drive present or removed | 13 s and 15 s | 22 s |

### Registers that read all ones and come back (7 SP1 x86)

The harness closes the gate (register reads all ones, writes and DMA dropped) with **no reset and no word to Windows**, then opens it: a gap too short for anything to act on, with the same controller and its power kept. During 200 copies of 4 MiB:

| Gate closed for | Copies | After |
|---|---|---|
| about 0.4 s | none failed, one 2.1 s late | controller present, `CHK` clean |
| about 5 s | none failed, one 6.2 s late | the same |
| about 20 s | none failed, two 8.2 and 12.1 s late | the same |

A 64 MiB copy across a 3 s and across a 20 s gate ended "1 file(s) copied"; then, the volume cleared out of the cache by an orderly removal, a pull and a plug, `fc /b` against the source found no difference, both times. **Nothing was found lost while the same controller kept its power.** That NVMENT failed what it held and Windows' disk stack repeated it is inferred from the source and the delays; no trace of the requests was taken.

### Another drive in its place (7 SP1 x86)

- **While copies ran**: the pull, then the second drive about 1 s and about 8 s later. The copy failed first, in both; the second drive came up as a new instance, problem 0. The second drive's image, compared sector for sector with its base after the two, was identical: nothing was written to it. The first drive put back: `CHK` clean.
- **In the sleep** (leg s6), a writer running: pull and plug of the second drive while suspended. At the wake D: is the second drive's: the directory holds its own files and not the file written before the sleep, though the volume serials are equal. The writer's copies went on with no error, the one that straddled the sleep included (where its data went was not traced), and the later ones to the second drive, since it uses the same letter. The second drive's file system was consistent (no lost or crossed clusters, both FATs equal, every file equal to its source). No stray write found. One reading.

### Standby (7 SP1 x86)

Each leg's programs were started before the sleep; `SetSuspendState`; `system_wakeup` 20 s after the emulator read `suspended`; checks 45 s after the wake. Windows' unattended sleep put the first legs to sleep again until it was turned off (from s4).

| Leg | Drive | Read |
|---|---|---|
| s1 idle | plugged after the desktop | Directory, a file from before the sleep compared, a 4 MiB file written and compared: good; controller and disk problem 0. Shutdown not read (the guest slept again) |
| s2 | | Void: the guest had not reached the desktop after a cut-off start |
| s3 writer across the sleep | at power-on | The copy at the sleep and 37 after the wake, no error; checks good. After further sleeps of its own, a shutdown asked for with no `/f` did not finish in about 430 s and the guest was cut off. **Not diagnosed**: it has the form of the end state xHCI98 records ("49.46", below) and may be that, or a window that held the shutdown back |
| s4 writer across the sleep | at power-on | No error, checks good, powered off when asked with `/f` |
| s5 idle | at power-on | Good; powered off when asked |
| s6 writer, drive swapped in the sleep | at power-on | Above; powered off when asked |
| s7 writer, drive pulled in the sleep | at power-on | Woke with the drive gone: the copy that straddled the sleep answered success (what it wrote was lost), the next failed about 1.5 s after the wake and every one after it; D:, the controller and its disk gone from the tree; powered off when asked |

XP: suspended 4 s after the call; the emulator ended at the wake with no word. xHCI98 read that XP does not wake in this emulator with nothing of its own and no USB4 model at all, and that 2000 never suspends in it (`runs/run-49.md`, "49.46 (the fix's legs)", "XP and 2000"); so their standby is for hibernation legs or hardware.

## 98 SE, NVMENT with no connection manager

**Labelled as what it is: QEMU's `nvme` behind usb4-emu's gated port, present at power-on (`x-force-tunnel=on`), no connection manager and no hot plug; a drop is the gate, with no reset.** NVMENT installed by the Add New Hardware wizard from `nvment9x.inf` (one restart); IRQ 11, E:. `AdapterSettings` empty (NVMENT's default on 9x: the once-a-second check off), then `HOTPLUG=1`, each read after a cold start.

| Reading | Default | `HOTPLUG=1` |
|---|---|---|
| Gate closed between writes, about 6 s, then for good | Every write fails at once (error 31 after 0 ms); writes succeed again as soon as the gate opens | The same; the first failure after 376 ms |
| Gate closed with a write in flight (at the fetch of the 500th) | **Failed after 43,271 ms; the processor at `C005335E` in ring 0, not halted, in each of three samples taken 2 s apart about 20 s into it** | Failed after 903 ms; the processor halted (idle) in each sample |
| Every write after it | error 31 after 0 ms | The same |
| Buffered copies while the gate was closed for good | `COPY` said "1 file(s) copied" and `DIR` showed the files; a blue "Disk Write Error: Unable to write to disk in drive E:" came later; after the gate opened and Windows was restarted, none of those files was on the disk | Not read |

The 43 s agree with the source: the request waits for the port driver's timeout, then `HwResetBus` runs `NvmeReinitialize`, whose `NvmeSanitizeController` waits 5 s six times at raised IRQL for `CSTS.RDY` to clear, which all ones never does. Windows 98 telling a program that a write was done before it reached a drive that is gone is Windows' write-behind, not NVMENT's; xHCI98 read the same screen on ME with Stor98 (`runs/run-43.md` 1293).

## No notification: can NVMENT handle a disconnect?

The maintainers asked "Can nvment handle disconnects properly with cm link state notification?", then "With no notification I mean". The source is `src/nvmemain.c` SHA-256 `862b5956a1bcf583059c7860110c862b9ca9dfcb4684d029a650c21dfc0c7728` and `src/nvmecmd.c` `13b8d5e431580e0adff4c8072621b9310dc05a9e50c55deaed64f9fbe77091d4` of the commit above: read, and not run unless a guest is named.

| System | Verdict |
|---|---|
| 7 SP1 x86 | **Yes, as read**: Plug and Play removes the device, the copies fail (that NVMENT failed what it held is inferred), nothing hangs, the drive comes back |
| XP SP3 | **Yes, as read**: the connection manager has it enumerated again and removed, the same |
| 2000 | Inferred the same. Not read here (NVMENT's author ran the all-ones check on 2000 with the registers patched: its `TESTS.TXT`) |
| 98 SE, ME | **With `HOTPLUG=1`, what NVMENT holds is failed within a second (98 SE read); at its default, not: the 43 s above.** Whether Windows removes the devnode waits for the connection manager there. ME not read |
| 95 | The same binary and default as on 98; not read. No connection manager there (Phase 18) |
| NT 3.1 to 4.0 | The check is on by default; requests to a vanished controller fail at once and the disk stays listed, as NT removes nothing. Not read |

**(1) Its own detection.** Where the check is on (`HOTPLUG`: by default on NT 3.1 to XP x64 and off on 9x, `nvmemain.c` 593 to 597) `NvmeTimer` reads `CSTS` each second, and `NvmeHotPlugCheck` completes everything held with `SRB_STATUS_SELECTION_TIMEOUT` and marks the controller stopped. On every system every new request is checked first (`NvmeCheckState`, from `HwStartIo`): all ones fails it with `SRB_STATUS_ERROR` and no wait. `NvmeShutdownController` and `NvmePowerDown` leave at all ones. `NvmeAdminSync` (10 us steps) leaves at once, since all ones also reads `CSTS.CFS`; `NvmeStartController` passes its ready wait, since it also reads `RDY`, and fails at its first command. `HwInterrupt` reads no register (the completion phases are in memory; it returns at once when the controller is stopped), so all ones cannot become a claimed interrupt. **What can spin**: `NvmeSanitizeController`, 30 s in all, reached with no all-ones test from `HwResetBus` (a request that timed out) and from `ScsiRestartAdapter` (a wake whose tunnel is not back); and `NvmePollSrb` in polling mode, up to the request's timeout less a second, at most 60 s (the second is taken off before the limit is applied), with no all-ones test and the timer shut out meanwhile. Polling is the fallback with no interrupt, which is how a tunnelled drive with no routable line runs. Run: the first (above), not the others.

**(2) Identity after a gap: none is compared.** `NvmeCheckState` (registers answering again after "gone", or `RDY` lost) and `HwResetBus` run `NvmeReinitialize`, then `NvmeStartController`, which issues Identify again and overwrites the serial, the LUN table and the sizes (`NvmeIdentifyController`, `NvmeIdentifyNamespace`): not the serial, NSID, size, NGUID or EUI64 is compared with what was there. So **if a different drive answers at the same address before Plug and Play has removed the old device, NVMENT serves it as the old one**, and writes Windows still holds go to it. When can it: a drop of a real tunnel resets the function, so its BAR and Memory Space Enable are gone and the registers keep reading all ones until something writes configuration. That is the PCI driver's restore at a wake, or on 98 SE and ME this project's connection manager's write-back of a function's header after a standby (its resume restore; under the firmware connection manager it has no device identity across a sleep: xHCI98's record 21, lines 5036 to 5037). Read on 7: no stray write in the three swaps above. Not read: 98 SE and ME, and a swap that answers before the removal. **The same drive back** after a gap that kept its power: no copy failed and no difference was found (read); that Windows repeated what was in flight is inferred. After a gap that took its power: what Windows was told was written and was still in the drive's volatile cache is lost, and nothing at this layer reports that; NVMENT passes the FUA bit through and reports the cache in MODE SENSE, and compares nothing after.

**(3) The length of the gap.** Same controller, no reset: 0.4, 5 and 20 s during writes, delays only (7). For good, idle and during writes: clean (XP, 7). Idle and writing across a sleep: good (7, s1, s3 to s5). Pulled, or another drive, in a sleep: s7 and s6. A real reset that ends before the removal: not read.

**(4) What Stor98's channel gives beyond that** (xHCI98 3.6.0.0, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`: `src/cm/stor98cm.h`, `cm_nvlink.h`): the connection manager says `DOWN_QUIESCED` once the path is closed and the endpoint reset, waits for Stor98's acknowledgement, and only then starts the removal, so what is held is ended and its memory released before Windows learns of it; a link generation, so that Stor98 serves only the tunnel it was bound to; on 98 SE and ME a removal transaction. Where the statement is withheld (7 and later) Stor98 has its own deadline of 5 s. The generation is what answers (2), and NVMENT has no counterpart. **Where a fix belongs**: the identity comparison, the missing all-ones tests (`HwResetBus`, `ScsiRestartAdapter`, `NvmePollSrb`) and the 9x default are NVMENT's, to be told to its author. This connection manager could also hold a new tunnel's function unconfigured until the old devnode is gone on 98 SE and ME (a change of behaviour, so a design record first); on NT the bus driver's order did it in the readings above.

## The couplings that remain in `src/wdm/cm`

Read in `dev` `c06d146`. The channel went (design record 0017, section 3.8); these did not:

| Where | What it does | With NVMENT |
|---|---|---|
| `cm_ports.c` (`CmPortsWpuInfSection`, `CmPortsWpuOwner` and the pass that ends with `CM_WPU_WHY_NOT_STOR98`) and `rdcu_cm_reenum.c` | The wake power-up asks for D0 only where the driver key's `InfSection` is `Stor98_Inst` and the top of the stack is `\Driver\stor98` | Never acts. A unit left in D3 at a wake, as xHCI98 read on Stor98, would stay there; `RdcUsbCmWakeOrder` 1 (7 to 10, off by default) is the only other means |
| `rdcu_cm_noirq.c` (`CmNiBindFlagsKind`, `CmNiStor98Version`) and `rdcu_cm_cfgwk.c` (`cmWkNiStor98`) | In the build read here, the 98 SE and ME start with no interrupt took `PortDriver` `stor98.mpd` and a recorded Stor98 version of 0.4 or later | Left NVMENT 3.3 outside the no-interrupt start. Record 0219 adds the `NVMEW9X.MPD` binding, assumed polling-capable, with no version check. |
| `docs/using/settings.md`, `RdcUsbCmWakePowerUp` and `RdcUsbCmNoIrqStart` | Said "a drive" | Corrected to say which drives (question 760) |

Whether the first two could act by the controller's class: design record 0026 (no; questions 764 and 765).

## Facts from xHCI98

xHCI98 3.6.0.0, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`, `docs/contributing`; emulator readings unless said.

| Asked | Read there | Where |
|---|---|---|
| 10 x86, a pull during copies under its connection manager | `stornvme` and Stor98 both fail within about 2 s, event 157, gone, back at the plug; no reset or retry event | `runs/run-43.md` 5267-5292 |
| 8.1 x64's own `stornvme` 6.3.9600.16421, a pull during copies | **The copy blocked for good**: disks removed 1 to 3 s after, one reset (129), one controller error (11), the copy held for 2 h 50 min (another run 70 min), the devnode never removed, `diskpart` wedged, a plug again no help. Stor98 there failed promptly, so on 8.1 a tunnelled drive got Stor98 by default | `runs/run-43.md` 5399-5440; `runs/run-43-24.md` 186-190; design record 21, 9035-9055 |
| The same with no connection manager | Blocked too, but with resets every 35 s; the copy completed 23 s after the tunnel came back | `runs/run-43.md` 1945 |
| `stornvme` on 10 x86 and x64 | Failed at once or in 12 to 26 s, no hang | `runs/run-43-24.md` 264, 284; `runs/run-43.md` 5422 |
| Transfers, `stornvme`, 8.1 x64 | 31.7 GB sequential and 3.5 GB random, no mismatch | `runs/run-43.md` 5416-5418 |
| Stor98 pulled with a read in flight, saturated, at bring-up, after a re-plug (XP, XP x64) | Every statement acknowledged; removal 2 to 20 s after it | `runs/run-45.md` 3991-4075 |
| Stor98 pulled with a read held (98 SE, ME) | Windows' own error in the program; acknowledged in 41 to 220 ms but for one ME run of 72 s behind a "Disk Write Error" screen | `runs/run-43.md` 1283-1297 |
| Stor98 with no connection manager, 8 x86 | Failed in 5.4 s, disk removed, by its own deadline | `runs/run-43.md` 1925-1946 |
| Standby, drive from power-on, 7, Stor98 | **About half the wakes left the disk's unit in D3 with Plug and Play held behind it; the shutdown waits for ever**; Stor98 healthy. The wake power-up released it in every form; with it off, hangs in 2 of 2 on 7 x86, 2 of 2 on 7 x64 and 2 of 2 on Vista x86 | `runs/run-49.md` 7405-7470; record 21, section 6.3.1 |
| The wake order | `XhciCmWakeOrder` 1: no hang, the drive kept, 7 x86 and x64, 10 x86 in hibernation | record 21, section 6.3.2; `runs/run-50.md` 350-430 |
| Hibernation, Stor98 | XP SP3: one unit in five legs parked and released; 2000 SP4: none in three | `runs/run-49.md`, "49.46 (the fix's legs)" |
| Standby, 98 SE | The bridge's and the function's headers put back by the connection manager, the drive kept, no program started after the wake | `runs/run-49.md` 595-640 |
| Standby, ME, a file open on the drive | Refused, naming the controller | record 21, 4960-4969 |

So question 5's premise ("safe removal of a tunnelled drive and the order of power-up at a wake have no counterpart with it") is half borne out: safe removal needs no channel on XP and 7 (read here); the wake's counterpart is the wake power-up above, which is Stor98's by name.

## WINUSB 1.4-pre and an NVMe drive behind a tunnel

Read only; the maintainers' GPL-2.0-or-later statement covers that copy. `src/nt/src/nvmehp.c` SHA-256 `afc3baf300b3121f887433e6bb53999a0266c9b2ed9700e413ae124aeb7fcf81`, `src/nt/src/usbcore.c` `92e0cac5dd3257e11d874dde074620d1eb092773315bea0e6868d4528734f668`, `src/core/nvme.c` `84de67402e1379a6776041b9bd67bdc12e07fe3c0915f99fd820d8d32381bcb9`, `src/core/pcihp.c` `da60b93c98d604f9fbc53a20dee0711b681ae5b0a634fe887d0596ed00fa0cfa`, `MANUAL-NT.md` `d966bd100cd98760e1d6772806beacfe4879eabfb8f6b0c2971099208afcbf1f`, `MANUAL.md` `906096e1b62d1b85173a3848491272240eb3367efcfc82df72b1ef86e123c12f`.

- It has an NVMe driver of its own and no link to a miniport. On NT a drive that arrives later is `nvmehp.c`'s (one queue pair, polled, one command at a time, a 128 KiB bounce buffer, a BAR below 4 GB, a disk slot of its own); a drive present at the start is left to nvme2k unless `NvmeAtBoot` is 1. On 9x and DOS `core/nvme.c` does it, the namespaces as drives.
- A pull is seen as all ones at each command and at a 2 s service (`Gone`, `NvmeHotService`): the command returns "no device" and the slots go (`Detach`). An orderly removal of a port (`NvmeHotStop`, the attention button), `usbeject` (a flush, then a shutdown notification; later requests answer "not ready") and a shutdown (`NvmeShutdown`) end the drive properly. `core/nvme.c` has an `nvme_resume`; `nvmehp.c` has nothing at a standby.
- The serial makes the slot's identity (its drive letter); nothing compares it on re-use, a new arrival making a new record.
- Its 9x and DOS manual says the path was verified in QEMU with PCI Express hot plug only, with no Thunderbolt model (`MANUAL.md`); its NT manual says a USB4 dock's drive was read and written on NT with its own NHI model in QEMU (`MANUAL-NT.md`).
- The rule for defects in code from WINUSB 1.2 or its NT line does not reach this: no line of NVMENT or of `src/wdm/cm` comes from it.

## The VSD

The maintainers asked "NVMENT needs to be accessed also whether it needs a vsd file for better performance like stor98", then "The VSD may be used on Win 95 also. And since WIN WDM works on 3.0 and 3.1 enhanced, may need to be checked there."

**What `S98VSD.VXD` is** (xHCI98's design record 30; `src/vsd/vsd.c` SHA-256 `f0710552a1106766d671a053c491a9a0285f776b690244cf5e0728fe5fa4c71a`). `SCSIPORT.PDR` demands physical scatter/gather lists from IOS (`DCB_dmd_phys_sgd`). With that demand IOS's criteria routine refuses a request over 512 KiB, or of more than 17 physical runs, and sends it as 63 KiB pieces one after another, whatever the miniport allows. The layer is an IOS calldown above `SCSIPORT.PDR`, on disks whose port is named `stor98` only, that drops the demand and builds the list, so a request up to `DCB_max_xfer_len` (2 MiB) arrives whole. Read there: 128 to 512 KiB fragmented, 1.5 to 2.2 times; 1 and 2 MiB, from 28-38 MB/s to 58-92 MB/s in the emulator; on the maintainers' machine 98 SE reached 1,020 MB/s read in CrystalDiskMark 2.2 and 1,123 at 2 MiB, where 10 read 1,396 (record 30, sections 1.1 and 13.1). It does nothing for VCACHE's own requests (64 KiB reads; 32 and 64 KiB writes).

**What NVMENT is asked for.** On 95, 98 and ME it is a ScsiPort miniport (`MaximumTransferLength` the smaller of MDTS and 2 MiB, `NumberOfPhysicalBreaks` 511, one queue pair and one request at a time). On NT `nvment.sys` is the same, with `MaximumSGList` 255 in its 2000 and XP INF and 512 in its NT 3.1 to 4.0 one; the cutting there is the class driver's at those limits, its pieces are not sent one after another, and no IOS demand exists, so **nothing of a VSD's kind applies on NT**; a registry limit is the lever (inferred from the INFs and the source; no trace taken).

| 98 SE, 8 MiB unbuffered in each size; commands as the drive received them, reads and writes alike | As released, contiguous buffer, MDTS 512 KiB | As released, buffer in pieces, MDTS 2 MiB | `S98VSD.VXD` in front, either buffer, MDTS 2 MiB |
|---|---|---|---|
| 64 KiB | 128 of 64 KiB | 128 of 64 KiB | 128 of 64 KiB |
| 128 KiB | 64 of 128 KiB | 128 of 63 KiB and 64 of 2 KiB | 64 of 128 KiB |
| 256 KiB | 32 of 256 KiB | 128 of 63 KiB and 32 of 4 KiB | 32 of 256 KiB |
| 512 KiB | 16 of 512 KiB | 128 of 63 KiB and 16 of 8 KiB | 16 of 512 KiB |
| 1 MiB | 128 of 63 KiB and 8 of 16 KiB | the same | 8 of 1 MiB |
| 2 MiB | 128 of 63 KiB and 4 of 32 KiB | the same | 4 of 2 MiB |

Whether the buffer is in one piece differed from boot to boot; the program's buffer is a plain `VirtualAlloc`. The last column is **NVMENT's own binary under the file name `stor98.mpd`**, `PortDriver` in the guest's registry pointing at it, since the layer claims that name only, with xHCI98 3.6.0.0's `S98VSD.VXD` (SHA-256 `6401d19abd5a251558c21b18299c92415c836cabab13a8f1bd5403499d2ae792`) as released: an experiment, not a product. The file it read and wrote compared equal on the host, so the lists were right for both. Times, one run each on a loaded host, MDTS 2 MiB: 1 MiB reads 163 ms before and 62 to 93 after; 2 MiB reads 173 before, 41 to 68 after; 2 MiB writes 162 before, 54 to 64 after. **So NVMENT does not need a layer to work on 98 SE and ME, and needs one to receive requests over 63 KiB reliably or any over 512 KiB.** Above the drive's MDTS there is nothing to gain: NVMENT does not split, so it reports MDTS.

Conditions, read in source and not run: the layer's hazard about `REQUEST SENSE` is closed for NVMENT as for Stor98 (`ScsiHandleRequestSense` copies from memory, no DMA); NVMENT's bounce buffer for a data buffer that is not dword aligned is 128 KiB, and a larger one falls through to the plain path, where an NVMe controller takes no such address, so the alignment demand of the DCB must stay, as the layer keeps it; a request with `IORF_SCATTER_GATHER` has only its first fragment in `DataBuffer`, which that bounce buffer would copy from. Both are for the design record and for NVMENT's author.

**Windows 95.** Read by comparing the instruction sequences of the files with 98 SE's (LE objects extracted, nothing executed); `ios.vxd` SHA-256: first release `0aec8880c4c0a984452460321775468ca22e2a2163eb3617b5bab6b191dc4548`, OSR2 and OSR2.5 (the same file) `2238cb465f289be6ab7bfac2263f81d9a6935b67cf74890de7f7d027cdc5af7f`, 98 first edition `d2a65960a11917d88a708303c4739870800d4e9b4d8870b71ea523ad0f2d4e0f`, 98 SE `bb133fb8edc9464f38bda9ee94349014eebdfd3164583432304a2e88e1a70652`.

| | First release | OSR2, OSR2.5 | 98 FE | 98 SE |
|---|---|---|---|---|
| The criteria routine (branch targets aside) | the same sequence from `14E5`, with `80000h` at `160B` and 17 (`11h`) at `1626` | the same | the two constants in place | the reference |
| The cut, `(FFFFh >> shift) - 1` sectors | the constant at `11AC` | `11D0` | not read | `1288` |
| `IOSUBSYS\*.vxd` in IOS's loader | present | present | present | present |
| `ISP_INSERT_CALLDOWN` | **one passage less**: the one that gives an earlier `DCB_dmd_preload` entry the new entry's bits | identical | identical | the reference |
| `ScsiPortGetPhysicalAddress`'s 50 bytes in `scsiport.pdr` | present | present | present | present |
| The layer's services (`00010061` `_CopyPageTable`, `00100007` `IOS_Register`) | the first is called by that IOS itself, the second not read | the same | the same | the same |

So 95 cuts as 98 does, on this reading of the code. The layer depends on no service 98 alone has in those two lists; its DDB names SDK version `040A`, and 95's loader was not read to accept it; on the first release the chain of demand bits must be read again. NVMENT on 95 was not run. `DISKTSD.VXD`, `DISKVSD.VXD` of 95 and ME not compared here.

**Windows 3.0, 3.1 and Workgroups 3.11, enhanced mode.** There is no IOS. The VMM's disk interface is BlockDev (the 3.1 DDK's `BLOCKDEV.INC` SHA-256 `bd626f011e0c7dc5c3710b0220a03550410d0de10d6bf53a937612d5017c81bb`: `Register_Device`, `Send_Command`, `Command_Complete`; a command holds a sector, a 32-bit count, a buffer and `BDCF_Scatter_Gather`, with no maximum length and no limit of pieces in the structure). `WDCTRL` is one driver under it for the controllers it knows; a disk it does not know stays on INT 13h (rdc-usb-dos's design record 0010). WINUSB's code says Windows 3.0 has no BlockDev (`src/vxd/platvxd.c` SHA-256 `afb3af6d186087f304cbdada994c013d70381ca426dfe39fa324df5ab69685df`, `fastdisk_init`), and WINUSB 1.4-pre registers one for a BIOS drive from 3.1 (`vxd_bdcmd`: any count, a scatter list, `BDF_Serial_Cmd`). **Inferred, not read**: what VFAT.386, VCACHE and the swap file send, so whether a caller sends large commands at all; the counterpart of a VSD would be the BlockDev driver itself and not a layer over a port driver, and IOS's cutting would not exist to be met. rdc-winwdm (commit `3306873`) has no SCSI port, BlockDev or storage stack on VMM systems (its `wdm_scsi.h` and `src/kernel/scsi.c` help a miniport register on NT); its 3.x stage is designed, not built (its design record 0004, section 3.13). A hosted storage driver there would need a BlockDev client of its own.

**USB storage on those systems.** The cutting is `SCSIPORT.PDR`'s demand, so it does not meet a port driver that is not under it. WINUSB 1.4-pre's own (`src/pdr/winpdr.c` SHA-256 `78d4b2d384b188cc40a2170afa253e5a8b8d8859cffa8a478867f2085145eb8d`) demands `DCB_dmd_physical` and not `phys_sgd`, states 64 KiB and 16 elements, and is limited by what it states. rdc-usb-dos's Windows 95 port driver (its task 11.6) is not written; it can state its own limits and needs no VSD for it. On 98 SE and ME this project's storage goes through NUSB's `USBMPHLP.PDR`; its demand bits were not read. rdc-usb-class-drivers and this repository hold no `DCB` of their own (no match in `src`).

**Who could carry one, ranked.**

1. **Nothing here; the facts to NVMENT's author**, with a one-name claim (`nvment9x`) and the conditions above. Recommended: this project ships no NVMe driver ("No NVMe driver"), and a layer serving another author's disk is that author's to ship.
2. The VSD's own project (xHCI98, GPL-2.0) takes a list of port names: one comparison in `vsd_list.c`, read on hardware once.
3. A VSD of this project's own for any `SCSIPORT.PDR` disk of a stated name list on 98 SE, ME and, after its own reading, 95: new code, a design record, and **a maintainers' decision that "No NVMe driver" does not cover a layer for another author's driver** (question 762).
4. 95: only after its loader and the first release's chain are read and NVMENT runs there.
5. 3.x: no VSD; a BlockDev path for NVMe would be a new driver, in rdc-usb-dos's or rdc-winwdm's plans.

## The plan for the rest

| Step | What | Needs |
|---|---|---|
| P1 | Standby on 7 x86 repeated with a writer and the drive at power-on until a parked unit is met or ten wakes have passed, on the Titan Ridge model too (xHCI98's form); `RdcUsbCmWakePowerUp` read refusing NVMENT's unit; `RdcUsbCmWakeOrder` 1 | The test build of `rdcucm.sys` (its notes); task 9.10 |
| P2 | XP and 2000 hibernation; 2000 whole; XP x64 and 7 x64 (NVMENT's x64 image is test-signed) | Guests and NVMENT's public certificate trusted in the guest alone |
| P3 | 98 SE and ME under the connection manager: plug, pull idle and in flight (default and `HOTPLUG=1`), eject, standby, the start with no interrupt | `RDCUPFW.VXD` (record 0017, step 6) for windows above 4 GB; Phase 9 |
| P4 | The driver's own USB4 connection manager (Alder Lake and ASM4242 models): the same rows | Record 0017's U2, after E1 to E7 |
| P5 | A gap with a real reset, and a different drive, with the removal held back; 98 SE and ME with a drive swapped in a sleep | A harness rule in usb4-emu; task 9.8 |
| P6 | 95 and NT 4.0: NVMENT, a vanished controller and its return; on 95 the request sizes | The 95 and NT guests; Phase 18 for anything under a connection manager |
| P7 | Leg s3's unfinished shutdown: again, with a kernel debugger at the second wake | - |
| P8 | Task 9.13's clauses on a Thunderbolt 3 host and on a USB4 host | Phase 9's exit |
| P9 | On XP and 7 x86 behind the connection manager, compare `QUEUES=1` and `QUEUES=4` (four is already the NT default; up to 252 commands outstanding against 63, README "I/O Model") using concurrent asynchronous writes; verify and record the queue pairs granted and the requests outstanding at the pull, then the failed completions, the removal and the re-plug | The two guests as above |
| P10 | 98 SE: one unaligned large request (byte offset not dword aligned, over 128 KiB) through `RDCUNVSD.VXD` and NVMENT 3.3, the data checked on the host. NVMENT 3.3 bounces unaligned data through a 128 KiB buffer (README "Version history", 3.3); the reading of design record 0029 used dword-aligned offsets only and did not exercise IOS double-buffering | The 98 SE guest; record 0029's VSD |

NVMENT 3.3's release notes (read at its releases page and README) say nothing that changes the three open points of "No notification" (identity after a gap, the missing all-ones tests, the 9x `HOTPLUG` default); the source read there is already that of the 3.3 commit. Inferred from the notes, not from a diff of the source against 3.2.0.0, which is not held.

## Questions

In `docs/roadmap.md`, 760 to 763; none changes question 5, which is the maintainers'.

## Not read

Any real machine; the Titan Ridge, Alder Lake and ASM4242 models; a dock or a chain with the drive; a 4 KiB namespace; polling mode behind the connection manager; more than one controller; the connection manager's own log; NVMENT's `VMD`, `RST` and Alpha parts; `rdcuxhci.sys` beside it. Task 9.13 was open when these readings were recorded. xHCI98's own CM on these models was not read beside it (record 0017, U9).
