# The first NT 3.1 to 4.0 image: rdcuusb.sys, HCD-only, on Windows NT 3.1, 3.5, 3.51 and 4.0

Code removed: the code this record is about, `src/nt` (`rdcuusb.sys`, with `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe`), is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired the NT 3.1 to 4.0 host, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve those systems on rdc-winwdm. The record stays as history; the code is in this repository's history.

The reading of rdc-usb-core's design record 0008, section 7, step 8, the rdc-usb-windows half: WINUSB 1.4's NT host files in `src/nt`, reduced, linked with rdc-usb-core's UHCI, OHCI and EHCI cores and their shared layer into one driver image for NT 3.1 to 4.0, and read on the four NT guests in QEMU. Every reading here is an emulator reading. Each system and controller was read twice, once with each of two images that differ only in the driver's name (below): the image under the working name `rdcunt.sys`, then under the name decided, `rdcuusb.sys` (maintainers: "Accept all three", put to them as: the NT driver named rdcuusb.sys). Nothing was read on a real machine.

## Answer

**It links and runs on all four systems with all three controllers.** The image built with MSVC 6.0 and the NT 4.0 DDK, linked at 0x200 alignment, imports nothing NT 3.1 lacks. On NT 3.1, 3.5, 3.51 and 4.0 SP1 it was installed as a demand-start service and started with `net start`; it found the one controller QEMU gave it (UHCI, OHCI or EHCI), started it, enumerated every device attached at start, a hub and the two devices behind it included, at the speeds and addresses below, logged "no driver for this device (no class driver in this build)" for every device but the hub, saw a stick plugged in behind the hub (on EHCI on a root port) while it ran, and saw it and the keyboard unplugged. No STOP. It could not be stopped: `net stop` answered "The requested pause or stop is not valid for this service." on every system, as the image, like WINUSB 1.4, sets no unload routine; the service stayed running.

## What was read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/src-nt`: commit `11294fd` (the source of `rdcuusb.sys`: `src/nt`, `scripts/build-nt.ps1`), and `86c2524` before it (`rdcunt.sys`'s, below); the guest scripts in `tests/guests/nt/firstimage/` were read before they were committed, at the SHA-256 values below |
| rdc-usb-core | commit `389359626bfd1b3a0a328fdf02c5016724df6ab3` (`src/nt/core.commit`), its `src/include`, `src/common`, `src/uhci`, `src/ohci`, `src/ehci` |
| WINUSB 1.4 (its NT line, as it stood at 1.3) | 1.3, https://github.com/ages2001/USBNT, commit `bf571d257a2d3527edfa154f171f9290072ec799`, the files `src/nt/ARRIVAL.tsv` lists |
| Compiler, linker, kit | MSVC 6.0 (`cl` 12.00.8804, `link` 6.00.8447) and the NT 4.0 DDK 4.00.1381 (`build.exe`, `makefile.def`, `ntoskrnl.lib`, `hal.lib`), as `nt31-msvc6-nt4ddk-load.md` identifies them; driven by `scripts/build-nt.ps1` |
| The images read | Round 2: `RDCUUSB.SYS`, 136,652 bytes, SHA-256 `a2dd44bff2f3fdc138e107ae3a21ea10bca3eb3d54128006f9339d78b60ca1d0`, built from commit `11294fd`. Round 1: `RDCUNT.SYS`, 136,652 bytes, SHA-256 `fa2bbabcf1afb3b9e2497cfbf4e86e4412d00d3207fc23493b37dafb22d61b62`, built from the working tree before commit `86c2524`, which differed from it in the white space of four lines of `ntos.c` (the image built again from that commit differs from it in the PE time stamp, the checksum and the three debug directory entries' time stamps alone). The two images differ, byte by byte, in those time stamps and the checksum, the version resource's `OriginalFilename` (`rdcunt.sys`, `rdcuusb.sys`) and the image path in the debug directory: their code and data are the same |
| PE header | section and file alignment 0x200 / 0x200; OS 4.00, image 4.00, subsystem 3.10; image base 0x10000 |
| Guest scripts | round 2: `firstimage.py` `128adf900fbb9fbef65c5577c0e73acb0524c570aeb59e8c8a5a8e898ffa72cd`, `run.cmd` `2ae2f0307e703c7582508542a8cee836766c5fa2cede9291009888cb54ec7145`; round 1: `firstimage.py` `03f3bf4876b3cb563a038fce777171d860b101d2d1dbbf918c5fdc2cfb90f48e`, `run.cmd` `49467991f9b60ebca36e658acfebd1b83ad6b62016eb8838616a7f111bbcf11a`, the same but for the driver's and the service's name, `rdcunt` (the first reading of round 1, NT 4.0 with UHCI, ran them with LF endings, the same text); both rounds `ntsvc.c` `a658169b478f5bd526301abeac23bf30b7f5f4b9d89040e51c9921df6e0c4f6c`, `build.cmd` `8c1da82744c901111eab33752689caeb1cf42ea25bf06a29dc23734ec153f655`, with CRLF endings; `ntsvc.exe` built by `build.cmd`, `b93cb4aed9e28d143947d0cfb7abaa92c8b5b991d379a167930614a57c7aa0e0`; `tests/guests/nt/ntvm.py` with the overlay, machine and further-arguments change |
| Emulator | QEMU 11.1.0 (`qemu-system-i386 --version`: the version QEMU reports, 11.1.0 (commit e470268ff4)) |
| Guests | the installed disks of `nt31-msvc6-nt4ddk-load.md` (NT 3.1 3.10, NT 3.5 3.50, NT 3.51 3.51, NT 4.0 SP1), each read through a qcow2 overlay; the installed disks were not written |

## The build

`scripts/build-nt.ps1` with `-CoreDir` the core's checkout, `-Msvc` MSVC 6.0 and `-Ddk` the NT 4.0 DDK's `ddk` folder: 13 units (`usbutil.c`, `dmapool.c`, `usbxfer.c`, `usbclass.c`, `usbenum.c`, `usbdisc.c`, `usbhub.c`, `hcehci.c`, `hcuhci.c`, `hcohci.c`, `ntos.c`, `ntmain.c`, `usbnt.rc`), no warning, one image, no linker warning. What it took, in the order the compiles and the link found it (`src/nt/README.md`, "The reductions", has each with its reason):

1. The reductions record 0008 predicts: the class headers of `ntdrv.h` replaced by `ntddk.h` and the core's `usbnt.h`; `ntmain.c`'s calls into the files not brought, `UsbPciRelocateAll`, `UsbScsiInit` and `UsbPollWantMs` gone; the version from `rdcu_version.h`; `SOURCES` listing the files present; `ntos.c`'s events through a wrapper in the seam's opaque `OS_EVENT`; `OsNotifyChange` defined in the host.
2. `ULONG_PTR`: the first build stopped at `ntos.c(322) : error C2065: 'ULONG_PTR' : undeclared identifier` (31 errors in `ntos.c`, every other unit compiled). rdc-usb-core's candidate `usbos.h` defined it for the NT 4.0 DDK; its `src/include/usbos.h` includes no kit header and does not. Defined in `ntdrv.h` under the same condition.
3. `OS_IRQL`: the next build warned, `ntos.c(607) : warning C4244: 'function' : conversion from 'unsigned long ' to 'unsigned char ', possible loss of data` and C4761, at `OsUnlock` and `OsLower`, since the core's `OS_IRQL` is 32 bits; a cast to `KIRQL`.
4. The link's output folder: `makefile.def` links into `$(TARGETPATH)\i386\$(DDKBUILDENV)` (its line 285), so with `TARGETPATH=obj` the link failed, `LNK1104: cannot open file "obj\i386\free\rdcunt.sys"` (the working name then), until the script made that folder.

Nothing in rdc-usb-core needed a change: every core unit compiled with no warning, and the link left no name unresolved. The event wrapper's assertions in `ntos.c` compiled: its size at most `OS_EVENT`'s 32 bytes, its alignment at most a pointer's (rdc-usb-core's `tests/compile/seam_ntkit.c` reads the same wrapper as 20 bytes aligned to 4 with this kit, its record 0008, section 10).

## The imports, per NT version

`scripts\check-imports.ps1 -Path out\nt\x86\rdcuusb.sys -Report`: 38 imports, the same for both images. Set against each system's own `NTOSKRNL.EXE` and `HAL.DLL` with `tests/guests/nt/checkexports.py`, the files expanded with 7-Zip from `I386\` of each install image (as in `nt31-msvc6-nt4ddk-load.md`; kernel versions 3.10.5098.1, 3.50.800.1, 3.51.1025.1, 4.0.1381.1). "calls.csv": the row is also in `docs/gap-analysis/calls.csv`, which marks it present on all four; the other 16 are not in that table.

| Import | NT 3.1 | NT 3.5 | NT 3.51 | NT 4.0 SP1 | calls.csv |
|---|---|---|---|---|---|
| `hal.dll!HalGetInterruptVector` | yes | yes | yes | yes | |
| `hal.dll!HalTranslateBusAddress` | yes | yes | yes | yes | |
| `hal.dll!KeAcquireSpinLock` | yes | yes | yes | yes | |
| `hal.dll!KeGetCurrentIrql` | yes | yes | yes | yes | yes |
| `hal.dll!KeReleaseSpinLock` | yes | yes | yes | yes | |
| `hal.dll!KeStallExecutionProcessor` | yes | yes | yes | yes | yes |
| `hal.dll!READ_PORT_UCHAR` | yes | yes | yes | yes | |
| `hal.dll!READ_PORT_ULONG` | yes | yes | yes | yes | yes |
| `hal.dll!READ_PORT_USHORT` | yes | yes | yes | yes | |
| `hal.dll!WRITE_PORT_UCHAR` | yes | yes | yes | yes | |
| `hal.dll!WRITE_PORT_ULONG` | yes | yes | yes | yes | yes |
| `hal.dll!WRITE_PORT_USHORT` | yes | yes | yes | yes | |
| `ntoskrnl.exe!DbgPrint` | yes | yes | yes | yes | yes |
| `ntoskrnl.exe!ExAllocatePool` | yes | yes | yes | yes | |
| `ntoskrnl.exe!ExFreePool` | yes | yes | yes | yes | yes |
| `ntoskrnl.exe!IoCompleteRequest` | yes | yes | yes | yes | |
| `ntoskrnl.exe!IoConnectInterrupt` | yes | yes | yes | yes | yes |
| `ntoskrnl.exe!KeDelayExecutionThread` | yes | yes | yes | yes | yes |
| `ntoskrnl.exe!KeGetCurrentThread` | yes | yes | yes | yes | yes |
| `ntoskrnl.exe!KeInitializeDpc` | yes | yes | yes | yes | yes |
| `ntoskrnl.exe!KeInitializeEvent` | yes | yes | yes | yes | yes |
| `ntoskrnl.exe!KeInitializeSpinLock` | yes | yes | yes | yes | yes |
| `ntoskrnl.exe!KeInitializeTimer` | yes | yes | yes | yes | yes |
| `ntoskrnl.exe!KeInsertQueueDpc` | yes | yes | yes | yes | yes |
| `ntoskrnl.exe!KeQueryTickCount` | yes | yes | yes | yes | |
| `ntoskrnl.exe!KeQueryTimeIncrement` | yes | yes | yes | yes | yes |
| `ntoskrnl.exe!KeResetEvent` | yes | yes | yes | yes | |
| `ntoskrnl.exe!KeSetEvent` | yes | yes | yes | yes | yes |
| `ntoskrnl.exe!KeSetPriorityThread` | yes | yes | yes | yes | |
| `ntoskrnl.exe!KeSetTimer` | yes | yes | yes | yes | yes |
| `ntoskrnl.exe!KeWaitForSingleObject` | yes | yes | yes | yes | yes |
| `ntoskrnl.exe!MmAllocateContiguousMemory` | yes | yes | yes | yes | |
| `ntoskrnl.exe!MmGetPhysicalAddress` | yes | yes | yes | yes | |
| `ntoskrnl.exe!MmIsAddressValid` | yes | yes | yes | yes | |
| `ntoskrnl.exe!MmMapIoSpace` | yes | yes | yes | yes | yes |
| `ntoskrnl.exe!PsCreateSystemThread` | yes | yes | yes | yes | yes |
| `ntoskrnl.exe!RtlQueryRegistryValues` | yes | yes | yes | yes | yes |
| `ntoskrnl.exe!ZwClose` | yes | yes | yes | yes | yes |

**No import NT 3.1 lacks.** The `Kf` and `Iof` names the NT 4.0 DDK's headers substitute (`KfAcquireSpinLock`, `KfReleaseSpinLock`, `IofCompleteRequest`) are not imported: WINUSB 1.4's `ntdrv.h` undefines those macros and declares the stdcall functions, and the core's units call no kernel function. The image looks up four entry points by name at run time, which are not imports: `HalGetBusDataByOffset` and `HalSetBusDataByOffset` (on NT 3.1 not found, and PCI configuration goes through ports 0CF8/0CFC, which the NT 3.1 logs say), `HalQueryRealTimeClock` and `ExSetTimerResolution` (not found on any of the four: "timer resolution: left to usbmon"). `ntsvc.exe`'s imports from `kernel32.dll` and `advapi32.dll` are exported by all four as well. The draft import list is `scripts/imports/rdcuusb.sys-x86.allow`; `check-imports.ps1` passes the image against it.

## How it was read

`tests/guests/nt/firstimage/` (its `README.md` row and section in `tests/guests/nt/README.md`). For each system and controller, a fresh qcow2 overlay on the installed disk, and:

- **Machine:** as `tests/guests/nt/README.md`, "Machine options" (`-machine pc`, `-cpu pentium`, 64 MB, one processor; NT 3.51 `-cpu pentium,-apic` and `-icount shift=auto,sleep=on`; NT 3.5 its CD on the NCR 53C810 adapter, as it was installed), with `-serial file:` for COM1, a `secondary-vga` head and the USB controller and devices below.
- **Controllers and devices at start:** `piix3-usb-uhci` (2 root ports) or `pci-ohci` (3): `usb-kbd` on root port 1, `usb-hub` on root port 2 with `usb-mouse` on its port 1 and `usb-storage` (a 16 MB raw image) on its port 2. `usb-ehci` alone (6 ports, no companion controller; QEMU's hub is full speed and attaches to no EHCI port): `usb-kbd`, `usb-mouse`, `usb-storage` on root ports 1, 2 and 3. The USB keyboard is bound to the second head, so that the monitor's `sendkey` reaches the PS/2 keyboard the guest is driven with.
- **In the guest:** logon as Administrator with a blank password, a command prompt, `a:\run 1`: the driver copied to `System32\drivers`, the service created by `ntsvc.exe` (`rdcuusb`; in round 1 `rdcunt`, the image `RDCUNT.SYS`) (kernel driver, demand start), `DebugPort` = 0x3F8 and `RdcUsbDebugLevel` = 2 written under its `Parameters` key, `net start`, the service's state queried.
- **While it ran:** 10 s, then `device_add` of a second `usb-storage` (an 8 MB raw image) behind the hub on its port 3 (on EHCI on root port 4); 30 s; `device_del` of it; 20 s; `device_del` of the keyboard (root port 1); 20 s; `a:\run 2`: `net stop` and the state queried. NT 3.51's waits three times as long (`--time-scale 3`).
- **The log:** the image writes each log line to the 16550 at `DebugPort` (`ntos.c`'s `OsLogStr`, polled, 115200 baud, 8N1), read from the file QEMU writes for COM1. Without the control device the log is readable only from the serial port, or with `DebugPort` 0 by a kernel debugger: WINUSB 1.4's other ways to read it out are not in the HCD-only image: `OsLogRead` keeps the last 32 KB, but the control device that served `IOCTL_USBNT_GET_LOG` (`ntinput.c`, for WINUSB 1.4's `usbtree /dump`) is not carried; with `DebugPort` 0 the lines go to `DbgPrint`, which needs a kernel debugger. The log level was 2 (`LOG_INFO`), WINUSB 1.4's default. The prefix of every line is `usbnt: `, rdc-usb-core's `usbutil.c` as it came (its record 0008, question 6); it is left out below.
- **Results** from `A:\R1.TXT` and `A:\R2.TXT` on the floppy, read on the host, every screen as a PNG, the VGA text memory after `run 1` and at the end, and QEMU's `info usb`. QEMU was quit by QMP at the end and its process waited for.

## Readings

### Per system and controller

The two rounds read the same: the driver's log line for line (both images were built the same day, so even the first line's build date is the same), and `R1.TXT` and `R2.TXT` line for line but the service's name; one row stands for both.

| System | Controller | Loads | Controller found | Devices at start (speed, address) | Hot plug behind the hub | Unplug seen | `net stop` | STOP |
|---|---|---|---|---|---|---|---|---|
| NT 4.0 SP1 | UHCI | started, state 4 | UHCI at 00:03.0 (8086:7020), irq 15, io c000, 2 ports | kbd full 1, hub full 2 (8 ports), mouse full 3, stick full 4 | stick, full, addr 5, hub port 3 | stick and keyboard | refused | none |
| NT 4.0 SP1 | OHCI | started, state 4 | OHCI at 00:03.0 (106b:003f), irq 12, mem febf1000, 3 ports, revision 10 | the same | the same | stick and keyboard | refused | none |
| NT 4.0 SP1 | EHCI | started, state 4 | EHCI at 00:03.0 (8086:24cd), irq 15, mem febf1000, 6 ports, 0 companions | kbd high 1, mouse high 2, stick high 3 (root ports 1-3) | stick, high, addr 4, root port 4 | stick and keyboard | refused | none |
| NT 3.51 | UHCI | started, state 4 | UHCI at 00:03.0 (8086:7020), irq 10, io c000, 2 ports | as NT 4.0's UHCI | as NT 4.0's | stick and keyboard | refused | none |
| NT 3.51 | OHCI | started, state 4 | OHCI at 00:03.0 (106b:003f), irq 11, mem febf1000, 3 ports, revision 10 | as NT 4.0's OHCI | as NT 4.0's | stick and keyboard | refused | none |
| NT 3.51 | EHCI | started, state 4 | EHCI at 00:03.0 (8086:24cd), irq 10, mem febf1000, 6 ports, 0 companions | as NT 4.0's EHCI | as NT 4.0's | stick and keyboard | refused | none |
| NT 3.5 | UHCI | started, state 4 | UHCI at 00:04.0 (8086:7020), irq 11, io c100, 2 ports | as NT 4.0's UHCI | as NT 4.0's | stick and keyboard | refused | none |
| NT 3.5 | OHCI | started, state 4 | OHCI at 00:04.0 (106b:003f), irq 11, mem febf4000, 3 ports, revision 10 | as NT 4.0's OHCI | as NT 4.0's | stick and keyboard | refused | none |
| NT 3.5 | EHCI | started, state 4 | EHCI at 00:04.0 (8086:24cd), irq 11, mem febf4000, 6 ports, 0 companions | as NT 4.0's EHCI | as NT 4.0's | stick and keyboard | refused | none |
| NT 3.1 | UHCI | started, state 4 | UHCI at 00:03.0 (8086:7020), irq 10, io c000, 2 ports; PCI through ports 0CF8/0CFC | as NT 4.0's UHCI | as NT 4.0's | stick and keyboard | refused | none |
| NT 3.1 | OHCI | started, state 4 | OHCI at 00:03.0 (106b:003f), irq 11, mem febf1000, 3 ports, revision 10; PCI through ports | as NT 4.0's OHCI | as NT 4.0's | stick and keyboard | refused | none |
| NT 3.1 | EHCI | started, state 4 | EHCI at 00:03.0 (8086:24cd), irq 10, mem febf1000, 6 ports, 0 companions; PCI through ports | as NT 4.0's EHCI | as NT 4.0's | stick and keyboard | refused | none |

On NT 3.5 the controller sits at 00:04.0, after the NCR 53C810 at 00:03.0.

### The log, NT 4.0 with UHCI, whole

The lines every other reading wrote are the same but for the controller's line and its numbers, given in the table above, and NT 3.1's added "PCI configuration through ports 0CF8/0CFC" after the second line.

```
USB driver 0.1.0.0 for Windows NT 3.1-4.0, build <the build's date>
host controllers only: no class driver registered, no storage, input, audio or client device created
found UHCI at 00:03.0 (8086:7020) irq 15 io 0000c000
uhci: 2 ports at io c000
timer resolution: left to usbmon
device 0: 0627:0001 class 00, full speed, UHCI port 1 depth 0, addr 1
device 0: QEMU QEMU USB Keyboard
device 0: no driver for this device (no class driver in this build)
device 1: 0409:55aa class 09, full speed, UHCI port 2 depth 0, addr 2
device 1: QEMU QEMU USB Hub
device 1: hub with 8 ports
device 2: 0627:0001 class 00, full speed, UHCI port 2 hub port 1, addr 3
device 2: QEMU QEMU USB Mouse
device 2: no driver for this device (no class driver in this build)
device 3: 46f4:0001 class 00, full speed, UHCI port 2 hub port 2, addr 4
device 3: QEMU QEMU USB HARDDRIVE
device 3: no driver for this device (no class driver in this build)
initialization complete
device 4: 46f4:0001 class 00, full speed, UHCI port 2 hub port 3, addr 5
device 4: QEMU QEMU USB HARDDRIVE
device 4: no driver for this device (no class driver in this build)
device 4: removed
device 0: removed
```

The first line carries the compiler's `__DATE__`, as WINUSB 1.4's does. Before the first line, COM1 held 12 bytes that are not the driver's (`DSsDSsDSsDSs`), written at boot before the driver was installed; what wrote them was not read.

### The service

On every system and controller, in both rounds, `R1.TXT`: the copy, `NTSVC install ok`, the two values written, "The rdcuusb service was started successfully." (round 1: "The rdcunt service ..."), the state 4 (running), exit code 0, controls accepted 1. `R2.TXT`: "The requested pause or stop is not valid for this service.", "More help is available by typing NET HELPMSG 2191."; `net`'s exit code was 1 on NT 3.1, 3.51 and 4.0 and 0 on NT 3.5 for the same message; then state 4, exit code 0, controls accepted 0. So the image was not unloaded on any system: it sets no `DriverUnload`, inherited from WINUSB 1.4, whose `DriverEntry` sets none either, and its worker thread runs until the system stops. This differs from this project's WDM driver, which Windows stops and unloads; it is listed for the maintainers (`src/nt/README.md`), and no unload routine was added. Every guest was still running, at the command prompt, when QEMU was quit.

## Against WINUSB 1.4 (its NT line, as it stood at 1.3) as released

The baseline reading of WINUSB 1.4 (its NT line, as it stood at 1.3) on the same guests (`docs/testing/usbnt-1.3-baseline.md`, branch `wt/usbnt-baseline`) was, when this record was written, an uncommitted draft whose answer, table and failures were still to be filled in, so the line-by-line comparison record 0008, section 7, step 8, asks for is not made here. Its devices are placed differently (a stick on root port 1; the hub on port 2 with the keyboard, the mouse and an audio device behind it), so the device lines would not match line for line in any case. Read beside it, from the driver logs its runs had written then (`usbtree /dump`, its `T1.TXT` of each run, read only), for UHCI and for EHCI alone on all four systems (no OHCI run had written one): its controller lines are the same as this image's, word for word and number for number ("found UHCI at 00:03.0 (8086:7020) irq 15 io 0000c000" and "uhci: 2 ports at io c000" on NT 4.0, "found EHCI at 00:04.0 (8086:24cd) irq 11 mem febf4000" and "ehci: 6 ports, 0 companion controller(s)" on NT 3.5, and so on), and so is its hub's "hub with 8 ports". The rest of its log is its class drivers' and its other parts' (ACPI, the SCSI port, PS/2, audio), which this image does not have. The comparison with the finished baseline is made in `rdcu-nt-trimmed-image.md`, with the image as it stands after the changes below.

## Not read

- **The image as it now stands.** After these readings, and before the branch was merged, `src/nt` changed: the settings table trimmed to the twelve entries the image reads, the host functions the seam no longer declares cut, six setting names given proposed RdcUsb names (`RdcUsbDebugPort` among them, in place of the `DebugPort` the guests were given), `MaxPciBus` and `DisableControllers` read as `RdcUsbMaxPciBus` and `RdcUsbDisableControllers`, and the version resource made this project's (`src/nt/README.md`). That image builds with the same 38 imports; it was not read in a guest for this record. It was read later, with the same checks and its settings: `rdcu-nt-trimmed-image.md`.

- **Interrupts:** `RdcUsbUseInterrupts` was not set; every reading polled.
- **EHCI with companion controllers** (`ich9-usb-ehci1` with `ich9-usb-uhci1` to 3), and a full-speed device or hub on an EHCI port.
- **xHCI:** the image leaves it to the xHCI core (rdc-usb-core's `usbdisc.c`); no xHCI controller was given to a guest.
- **The service started at boot** (start type 1 or 2), and **a shutdown or restart** with the service running.
- **Anything a class driver would do:** no device was used; the image has none.
- **The settings other than `DebugPort` and `RdcUsbDebugLevel`**, and the draft `src/nt/rdcuusb.reg`: not installed in any guest (the guest's values were written by `ntsvc.exe` into the same key).
- **Real machines, multiprocessor kernels:** none.
- **Repeats:** each of the twelve was read twice, once with each image; nothing more.
