# The trimmed NT 3.1 to 4.0 image: rdcuusb.sys read again, and set beside WINUSB 1.4 (its NT line, as it stood at 1.3)

Code removed: the code this record is about, `src/nt` (`rdcuusb.sys`, with `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe`), is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired the NT 3.1 to 4.0 host, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve those systems on rdc-winwdm. The record stays as history; the code is in this repository's history.

The image of `src/nt` as it stands after the changes that followed the first reading (`rdcu-nt-first-image.md`): the settings table trimmed to the twelve entries the HCD-only image reads, the host functions the seam no longer declares cut, six settings given proposed `RdcUsb` names (`RdcUsbDebugPort` among them), `MaxPciBus` and `DisableControllers` read from the registry as `RdcUsbMaxPciBus` and `RdcUsbDisableControllers`, and the version resource made this project's (`src/nt/README.md`). It was read on the four NT guests in QEMU with the first record's checks, twice for each system and controller; then its settings, from `src/nt/rdcuusb.reg` merged in the guest; then its version resource as NT 4.0 shows it. The last part sets these readings beside WINUSB 1.4's baseline (`usbnt-1.3-baseline.md`), the comparison rdc-usb-core's design record 0008, section 7, step 8, asks for. Every reading here is an emulator reading, in QEMU 11.1.0; nothing was read on a real machine.

## Answer

**It reads as the first image did, on all four systems with all three controllers, in both rounds.** On NT 3.1, 3.5, 3.51 and 4.0 SP1, with UHCI, OHCI and EHCI, each read twice: installed as a demand-start service and started with `net start`; the controller found and started; the keyboard, the hub (8 ports) and the mouse and stick behind it enumerated at start (on EHCI the keyboard, mouse and stick on root ports, at high speed); a stick plugged in while it ran seen, and it and the keyboard unplugged seen; no STOP; `net stop` refused, as before (no unload routine). The driver's log over COM1 is the first image's round 2, line for line, on every system and controller, in both rounds: the trimming changed nothing the log shows.

**Its settings are read under their `RdcUsb` names.** The log reaches COM1 only through `RdcUsbDebugPort` (the guests are no longer given `DebugPort`). `rdcuusb.reg` merged with `regedit /s` on NT 4.0 (and its values written one by one on NT 3.1, whose registry editor imports no `.reg` file) changed nothing, as the file intends. `RdcUsbDisableControllers` 1 left a UHCI alone beside an OHCI, and 7 left all three types alone ("no USB host controller found", `net start`: "System error 20"); `RdcUsbMaxPciBus` 0 did not find a UHCI behind a PCI-to-PCI bridge on bus 1, which the default 255 found; `RdcUsbUseInterrupts` 1 connected the interrupt on UHCI, OHCI and EHCI ("irq N connected", and a count of interrupts in the first 20 s), with the same enumeration and hot plug as polling.

**Beside WINUSB 1.4 (its NT line, as it stood at 1.3):** for what both do (load, controller found, enumeration, hub, hot plug), the same, and the log lines that report it are worded alike word for word; the differences are listed below. WINUSB 1.4's storage, keyboard and mouse function has no counterpart in this image yet.

## What was read

| Part | Identified by |
|---|---|
| rdc-usb-windows | commit `21b1bd2e69f21a233f2e74c655644f78e8d7211c` (`src/nt`, `scripts/build-nt.ps1`), the head of `dev` when the image was built; the guest scripts as committed with this record, at the SHA-256 values below |
| rdc-usb-core | its checkout at commit `8bca6e5453136e49da781dd4c7e742eaa2c31c65`, whose `src/include`, `src/common`, `src/uhci`, `src/ohci` and `src/ehci` are those of `389359626bfd1b3a0a328fdf02c5016724df6ab3` (`src/nt/core.commit`), as `build-nt.ps1` checked and reported |
| Compiler, linker, kit | MSVC 6.0 and the NT 4.0 DDK, as `rdcu-nt-first-image.md`; `scripts/build-nt.ps1`: 13 files compiled, one image, no compiler or linker warning |
| The image read | `RDCUUSB.SYS`, 125,232 bytes, SHA-256 `312d79b0f9bef4aa13d5612edd940f9ccbd4e3f458beefad62ccf46f8d34e345`, PE time stamp `0x6b01662d`; 38 imports, within `scripts/imports/rdcuusb.sys-x86.allow` (`check-imports.ps1`), the same 38 as the first image's. The first image was 136,652 bytes |
| Guest scripts | `tests/guests/nt/firstimage/`: `firstimage.py` `6ea9d03218b0f03624fbefec09f89980826b3c841e9a482d69f66a2c7cecea02`, `run.cmd` `8073330050189738c3e96b45fc71285b69a773098b159dc117f14da9e74b927b`, `ntsvc.c` `a658169b478f5bd526301abeac23bf30b7f5f4b9d89040e51c9921df6e0c4f6c` and `build.cmd` `8c1da82744c901111eab33752689caeb1cf42ea25bf06a29dc23734ec153f655` (both unchanged), `ntsvc.exe` `b93cb4aed9e28d143947d0cfb7abaa92c8b5b991d379a167930614a57c7aa0e0` (the first record's). Eleven of round 1's twelve readings (all but NT 3.1 with UHCI) ran a `firstimage.py` that differed from this one in the body of `props` alone, which they do not call |
| `src/nt/rdcuusb.reg` | SHA-256 `7dd0c70a3a58db7b4401a9a3d34000e641fde93705edcb5cba4f15c0033c4000`, as at the commit above |
| Emulator | QEMU 11.1.0 (`qemu-system-i386 --version`: the version QEMU reports, 11.1.0 (commit e470268ff4)) |
| Guests | the installed disks of `nt31-msvc6-nt4ddk-load.md` (NT 3.1 3.10, NT 3.5 3.50, NT 3.51 3.51, NT 4.0 SP1), each read through a fresh qcow2 overlay per reading; the installed disks were not written |

## How it was read

As `rdcu-nt-first-image.md`, "How it was read" (the machine, the controllers and devices at start, the steps in the guest and while it ran, the log from COM1, the results), with these changes to the scripts:

- **`run.cmd`** writes `RdcUsbDebugPort` = 0x3F8 in place of `DebugPort`, which the image no longer reads. Before it, where the floppy holds them: `RDCUUSB.REG`, merged with `start /wait regedit /s` (NT 4.0), the service's key then exported with `regedit /e` to `A:\PARAMS.REG`; `REGSET.CMD` and `SET.CMD`, `ntsvc dword` lines.
- **`firstimage.py floppy`** takes `--reg` (the `.reg` file as `RDCUUSB.REG`), `--regset` (`REGSET.CMD`: one `ntsvc dword` line per value the `.reg` file writes under the service's `Parameters` key, for NT 3.x) and `--set NAME=VALUE` (`SET.CMD`, written after either).
- **`firstimage.py read`** takes a list of controllers in `--hc` (one of each, the devices on the first, the others with none), `--bridge` (the first controller behind a `pci-bridge`) and `--props` (NT 4.0: after `run 2`, the driver file's properties from Explorer, with "Show all files" chosen, and each item of the Version tab).

Rounds 1 and 2 were the same steps from fresh overlays; up to sixteen guests ran at once. NT 3.51 ran with its waits three times as long (`--time-scale 3`), as before.

## Readings

### Per system and controller, both rounds

Each row was read twice (round 1 and round 2); the two rounds read the same, the driver's log line for line and `R1.TXT` and `R2.TXT` line for line. "As the first image" means the driver's log is, line for line, the log of the first record's round 2 for the same system and controller (both images were built on the same day, so the first line's build date is the same).

| System | Controller | Loads | Controller found | Devices at start (speed, address) | Hot plug | Unplug seen | `net stop` | STOP | Log against the first image |
|---|---|---|---|---|---|---|---|---|---|
| NT 4.0 SP1 | UHCI | started, state 4 | UHCI at 00:03.0 (8086:7020), irq 15, io c000, 2 ports | kbd full 1, hub full 2 (8 ports), mouse full 3, stick full 4 | stick, full, addr 5, hub port 3 | stick and keyboard | refused | none | as the first image |
| NT 4.0 SP1 | OHCI | started, state 4 | OHCI at 00:03.0 (106b:003f), irq 12, mem febf1000, 3 ports, revision 10 | the same | the same | stick and keyboard | refused | none | as the first image |
| NT 4.0 SP1 | EHCI | started, state 4 | EHCI at 00:03.0 (8086:24cd), irq 15, mem febf1000, 6 ports, 0 companions | kbd high 1, mouse high 2, stick high 3 (root ports 1-3) | stick, high, addr 4, root port 4 | stick and keyboard | refused | none | as the first image |
| NT 3.51 | UHCI | started, state 4 | UHCI at 00:03.0, irq 10, io c000, 2 ports | as NT 4.0's UHCI | as NT 4.0's | stick and keyboard | refused | none | as the first image |
| NT 3.51 | OHCI | started, state 4 | OHCI at 00:03.0, irq 11, mem febf1000, 3 ports, revision 10 | as NT 4.0's OHCI | as NT 4.0's | stick and keyboard | refused | none | as the first image |
| NT 3.51 | EHCI | started, state 4 | EHCI at 00:03.0, irq 10, mem febf1000, 6 ports, 0 companions | as NT 4.0's EHCI | as NT 4.0's | stick and keyboard | refused | none | as the first image |
| NT 3.5 | UHCI | started, state 4 | UHCI at 00:04.0, irq 11, io c100, 2 ports | as NT 4.0's UHCI | as NT 4.0's | stick and keyboard | refused | none | as the first image |
| NT 3.5 | OHCI | started, state 4 | OHCI at 00:04.0, irq 11, mem febf4000, 3 ports, revision 10 | as NT 4.0's OHCI | as NT 4.0's | stick and keyboard | refused | none | as the first image |
| NT 3.5 | EHCI | started, state 4 | EHCI at 00:04.0, irq 11, mem febf4000, 6 ports, 0 companions | as NT 4.0's EHCI | as NT 4.0's | stick and keyboard | refused | none | as the first image |
| NT 3.1 | UHCI | started, state 4 | UHCI at 00:03.0, irq 10, io c000, 2 ports; PCI through ports 0CF8/0CFC | as NT 4.0's UHCI | as NT 4.0's | stick and keyboard | refused | none | as the first image |
| NT 3.1 | OHCI | started, state 4 | OHCI at 00:03.0, irq 11, mem febf1000, 3 ports, revision 10; PCI through ports | as NT 4.0's OHCI | as NT 4.0's | stick and keyboard | refused | none | as the first image |
| NT 3.1 | EHCI | started, state 4 | EHCI at 00:03.0, irq 10, mem febf1000, 6 ports, 0 companions; PCI through ports | as NT 4.0's EHCI | as NT 4.0's | stick and keyboard | refused | none | as the first image |

`R1.TXT` and `R2.TXT` differ from the first image's in one line, the value written: `NTSVC dword RdcUsbDebugPort 000003F8` in place of `NTSVC dword DebugPort 000003F8`. As before, `net stop` answered "The requested pause or stop is not valid for this service." everywhere, `net`'s exit code 1 on NT 3.1, 3.51 and 4.0 and 0 on NT 3.5 for the same message, the service still running afterwards (state 4). QEMU's log of guest errors (`-d guest_errors`) held nothing in any reading of this record. Every guest was at its command prompt when QEMU was quit.

Before the rounds, two readings were run as a trial of the changed scripts: NT 3.1 with UHCI, and the NT 4.0 settings reading with three controllers below. Round 1's own start of NT 3.1 with UHCI failed while the trial still held its folder, and it was run again. The trial's NT 3.1 reading read the same as both rounds, and its NT 4.0 reading the same as the settings reading but for the Version tab, which it did not reach (Explorer hid the `.sys` file; `props` was changed to choose "Show all files"); neither is counted.

### The settings

Each line read once, in a guest of its own (the image reads its settings once, in `DriverEntry`, and cannot be stopped). "Merged": `rdcuusb.reg` merged with `regedit /s` on NT 4.0, or its twelve values written by `ntsvc dword` on NT 3.1; then the values in the second column; then `RdcUsbDebugPort` 0x3F8 and `RdcUsbDebugLevel` 2, as in every reading. The devices were on the first controller listed, as above.

| System | Controllers (QEMU) | Written after the merge | What the driver did |
|---|---|---|---|
| NT 4.0 | UHCI, OHCI, EHCI, three devices | nothing | found all three ("found UHCI at 00:03.0", "found OHCI at 00:04.0 (106b:003f) irq 16", "found EHCI at 00:05.0 (8086:24cd) irq 23"), started each (2, 3 and 6 ports), the devices on the UHCI enumerated and the hot plug seen as above; `A:\PARAMS.REG` (the service's key exported after the merge) held the twelve values at the file's defaults but `RdcUsbDebugPort`, 0x3F8; the Version tab read (below) |
| NT 3.1 | UHCI, OHCI, EHCI | nothing | the same: all three found and started (OHCI and EHCI irq 11), the same devices and hot plug |
| NT 4.0 | OHCI, UHCI | `RdcUsbDisableControllers` 1 | "found OHCI at 00:03.0" alone: the UHCI at 00:04.0 left alone, no line about it; the devices on the OHCI enumerated, hot plug seen |
| NT 4.0 | UHCI, OHCI, EHCI | `RdcUsbDisableControllers` 7 | "no USB host controller found"; `net start`: "System error 20 has occurred. The system cannot find the device specified."; service state 1 (stopped), exit code 0x14 (20) |
| NT 4.0 | UHCI behind a `pci-bridge` | nothing (`RdcUsbMaxPciBus` 255) | "found UHCI at 01:01.0 (8086:7020) irq 11 io 0000c000", started, devices and hot plug as above |
| NT 4.0 | UHCI behind a `pci-bridge` | `RdcUsbMaxPciBus` 0 | "no USB host controller found"; `net start` "System error 20", as above |
| NT 3.1 | UHCI behind a `pci-bridge` | nothing | "found UHCI at 01:01.0 (8086:7020) irq 11", through ports 0CF8/0CFC; started, devices and hot plug as above |
| NT 3.1 | UHCI behind a `pci-bridge` | `RdcUsbMaxPciBus` 0 | "no USB host controller found"; `net start` failed; state 1, exit code 0x14 |
| NT 4.0 | UHCI | `RdcUsbUseInterrupts` 1 | "UHCI: irq 15 connected", then "UHCI: 185 interrupts in the first 20 s"; devices, hot plug and unplug as polled |
| NT 4.0 | OHCI | `RdcUsbUseInterrupts` 1 | "OHCI: irq 12 connected", "OHCI: 171 interrupts in the first 20 s"; the same |
| NT 4.0 | EHCI | `RdcUsbUseInterrupts` 1 | "EHCI: irq 15 connected", "EHCI: 40 interrupts in the first 20 s"; the same |
| NT 3.1 | UHCI | `RdcUsbUseInterrupts` 1 | "UHCI: irq 10 connected", "UHCI: 177 interrupts in the first 20 s"; the same |

In every reading but the two that found no controller the service was running at the end and `net stop` was refused; where no controller was found `net stop` answered "The rdcuusb service is not started.". No STOP in any. Without `RdcUsbUseInterrupts` no reading logged an "irq ... connected" line: every reading of the table above polled.

With three controllers on NT 4.0 the OHCI's and EHCI's interrupt lines read from PCI configuration were 16 and 23; they were polled, and whether the driver can connect them was not read.

The other settings (`RdcUsbVendorConfig`, `RdcUsbUsb3Hubs`, `RdcUsbFastPollUs`, `RdcUsbClockCheck`, `RdcUsbTimerResolution`, `RdcUsbNoPollTimer`, `RdcUsbBootWaitMs`) were written at their defaults by the merge and not changed; that the driver reads them under these names was not shown by an effect. `RdcUsbDebugLevel` was 2 throughout.

### The version resource, as NT 4.0 shows it

Read twice: once by hand (the driver copied to `System32\drivers`, Explorer's properties of the file), once by `firstimage.py --props` in the NT 4.0 settings reading with three controllers; the same both times. The Version tab: File version `0.1.0.0`; Description `USB Host Controller Driver for Windows NT (RDC)`; Copyright `Copyright (c) 2026 Retro Driver Consortium`; Company Name `Retro Driver Consortium`; Internal Name `rdcuusb.sys`; Language `English (United States)`; Original Filename `rdcuusb.sys`; Product Name `RDC USB host controller driver for Windows NT`; Product Version `0.1.0.0`. The strings are the drafts `src/nt/README.md` lists. NT 3.x's File Manager shows no version resource; it was not read there.

## Against WINUSB 1.4 (its NT line, as it stood at 1.3) as released

WINUSB 1.4's baseline (`usbnt-1.3-baseline.md`) and this image's readings, on the same four guests, the same QEMU, the same controller models. Limited to what both do: load, controller found, enumeration, hub, hot plug of a stick. WINUSB 1.4's storage (a drive letter, files read and written), keyboard and mouse function, its audio device and its PS/2 driver have no counterpart in this image yet: it registers no class driver, and those rows of the baseline are not compared. WINUSB 1.4's xHCI and EHCI-with-companions machines have no reading here (this image has no xHCI core, and EHCI with companions was not read).

WINUSB 1.4's log was read from its `usbtree /dump` files (`T1.TXT` after start, `TH1.TXT` and `TH2.TXT` after the hot plug and unplug) kept from the baseline's runs, this image's from COM1. One baseline reading per pair (NT 3.5 UHCI and NT 3.1 OHCI twice).

| System | Controller | Loads: WINUSB 1.4 / this image | Controller found: the same line? | Enumeration at start | Hub | Hot plug in / out |
|---|---|---|---|---|---|---|
| NT 4.0 SP1 | UHCI | boot start, running / demand start, running | yes, word for word and number for number | all devices, both | "hub with 8 ports", both | both: seen, "device N: removed" |
| NT 4.0 SP1 | OHCI | running / running | WINUSB 1.4's dump was not written there (its first large write had stopped QEMU's OHCI); not compared | WINUSB 1.4: keyboard and mouse worked, stick read / this image: all | WINUSB 1.4 not read / this image: yes | WINUSB 1.4: did not finish / this image: seen |
| NT 4.0 SP1 | EHCI alone | running / running | yes | all, both (no hub on EHCI alone) | n/a | both seen |
| NT 3.51 | UHCI | running / running | yes | all, both | both | both seen |
| NT 3.51 | OHCI | running / running | WINUSB 1.4: no dump | WINUSB 1.4: keyboard and mouse worked, stick read / this image: all | WINUSB 1.4 not read / this image: yes | WINUSB 1.4 not read / this image: seen |
| NT 3.51 | EHCI alone | running / running | yes | all, both | n/a | both seen |
| NT 3.5 | UHCI | running / running | yes (00:04.0, irq 11, io c100) | all, both | both | both seen |
| NT 3.5 | OHCI | running / running | WINUSB 1.4: no dump | WINUSB 1.4: keyboard, mouse, stick read / this image: all | WINUSB 1.4 not read / this image: yes | WINUSB 1.4 not read / this image: seen |
| NT 3.5 | EHCI alone | running / running | yes | all, both | n/a | both seen |
| NT 3.1 | UHCI | running / running | yes, with "PCI configuration through ports 0CF8/0CFC" in both | all, both | both | both seen |
| NT 3.1 | OHCI | running / running | yes: "found OHCI at 00:03.0 (106b:003f) irq 11 mem febf1000", "ohci: 3 ports, revision 10" | all, both | both | WINUSB 1.4: did not finish (after "ohci: unrecoverable error") / this image: seen |
| NT 3.1 | EHCI alone | running / running | yes | all, both | n/a | both seen |

**OHCI.** WINUSB 1.4 failed on OHCI on all four systems at its first large write to the stick: QEMU logged "ohci: Too many endpoint descriptors in loop" and WINUSB 1.4 "ohci: unrecoverable error" (the baseline, "Failures, with their evidence", 1). That is a limit of QEMU 11.1's OHCI emulation on OUT transfers of more than 33 packets (QEMU commit `98e5a8eb4fb9145e9dc336b297ec14390ce88ff9`), an emulator limit. This image cannot reach it: with no storage it makes no bulk OUT transfer of that size, only the control transfers of enumeration and the hub's interrupt transfers. That OHCI reads clean here therefore says nothing about large writes through the core's OHCI code; it is not a difference in behaviour that this comparison can claim.

**Differences in behaviour,** other than what the missing class drivers explain:

1. **Start.** WINUSB 1.4 is installed by its `usbinst` as a boot-start service in group `SCSI miniport` and loaded at boot; this image was installed as a demand-start service and started with `net start` after logon. Neither was read the other way.
2. **No controller.** With no USB controller (here made by `RdcUsbDisableControllers` 7 or `RdcUsbMaxPciBus` 0) this image logs "no USB host controller found" and returns from `DriverEntry` with no device (`net start`: "System error 20"); WINUSB 1.4 (its NT line, as it stood at 1.3) went on as a PS/2 keyboard and mouse driver (`src/nt/README.md`, "The reductions": "No USB controller"). The baseline did not read WINUSB 1.4 without a controller.
3. **Interrupts.** Both connect the interrupt only when asked (`UseInterrupts` for WINUSB 1.4, `RdcUsbUseInterrupts` here) and log it with the same words ("UHCI: irq 15 connected"; "UHCI: N interrupts in the first 20 s"). The counts differ: in the first 20 s WINUSB 1.4's UHCI took 326 (NT 3.1), 493 (NT 3.5), 553 (NT 3.51) and 663 (NT 4.0) interrupts, this image's 177 (NT 3.1) and 185 (NT 4.0), with a stick, a hub, a keyboard and a mouse there and no class driver polling them; why was not read. WINUSB 1.4's interrupts were read on UHCI and xHCI only; this image's OHCI and EHCI interrupt readings have no WINUSB 1.4 counterpart.
4. **Stop.** Both refuse `net stop`: neither sets an unload routine. The baseline did not try `net stop`; this is read from WINUSB 1.4's `DriverEntry`, as the first record says.
5. **Unplugging the keyboard** was read here only ("device 0: removed"); the baseline unplugged only the stick.

**Log wording.** Every line that reports what both do is the same text: the controller line ("found UHCI at 00:03.0 (8086:7020) irq 15 io 0000c000"), the ports line ("uhci: 2 ports at io c000", "ohci: 3 ports, revision 10", "ehci: 6 ports, 0 companion controller(s)"), NT 3.1's "PCI configuration through ports 0CF8/0CFC", "timer resolution: left to usbmon", each device's line ("device N: VID:PID class CC, SPEED speed, HC port P depth 0, addr A", or "... HC port P hub port H, addr A"), its strings line ("device N: QEMU QEMU USB ..."), "hub with 8 ports", "initialization complete", "device N: removed", and the interrupt lines; each line carries the prefix `usbnt: ` in both. The device numbers and addresses differ because the devices are placed differently (WINUSB 1.4's baseline: the stick on root port 1, the hub on port 2 with the keyboard, mouse and an audio device; here: the keyboard on root port 1, the hub on port 2 with the mouse and the stick). What differs is not a rename:

- The first line: "USB driver 1.3 for Windows NT 3.1-4.0, build ..." against "USB driver 0.1.0.0 for Windows NT 3.1-4.0, build ...": the version (this project's 0.1.0.0 from `rdcu_version.h`) and the compiler's build date (`__DATE__`, left out here).
- This image's second line, "host controllers only: no class driver registered, no storage, input, audio or client device created", which WINUSB 1.4 has not.
- For each device but the hub, this image's "no driver for this device (no class driver in this build)" where WINUSB 1.4 names the class it bound ("mass storage, subclass 06 protocol 50, 1 LUN(s), 64 KB per command", "keyboard", "mouse, 5 buttons, wheel", the audio lines).
- WINUSB 1.4's lines of its other parts, between the controller and the devices and after "initialization complete", which this image has not: "acpi: 5 tables ...", "aml: ... named objects ...", "SCSI port N created, 4 slot(s)", "keyboard port 0, pointer port 0", "ps2: controller ccb 71, ...", "slot N: placeholder done ...", "msc 0 lun 0: ...", "pointer class driver connected", "keyboard class driver connected", and its disk lines.
- With several controllers this image logs each "found" line first and then each controller's ports line in the order it starts them (EHCI, UHCI, OHCI); the baseline had one controller per machine but for EHCI with companions, not read here.

## Not read

- **EHCI with companion controllers**, a full-speed device or hub on an EHCI port, and **xHCI** (the image has no xHCI core).
- **The service started at boot** (start type 0, 1 or 2), and **a shutdown or restart** with the service running: WINUSB 1.4's baseline loads at boot and was read through restart and shutdown; this image was not.
- **The settings without an observable effect here** (above), `RdcUsbDebugLevel` other than 2, and `RdcUsbDebugPort` 0 (the log through `DbgPrint` to a kernel debugger).
- **Interrupts on NT 3.5 and 3.51**, and on OHCI and EHCI on NT 3.x; interrupt lines above 15.
- **Anything a class driver would do:** no device was used.
- **Real machines, multiprocessor kernels:** none.
- **Repeats:** each system and controller twice; each settings reading once; the version resource twice, on NT 4.0 only.

## The image with the settings' names decided

After the maintainers decided the setting names (`src/nt/README.md`, "The settings"), rdc-usb-core's `usbdisc.c` asks for `RdcUsbMaxPciBus` and `RdcUsbDisableControllers` by those names, the settings table maps no name, and it holds one more setting, `RdcUsbOhciOutPackets`, the OHCI core's test setting (rdc-usb-core's design record 0009). That image was read once per line below, a single reading each, emulator readings in QEMU 11.1.0, with the scripts and steps above.

| Part | Identified by |
|---|---|
| rdc-usb-windows | commit `770660c` on `dev` (`src/nt` as committed in `b6df79b`; `src/nt/core.commit` at rdc-usb-core `259f46bb0704986709d64923d87b3ba903085bc5`) |
| The image read | `RDCUUSB.SYS`, 126,036 bytes, SHA-256 `2faf61ef8cab263ab53b20db7c3f17c1f4af5415ed3de5f063fbeeff1784d003`, built by `scripts/build.ps1` (BUILD PASSED); 38 imports, within the list |
| `src/nt/rdcuusb.reg` | SHA-256 `753cb3ac2e4470cb6d9d7d0e12dfe04d0befc8af96d34c0e351ef22e781fb7aa` (thirteen values) |
| Guest scripts, `ntsvc.exe`, guests | as above, unchanged; the NT 3.1 and NT 4.0 SP1 disks through fresh qcow2 overlays |

Every reading merged `rdcuusb.reg` (`--reg` on NT 4.0, `--regset` on NT 3.1) before the values in the second column.

| System | Controllers (QEMU) | Written after the merge | What the driver did |
|---|---|---|---|
| NT 4.0 SP1 | UHCI | nothing | started, state 4; the keyboard, the hub (8 ports) and the mouse and stick behind it enumerated, the stick plugged in and it and the keyboard unplugged seen; `net stop` refused. The log line for line the log of round 2 above for the same system and controller (the build date aside) |
| NT 4.0 SP1 | OHCI | `RdcUsbOhciOutPackets` 32 | "ohci: OUT transfers in parts of at most 32 packets" after "ohci: 3 ports, revision 10"; otherwise the log line for line round 2's; `A:\PARAMS.REG` held `RdcUsbOhciOutPackets` 0x20 |
| NT 3.1 | UHCI | nothing | as NT 4.0's UHCI; the log line for line round 2's |
| NT 3.1 | OHCI | `RdcUsbOhciOutPackets` 32 | as NT 4.0's OHCI: the same added line, the rest round 2's |
| NT 4.0 SP1 | OHCI, UHCI | `RdcUsbDisableControllers` 1 | "found OHCI at 00:03.0" alone, the UHCI at 00:04.0 left alone; devices and hot plug as above |
| NT 3.1 | OHCI, UHCI | `RdcUsbDisableControllers` 1 | the same |
| NT 4.0 SP1 | UHCI behind a `pci-bridge` | nothing (`RdcUsbMaxPciBus` 255) | "found UHCI at 01:01.0 (8086:7020) irq 11 io 0000c000", started, devices and hot plug as above |
| NT 4.0 SP1 | UHCI behind a `pci-bridge` | `RdcUsbMaxPciBus` 0 | "no USB host controller found"; `net start` failed, state 1, exit code 0x14 |
| NT 3.1 | UHCI behind a `pci-bridge` | nothing | as NT 4.0's, through ports 0CF8/0CFC |
| NT 3.1 | UHCI behind a `pci-bridge` | `RdcUsbMaxPciBus` 0 | "no USB host controller found"; `net start` failed, state 1, exit code 0x14 |

No STOP in any reading; no error line in the driver's log; QEMU's log of guest errors held nothing; each QEMU ended by the script. The OHCI readings make no large OUT transfer (the image has no storage), so the budget's effect on one was not read here; rdc-usb-core's harness reads it. Not read with this image: NT 3.5 and 3.51, EHCI, `RdcUsbUseInterrupts`, and a second reading of any line.
