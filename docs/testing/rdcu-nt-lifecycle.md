# The NT 3.1 to 4.0 driver's lifecycle: boot start, restart, shutdown, stop and start, the control device, several processors and interrupts

Code removed: the code this record is about, `src/nt` (`rdcuusb.sys`, with `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe`), is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired the NT 3.1 to 4.0 host, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve those systems on rdc-winwdm. The record stays as history; the code is in this repository's history.

What was read of `rdcuusb.sys` with the changes of design record 0004 (proposed): installed as a boot-start service from `src/nt/rdcuusb.reg`, through restart and shutdown with devices attached; with no controller at boot; installed as a demand-start service and stopped and started 20 times per system with a stick plugged in and out between; its control device's requests and `rdculog`; NT 4.0 with its multiprocessor kernel on two processors and on four given; interrupts on NT 3.1, 3.5, 3.51 and 4.0 with UHCI, OHCI, EHCI and EHCI with UHCI companions. Every reading here is an emulator reading, in QEMU 11.1.0; each line of the tables is a single reading unless it says otherwise; nothing was read on a real machine.

## Answer

- **Boot start works on all four systems with all four controller set-ups** (UHCI, OHCI, EHCI alone, EHCI with three UHCI companions): the driver loads at boot from `rdcuusb.reg`'s values (merged with `regedit` on NT 4.0; written through the service controller on NT 3.x), finds and starts the controllers, enumerates the devices, sees a stick plugged in and out, survives a restart with the devices attached and loads again, and the system shuts down to its last screen; no STOP in any of the 16 readings.
- **At the end of a shutdown the controllers are still running** (read through QEMU's monitor at NT's last screen): UHCI's `USBCMD` 0x00C1 (run), OHCI's `HcControl` 0xBF (operational), EHCI's `USBCMD` 0x00010031 (run, both schedules) with `CONFIGFLAG` 1. The driver does nothing at shutdown, as WINUSB 1.4 (record 0004, section 5); in QEMU a restart resets the controllers, so nothing more could be seen there.
- **A boot-start driver cannot be stopped:** `net stop` answers "The requested pause or stop is not valid for this service." for a boot-start install (read on NT 3.1, 3.5, 3.51 and 4.0, twice each), though the driver has an unload routine: the service controller reports no stop control for it (`controls-accepted` 0) and the driver keeps running.
- **With no controller at boot** (`RdcUsbDisableControllers` 15) the driver logs "no USB host controller found" and its memory line (nothing held), `DriverEntry` fails, the service stays stopped (exit code 31, `ERROR_GEN_FAILURE`), and NT goes on: NT 3.1, 3.5 and 3.51 show the service controller's message "At least one service or driver failed during system startup" after logon; the system then works, restarts and shuts down; no STOP. Nothing worse than the message was seen.
- **Stop and start:** 20 cycles per system with UHCI, OHCI and EHCI each (12 readings, 252 stops and starts with the final stop), every `net stop` and `net start` answered successfully, the service's state 1 after each stop and 4 after each start, the devices found again each time, and after every stop the driver's memory line "N contiguous blocks given back, 0 still held; 0 pool blocks (0 bytes) still held". The system's nonpaged pool after each stop stayed within a few pages, with no growth over the 20 cycles (below).
- **The control device** answers as record 0004, section 4 says on every system: the log, the tree in both forms, the wait for a change completed by a device plugged in, or cancelled when the handle closes, the ninth wait refused busy, short buffers refused, and the requests of the parts not carried refused as unknown ones. `rdculog` gives the log and the tree without a serial port.
- **Several processors:** NT 4.0's multiprocessor kernel and HAL, put in place from the install CD on an overlay, ran with two processors, once two things were found (QEMU's processors had to be given one per socket, and four files Setup had changed for one processor replaced from the CD). On two processors, polled and with interrupts, with UHCI, OHCI and EHCI, 50 stop and start cycles each with a stick plugged in and out between: every stop and start succeeded, every unload gave its memory back, no STOP (6 readings, 306 stops). Given four processors, NT 4.0 Workstation started two, its licence's number in its registry, which was not changed; the two readings with four given (UHCI, polled and with interrupts) read the same.
- **Interrupts** connect and drive the controllers on NT 3.1, 3.5, 3.51 and 4.0 with UHCI, OHCI, EHCI and EHCI with companions, and on two processors; no hang, no STOP. With no USB device the controllers raised no interrupt at all in the first 20 s; with the devices of these readings UHCI took 147 to 193, OHCI 148 to 165, EHCI 30 to 40, as the trimmed image did: the count is the devices' traffic, and WINUSB 1.4's higher counts are its class drivers' traffic (finding 1).
- **A possible interrupt storm in rdc-usb-core's EHCI interrupt routine**, read in the code, not seen (finding 3), and NT 4.0 giving the ICH9 controllers interrupt lines 116 to 119, which work (finding 4).

## What was read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/nt-2`: `src/nt` as committed in `f6e6814`, `src/nt/rdculog` in `c263740`, `src/nt/rdcuusb.reg` in `7453680`; the guest scripts of `tests/guests/nt/lifecycle` as committed with this record |
| rdc-usb-core | its checkout at `8ab4bcadebf5450c28b2b1c019da0f3b7920096d`, whose `src/include`, `src/common`, `src/uhci`, `src/ohci` and `src/ehci` are those of `259f46bb0704986709d64923d87b3ba903085bc5` (`src/nt/core.commit`), as `build-nt.ps1` checked |
| The image read | `RDCUUSB.SYS`, 133,076 bytes, SHA-256 `387d1d106ceb2444cf8d62eb412301c71e08fea09cb273f5be1d8582874f3f97`, built by `scripts/build-nt.ps1` (MSVC 6.0, NT 4.0 DDK), no compiler or linker warning; 53 imports, within `scripts/imports/rdcuusb.sys-x86.allow`, each exported by NT 3.1, 3.5, 3.51 and 4.0 SP1 (`tests/guests/nt/checkexports.py`) |
| `rdculog.exe` | 3,584 bytes, SHA-256 `cb7644c9dee9ed2f8cf629cdf7440cb8e9e1ba5d7799648463e6a3c70eea79a0`; 8 imports of `kernel32.dll`, each exported by the four systems |
| Test programs | `ctltest.exe` 4,608 bytes, SHA-256 `50095ad6fd64fc00e094a86c817ff6595a8abdaaa3b470bb4f84c8cd3e448174`; `ntsvc.exe` 5,632 bytes, SHA-256 `ae4b1f3c358f57070eac40c68c5c791bf287ec5ad204e0e68d983d740880e9e7`, built from `ntsvc.c` with one more command, `later` (a delayed file replacement), tried for the multiprocessor overlay and removed since; no reading here used it |
| `src/nt/rdcuusb.reg` | SHA-256 `3f4fa245e2f375fb81c761afd503f70ff45841792f847523b12f754c63865427` (start type 0, group "SCSI miniport", image path `System32\drivers\rdcuusb.sys`) |
| Emulator | QEMU 11.1.0, its SeaBIOS 1.17.0 (https://gitlab.com/qemu-project/seabios, commit b52ca86e094d) |
| Guests | the installed disks of the earlier records (NT 3.1, 3.5, 3.51, 4.0 SP1), each read through a fresh qcow2 overlay; the installed disks were not written. The multiprocessor guest: an overlay of the NT 4.0 SP1 disk prepared once by `lifecycle.py mpkernel` (below), and each reading on a fresh overlay of that |

## How it was read

With `tests/guests/nt/lifecycle/lifecycle.py` (`tests/guests/nt/README.md`). The machine as before (`-machine pc`, 64 MB, the system's processor model; NT 3.51 with `-icount` and its waits three times as long; NT 3.5 with its CD on the NCR 53C810). Controllers: `piix3-usb-uhci`, `pci-ohci`, `usb-ehci` alone, or `ich9-usb-ehci1` with `ich9-usb-uhci1` to `3` as its companions. Devices at start: a keyboard on root port 1 and a hub on root port 2 with a mouse and a stick behind it; on EHCI alone the keyboard, mouse and stick on root ports 1 to 3. The hot stick on hub port 2.3, or root port 4 on EHCI alone. `RdcUsbDebugPort` 0x3F8 and `RdcUsbDebugLevel` 2 in every reading, COM1 to a file per boot.

- **`boot`:** boot 1, `lc inst boot` (the service created, then `rdcuusb.reg` merged with `regedit /s` on NT 4.0, or on NT 3.x its service values written by `ntsvc config` and its `Parameters` values by `ntsvc dword`), restart from the shutdown dialog; boot 2, `lc chk 1` (service state, `rdculog /tree`, the pool, `rdculog`), `lc ctl 60` with the stick plugged in 15 s after it starts waiting, the stick unplugged, `lc ctl 0`, `lc chk 2`, restart with the devices attached; boot 3, `lc chk 3`, then shut down and, at NT's last screen, the controllers' run registers read with the monitor's `i` and `xp` commands. `--cycles 2` adds two `net stop` and `net start` in boot 3.
- **`cycles`:** one boot, `lc inst demand`, `net start`, `lc chk 1`, the two `ctl` steps, then N times `lc cyc K` (`net stop`, state, pool, `net start`, state, `rdculog /tree`), the stick plugged in after each odd K and unplugged after each even one, `lc chk 2`, and a last `lc cyc 0`.
- **The pool:** `ntsvc pool`, the Memory object's "Pool Nonpaged Bytes" counter of the performance data (the counter Performance Monitor shows; its index read by name from `Perflib\009`), in pages of 4 KB. PoolMon is not in the base install of any of these systems and pool tagging is off in their free builds, so the counter and the driver's own count are what was used.

## Readings

### Boot start, restart and shutdown (16)

| System | Controllers | Found at boot 2 (irq read from PCI) | Devices at start | `ctl 60`: waits completed by the stick | Service state, boots 2 and 3 | Restart with devices | Controllers at the end of the shutdown | STOP |
|---|---|---|---|---|---|---|---|---|
| NT 3.1 | UHCI | UHCI 00:03.0 irq 10 | 4 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | UHCI USBCMD 00C1 | none |
| NT 3.1 | OHCI | OHCI 00:03.0 irq 11 | 4 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | OHCI HcControl BF | none |
| NT 3.1 | EHCI | EHCI 00:03.0 irq 10 | 3 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | EHCI USBCMD 00010031 CONFIGFLAG 1 | none |
| NT 3.1 | EHCI + 3 UHCI | UHCI 00:1d.0 irq 10; UHCI 00:1d.1 irq 10; UHCI 00:1d.2 irq 11; EHCI 00:1d.7 irq 11 | 4 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | UHCI USBCMD 00C1, EHCI USBCMD 00010031 CONFIGFLAG 1 | none |
| NT 3.5 | UHCI | UHCI 00:04.0 irq 11 | 4 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | UHCI USBCMD 00C1 | none |
| NT 3.5 | OHCI | OHCI 00:04.0 irq 11 | 4 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | OHCI HcControl BF | none |
| NT 3.5 | EHCI | EHCI 00:04.0 irq 11 | 3 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | EHCI USBCMD 00010031 CONFIGFLAG 1 | none |
| NT 3.5 | EHCI + 3 UHCI | UHCI 00:1d.0 irq 10; UHCI 00:1d.1 irq 10; UHCI 00:1d.2 irq 11; EHCI 00:1d.7 irq 11 | 4 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | UHCI USBCMD 00C1, EHCI USBCMD 00010031 CONFIGFLAG 1 | none |
| NT 3.51 | UHCI | UHCI 00:03.0 irq 10 | 4 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | UHCI USBCMD 00C1 | none |
| NT 3.51 | OHCI | OHCI 00:03.0 irq 11 | 4 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | OHCI HcControl BF | none |
| NT 3.51 | EHCI | EHCI 00:03.0 irq 10 | 3 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | EHCI USBCMD 00010031 CONFIGFLAG 1 | none |
| NT 3.51 | EHCI + 3 UHCI | UHCI 00:1d.0 irq 10; UHCI 00:1d.1 irq 10; UHCI 00:1d.2 irq 11; EHCI 00:1d.7 irq 11 | 4 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | UHCI USBCMD 00C1, EHCI USBCMD 00010031 CONFIGFLAG 1 | none |
| NT 4.0 SP1 | UHCI | UHCI 00:03.0 irq 15 | 4 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | UHCI USBCMD 00C1 | none |
| NT 4.0 SP1 | OHCI | OHCI 00:03.0 irq 12 | 4 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | OHCI HcControl BF | none |
| NT 4.0 SP1 | EHCI | EHCI 00:03.0 irq 15 | 3 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | EHCI USBCMD 00010031 CONFIGFLAG 1 | none |
| NT 4.0 SP1 | EHCI + 3 UHCI | UHCI 00:1d.0 irq 116; UHCI 00:1d.1 irq 117; UHCI 00:1d.2 irq 118; EHCI 00:1d.7 irq 119 | 4 | yes, 8 of 8 | 4, 4 | QEMU stopped at reset (shutdown, shutdown) | UHCI USBCMD 00C1, EHCI USBCMD 00010031 CONFIGFLAG 1 | none |

"Devices at start" counts the devices `rdculog /tree` listed in boot 2 (on EHCI alone the keyboard, mouse and stick; otherwise the keyboard, hub, mouse and stick; with companions the keyboard at high speed on the EHCI, the hub and the devices behind it on the first UHCI companion). In every reading the stick plugged in was enumerated and its removal logged; "8 of 8" is the waits of `ctltest 60` completed with the new change count when it came. Each restart (from the shutdown dialog) ended in the reset that stops QEMU under `-action reboot=shutdown`, and the next boot loaded the driver again with the same devices. The registers were read in boot 3 at NT's last screen ("It is now safe to turn off your computer" on NT 3.1 to 3.51, the shutdown screen on NT 4.0). On NT 4.0 the ICH9 controllers' interrupt lines read from PCI configuration are 116 to 119 (polled here; read with interrupts below).

### No controller at boot (4)

| System | The driver at boot | Service after logon | Message after logon | Afterwards |
|---|---|---|---|---|
| NT 3.1 | "no USB host controller found", then "memory: 0 contiguous blocks given back, 0 still held; 0 pool blocks (0 bytes) still held" | stopped (state 1), exit code 31 | "At least one service or driver failed during system startup. Use Event Viewer to examine the event log for details." (Service Control Manager) | `rdculog`: "cannot open the driver's control device (error 2)"; restart, the same again; shutdown; no STOP |
| NT 3.5 | the same | the same | the same message | the same |
| NT 3.51 | the same | the same | the same message | the same |
| NT 4.0 SP1 | the same | the same | not on the screens saved: the logon step presses Enter to close NT 4.0's Welcome dialog before the first screen is saved, which would also close the message | the same |

`RdcUsbDisableControllers` 15 (every type left alone), written after `rdcuusb.reg`, the controller a UHCI with the usual devices. Two boots with the driver failing in each, both read the same. The event log itself was not read (no command-line reader on these systems).

### Stop and start, 20 cycles (12)

| System | Controller | Cycles | `net stop` ok / `net start` ok | States after stop, after start | Unload memory lines clean | Contiguous blocks given back each time | Pool before the first start, KB | Pool after each stop, KB, min-max (first, last) | STOP |
|---|---|---|---|---|---|---|---|---|---|
| NT 3.1 | UHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 28 | 808 | 820-832 (824, 828) | none |
| NT 3.1 | OHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 7 | 800 | 804-808 (804, 804) | none |
| NT 3.1 | EHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 7 | 808 | 812-820 (812, 816) | none |
| NT 3.5 | UHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 28 | 416 | 424-440 (424, 428) | none |
| NT 3.5 | OHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 7 | 416 | 424-428 (424, 428) | none |
| NT 3.5 | EHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 7 | 416 | 424-432 (428, 432) | none |
| NT 3.51 | UHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 28 | 368 | 380-396 (380, 396) | none |
| NT 3.51 | OHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 7 | 368 | 380-384 (384, 384) | none |
| NT 3.51 | EHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 7 | 372 | 380-392 (380, 388) | none |
| NT 4.0 SP1 | UHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 28 | 424 | 448-452 (448, 452) | none |
| NT 4.0 SP1 | OHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 7 | 424 | 440-444 (444, 440) | none |
| NT 4.0 SP1 | EHCI | 21 | 21 / 21 | 1, 4 | 21 of 21 | 7 | 436 | 436-444 (436, 444) | none |

Cycles: 20, and the last stop and start (`cyc 0`) after `lc chk 2`. A stick was plugged in after each odd cycle and unplugged after each even one; every start found the devices again (the hot stick too when it was in). "Unload memory lines clean": the driver's line after each stop read "0 still held; 0 pool blocks (0 bytes) still held". The pool is "Pool Nonpaged Bytes" in KB, read by `ntsvc pool` after each stop.

### The control device

Read in every `boot` and `cycles` reading (48 readings with `ctltest 60`, 48 with `ctltest 0`); in each, every step had the same result but for the counts that depend on the machine (the log's length, the change count, the devices):

| Request | Buffers (in / out, bytes) | Result |
|---|---|---|
| `GET_LOG` | 0 / 0 | success, 0 bytes |
| `GET_LOG` | 0 / 16 | success, 16 bytes |
| `GET_LOG` | 0 / 65536 | success, the log so far (between 1,000 and 4,000 bytes; at most 32,768) |
| `GET_LOG` | 100 / 0 | success, 0 bytes |
| `QUERY_TREE` | 0 / 9843 (one short of the first form) | error 122, `ERROR_INSUFFICIENT_BUFFER` (`STATUS_BUFFER_TOO_SMALL`) |
| `QUERY_TREE` | 0 / 9844 | success, 9,844 bytes, version 1, the controllers and devices `rdculog /tree` lists |
| `QUERY_TREE` | 0 / 14936 (the second form) | success, 14,936 bytes, version 2, no extra entries |
| `WAIT_CHANGE` | 0 / 0, and 4 / 0 | error 122 |
| `WAIT_CHANGE`, a count other than the driver's | 4 / 4 | success at once, the driver's count |
| `WHEEL_WAIT`, `EJECT`, `QUERY_SLOTS`, `MOUSE_WAIT`, `MOUSE_CAPTURE`, the five `VIDEO_*`, and function 0x9FF | 64 / 64 | error 1, `ERROR_INVALID_FUNCTION` (`STATUS_INVALID_DEVICE_REQUEST`) |
| `WAIT_CHANGE` with the driver's count, nine on one overlapped handle | 4 / 4 | eight pending; the ninth error 170, `ERROR_BUSY` (`STATUS_DEVICE_BUSY`) |
| the eight, `ctltest 60` | | completed when the stick was plugged in, each with the count one higher |
| the eight, `ctltest 0` | | completed when the handle was closed, error 995, `ERROR_OPERATION_ABORTED` (`NtCtlCleanup`) |

`rdculog` wrote the log (`LOGn.TXT`, the same lines COM1 had) and `rdculog /tree` the tree in every `lc chk` step. With the driver not running it answers "cannot open the driver's control device (error 2)". No request left a request pending at a `net stop`: the unload's own completion of waiting requests (`NtCtlDestroy`) was not reached, since NT does not unload a driver while a handle to its device is open.

### Several processors

**Preparing the guest** (`lifecycle.py mpkernel`, an overlay of the NT 4.0 SP1 disk, one processor for the preparation, no key and no setup): `NTKRNLMP.EXE` and `HALMPS.DLL` copied from `I386\` of the install CD into `System32`, and `boot.ini` given a first entry of the same path with `/KERNEL=NTKRNLMP.EXE /HAL=HALMPS.DLL`. Two things had to be found first:

1. **QEMU's `-smp 2` showed one processor** ("1 System Processor [64 MB Memory] MultiProcessor Kernel"). QEMU's default for `-smp N` is one package of N cores, and the MP table SeaBIOS 1.17.0 writes (read from the guest's memory at 0xF54D0: 18 entries, one processor entry, APIC id 0) lists one processor per package, which NT 4.0's `HALMPS.DLL` reads. With `-smp N,sockets=N,cores=1,threads=1` the table lists N processors and NT starts them.
2. **Then STOP c0000249, {UP/MP Image Mismatch}**, naming `ntdll.dll`, then `KERNEL32.dll`. NT 4.0 Setup changes the files its `TXTSETUP.SIF` marks "smash locks" (`[FileFlags]`, flag 1: `kernel32.dll`, `ntdll.dll`, `win32k.sys`, `winsrv.dll`) for one processor. A delayed replacement (`MoveFileEx`) of `ntdll.dll` did not take effect; renaming each file in use and copying the CD's in its place did (`NTDLL.DLL` from the CD as it is, the other three expanded with NT's `expand`).

Then the boot screen read "2 System Processors [64 MB Memory] MultiProcessor Kernel" and `NUMBER_OF_PROCESSORS` was 2. **With four processors given** (`-smp 4,sockets=4`) the kernel started two: "2 System Processors" again, read twice on the boot screen; NT 4.0 Workstation's registry holds `RegisteredProcessors` and `LicensedProcessors` 2 (read with `regedit /e` of the `Session Manager` key), and that was not changed. So no reading here ran on more than two processors.

**Readings** (`cycles` with 50 cycles, each on a fresh overlay of the prepared disk; the table's 51 counts the last stop and start, `cyc 0`, with them):

| Processors | Controller | Cycles | `net stop` ok / `net start` ok | States after stop, after start | Unload memory lines clean | Contiguous blocks given back each time | Pool before the first start, KB | Pool after each stop, KB, min-max (first, last) | STOP |
|---|---|---|---|---|---|---|---|---|---|
| 2 given, polled | UHCI | 51 | 51 / 51 | 1, 4 | 51 of 51 | 28 | 420 | 444-460 (444, 448) | none |
| 2 given, polled | OHCI | 51 | 51 / 51 | 1, 4 | 51 of 51 | 7 | 424 | 436-444 (440, 444) | none |
| 2 given, polled | EHCI | 51 | 51 / 51 | 1, 4 | 51 of 51 | 7 | 424 | 440-456 (448, 440) | none |
| 2 given, interrupts | UHCI | 51 | 51 / 51 | 1, 4 | 51 of 51 | 28 | 428 | 452-464 (456, 460) | none |
| 2 given, interrupts | OHCI | 51 | 51 / 51 | 1, 4 | 51 of 51 | 7 | 428 | 444-448 (444, 448) | none |
| 2 given, interrupts | EHCI | 51 | 51 / 51 | 1, 4 | 51 of 51 | 7 | 432 | 448-456 (452, 448) | none |
| 4 given (2 started), polled | UHCI | 51 | 51 / 51 | 1, 4 | 51 of 51 | 28 | 424 | 436-456 (436, 456) | none |
| 4 given (2 started), interrupts | UHCI | 51 | 51 / 51 | 1, 4 | 51 of 51 | 28 | 424 | 448-464 (452, 452) | none |

In the readings with four given, `NUMBER_OF_PROCESSORS` was 2 (`lc inst`). In those with two given it was not recorded in the reading; the same disk with the same options showed "2 System Processors" on its boot screen and `NUMBER_OF_PROCESSORS` 2 in its preparation and in two boots made only to read the boot screen.

With interrupts the controller's interrupt was connected at every start (52 times in each reading, the first load and 51 starts) and logged its count in the first 20 s (UHCI 162, OHCI 148, EHCI 36), as on one processor.

### Interrupts

| Reading | Controllers (irq) | Connected | Interrupts in the first 20 s | Cycles | STOP |
|---|---|---|---|---|---|
| irq-nt31-uhci | UHCI 00:03.0 irq 10 | 4 | UHCI 160 | 3 | none |
| irq-nt31-ohci | OHCI 00:03.0 irq 11 | 4 | OHCI 152 | 3 | none |
| irq-nt31-ehci | EHCI 00:03.0 irq 10 | 4 | EHCI 40 | 3 | none |
| irq-nt31-ehcic | UHCI 00:1d.0 irq 10; UHCI 00:1d.1 irq 10; UHCI 00:1d.2 irq 11; EHCI 00:1d.7 irq 11 | 16 | UHCI 171, UHCI 0, UHCI 0, EHCI 10 | 3 | none |
| irq-nt35-uhci | UHCI 00:04.0 irq 11 | 4 | UHCI 190 | 3 | none |
| irq-nt35-ohci | OHCI 00:04.0 irq 11 | 4 | OHCI 152 | 3 | none |
| irq-nt35-ehci | EHCI 00:04.0 irq 11 | 4 | EHCI 30 | 3 | none |
| irq-nt35-ehcic | UHCI 00:1d.0 irq 10; UHCI 00:1d.1 irq 10; UHCI 00:1d.2 irq 11; EHCI 00:1d.7 irq 11 | 16 | UHCI 163, UHCI 0, UHCI 0, EHCI 10 | 3 | none |
| irq-nt351-uhci | UHCI 00:03.0 irq 10 | 4 | UHCI 169, UHCI 193, UHCI 186 | 3 | none |
| irq-nt351-ohci | OHCI 00:03.0 irq 11 | 4 | OHCI 152, OHCI 164, OHCI 165 | 3 | none |
| irq-nt351-ehci | EHCI 00:03.0 irq 10 | 4 | EHCI 30, EHCI 40, EHCI 40 | 3 | none |
| irq-nt351-ehcic | UHCI 00:1d.0 irq 10; UHCI 00:1d.1 irq 10; UHCI 00:1d.2 irq 11; EHCI 00:1d.7 irq 11 | 16 | UHCI 155, UHCI 0, UHCI 0, EHCI 10, UHCI 171, UHCI 0, UHCI 0, EHCI 10, UHCI 172, UHCI 0, UHCI 0, EHCI 10 | 3 | none |
| irq-nt40-uhci | UHCI 00:03.0 irq 15 | 4 | UHCI 185 | 3 | none |
| irq-nt40-ohci | OHCI 00:03.0 irq 12 | 4 | OHCI 164 | 3 | none |
| irq-nt40-ehci | EHCI 00:03.0 irq 15 | 4 | EHCI 30 | 3 | none |
| irq-nt40-ehcic | UHCI 00:1d.0 irq 116; UHCI 00:1d.1 irq 117; UHCI 00:1d.2 irq 118; EHCI 00:1d.7 irq 119 | 16 | UHCI 147, UHCI 0, UHCI 0, EHCI 10 | 3 | none |
| irqn-nt40-uhci-nodev | UHCI 00:03.0 irq 15 | 3 | UHCI 0, UHCI 0 | 2 | none |
| irqn-nt40-ohci-nodev | OHCI 00:03.0 irq 12 | 3 | OHCI 0 | 2 | none |
| irqn-nt40-ehci-nodev | EHCI 00:03.0 irq 15 | 3 | EHCI 0 | 2 | none |
| mp2-irq-uhci | UHCI 00:03.0 irq 15 | 52 | UHCI 162 | 51 | none |
| mp2-irq-ohci | OHCI 00:03.0 irq 12 | 52 | OHCI 148 | 51 | none |
| mp2-irq-ehci | EHCI 00:03.0 irq 15 | 52 | EHCI 36 | 51 | none |

"Cycles" counts the `lc cyc` steps, the last (`cyc 0`) included; the interrupt was connected at every start (one more than the cycles: the first `net start`). "Interrupts in the first 20 s" is logged once per load that lived 20 s; with the cycles of NT 3.51 (its waits three times as long) every load did. The `irqn` readings had no USB device at all, and no stick was plugged in. Every reading enumerated the devices, saw the stick come and go, and answered the control device as above; no keyboard or clock trouble was seen (the guests were driven through the PS/2 keyboard throughout, and each step's wait in the guest ran on time).

## Findings

1. **The interrupt counts come from device traffic, and the difference from WINUSB 1.4 is the class drivers' traffic.** With no USB device the controllers raised no interrupt in the first 20 s (UHCI, OHCI and EHCI on NT 4.0: 0). With the keyboard, hub, mouse and stick and the stick plugged in, UHCI took 147 to 193, OHCI 148 to 165, EHCI 30 to 40, on every system, on one processor and on two, the same as the trimmed image's 177 and 185: each comes from the transfers of enumeration (every transfer completes with an interrupt) and the hub's status changes. WINUSB 1.4's baseline machine had its stick on a root port, mounted and read by WINUSB 1.4's own storage class (a drive letter, files read) during those 20 s, and a USB audio device; its 326 to 663 are that class traffic on top. Not read: WINUSB 1.4 with no devices, to make the comparison one to one.
2. **No hang with interrupts** on UHCI, OHCI, EHCI or EHCI with companions, on any system, polled or not, on one processor or two (23 readings with interrupts, 329 times a controller's interrupt was connected at a start). The baseline's NT 4.0 hang was on WINUSB 1.4's own xHCI core, which this image does not have.
3. **A possible interrupt storm in rdc-usb-core's EHCI handler, found by reading the code, not seen:** `src/ehci/hcehci.c`, `EhciInterrupt` (lines 1161-1165 at `259f46b`): it claims the interrupt when any of `USBINT`, `ERR`, `HSE`, `PCD`, `IAA` and `FLR` is set in `USBSTS`, without masking by `USBINTR` (which enables `USBINT`, `ERR` and `HSE` only, line 413), and acknowledges all of them but `IAA`. On a level-triggered line shared with another device, an interrupt of that device arriving while `IAA` is set (between the doorbell and its acknowledgement, lines 169-178) is claimed by the EHCI routine and nothing clears either cause: the line stays asserted and the routine is entered again and again at device IRQL, and on one processor the code that would clear `IAA` cannot run, which would look like the baseline's stopped input and slow clock. The OHCI handler masks with the enable register (`hcohci.c`, line 1019) and does not have this. The smallest change, in rdc-usb-core: in `EhciInterrupt`, `sts &= OpRd(e, EOP_USBINTR);` before the test, and the acknowledgement of exactly what was claimed (`sts & STS_ACK_MASK`). In these readings each EHCI had a line of its own or shared it with its companions only, so the case did not arise.
4. **NT 4.0 numbers the ICH9 controllers' interrupt lines 116 to 119** in their PCI configuration (NT 3.x: 10 and 11); `HalGetInterruptVector` took them as given and the interrupts were connected and counted, so a line above 15 works on NT 4.0's standard HAL in QEMU.
5. **A boot-start driver is not stoppable on NT 3.1, 3.5, 3.51 and 4.0:** the service controller reports no stop control (`controls-accepted` 0) and `net stop` is refused, though the driver has an unload routine; the same install as demand start stops and starts. Read twice in each system's boot 3 (`bootstop`, UHCI).
6. **The memory the core never frees is given back by the host's list:** every unload logged 28 contiguous blocks (UHCI) or 7 (OHCI, EHCI) given back, none held, and no pool block of the core's left (714 unloads read in the `cycles` readings, all clean). The system's nonpaged pool after each stop stayed within 4 to 16 KB, with no trend over 20 or 50 cycles; it is about 8 to 24 KB above what it was before the first start, a step taken at the first start and not grown after.
7. **The controllers are left running at shutdown,** as WINUSB 1.4 leaves them (record 0004, section 5): seen at NT's last screen on every system and controller read. Whether a real machine's restart then finds them running was not read.
8. **The guest scripts' timing under load:** with 12 to 20 guests running at once a few NT 4.0 guests were not yet at the logon screen when the script pressed Ctrl+Alt+Del, and every step after failed with nothing typed; those readings (four NT 4.0 interrupt readings, three without devices, two multiprocessor readings, one boot-start reading) were run again with `--boot-wait 150` and are the ones in the tables; the failed ones are not counted.

## Not read

- **A real machine,** any.
- **More than two processors:** NT 4.0 Workstation started two of four.
- **NT 3.x on several processors,** and NT 4.0's multiprocessor kernel with EHCI companions or at boot start.
- **WINUSB 1.4 (its NT line, as it stood at 1.3) with no devices and with interrupts**, to set its count beside this image's one to one.
- **The event log** of the failed boot driver.
- **A boot-start install with a stick in use:** no class driver exists yet (task 15.5).
- **The unload with a handle open:** NT keeps the driver while its device is open, so `NtCtlDestroy`'s completion of waiting requests was not reached.
- **Repeats:** each line once (single readings), but the control device's requests (48 readings each) and the stop and start cycles (20 or 50 in each reading).
