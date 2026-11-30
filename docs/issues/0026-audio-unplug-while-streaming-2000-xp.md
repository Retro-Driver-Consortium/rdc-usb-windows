# 0026 - Unplugging a USB audio device while it streams: Windows 2000's test program never returns, and one stop on Windows XP

**State:** open; the Windows 2000 failure also observed without this driver, its cause not established; the Windows XP stop not reproduced and its cause not established. No change to this driver is proposed.

On Windows 2000, with usb-wdm-free's `uac2wdm.sys` on QEMU's UAC 2.0 model, a test program that plays or records through `waveOut` or `waveIn` does not return when the device is unplugged under it, and the device's removal is never finished: the system itself goes on. With a debugger, the program's pending requests read were IOCTL_KS_READ_STREAM requests at `uac2wdm.sys`'s device, with `wdmaud.sys`'s completion routine, held cancellable by `portcls.sys`, and `wdmaud.sys`'s own. Nothing of this driver is on the program's threads' stacks. The same outward state comes with Windows 2000's own EHCI stack in place of this driver ("Windows 2000", below). On Windows XP one stop (0x8E) was seen at such an unplug in an earlier reading; 89 unplugs read here, 55 of them with Driver Verifier on both drivers, did not stop ("Windows XP", below). Every reading here is an emulator reading, in QEMU under TCG; no real audio device was used.

## Where it was first seen

rdc-usb-class-drivers' readings of its audio test driver, with usb-wdm-free's `uac2` image as a control (that repository's branch `wt/uacread`, `docs/testing/uac-qemu-models-readings.md`, the row "Unplug while playing"): on Windows 2000 "the program's write did not return and the guest stopped answering its test program; the screen showed the desktop"; on Windows XP "Stop 0x8E, `C0000005` at `0x000B0832`, the screen naming `cdrom.sys` with an address equal to its base". Each was a single reading. That record names the drivers it used: `uac2wdm.sys` SHA-256 `934db4cff1fe8ce24ea2cfc3c350012c07b717b8cd9a17f4c19ae849eabb38bb` (usb-wdm-free at `8f8ad83c33aa0f3f916b4b37bfa3caf1bdbee30b`, its committed `free/audio/uac2`), and the test build of `rdcuxhci.sys` of a branch at `18ccdfa` on rdc-usb-core `6e13f166bf989fcb48ff3cdc243f4936be34135a`. The parameters of the stop are those of KERNEL_MODE_EXCEPTION_NOT_HANDLED: the exception (an access violation), the address of the faulting instruction, `0x000B0832`, and a trap frame at `0xF867FAD4`. The reported exception address is in the user part of the address space. Without the dump, the faulting instruction, accessed address, IRQL and cause were not established. The stop screen names no driver it could place. Its dump was not kept.

## What was read here

| Item | Identity |
|---|---|
| `rdcuxhci.sys` | the test build (`-Flavour qemu`, x86) of this repository at `2f3745b` on rdc-usb-core `6e13f16`: 611,661 bytes, SHA-256 `7f5910be9bd33915d1dd5146ca06cd36f64a6c9c2140a4f4a33c5425fa998e9e`; `rdcuxhci.inf` `6b5d0d76b46de04915ce75650a5daa95f47040c722ac83c613ef23ddd8a63734` (the earlier reading's INF), `rdcuhlpr.sys` `38ae6b7fca51a8151bf0cadc20cce460091b00b5cfeee909684b279512611755`. Between `18ccdfa` and `2f3745b`, the compiled xHCI source files were unchanged; other `src/wdm` changes were in `ehci`, `pfw`, `cm/README.md`, `rdcuplat.c` and `rdcuplat.h` |
| The class driver | `uac2wdm.sys` `934db4cff1fe8ce24ea2cfc3c350012c07b717b8cd9a17f4c19ae849eabb38bb`, as above. Its INF was given one model line per system for the device's own id, so that `UpdateDriverForPlugAndPlayDevices` could bind it (the INF matches the function by class ids only): `USB\VID_46F4&PID_0102&MI_00` on XP and 2000, and on 2000 under Windows' own EHCI stack, where Windows 2000 presents the device as one devnode, `USB\VID_46F4&PID_0102`. The driver image was not changed |
| The model | `usb-uac,uac=2,hsint=4,startmute=off,debug=1` (WINUSB 1.4-pre's `dev-uac.c` in QEMU 11.1.2, the earlier reading's build, SHA-256 `50de28f304ba348e88a334acaf92cbe7651119d6fd52d6e8395ca4b09d9d1a21`), on root port 4 of `qemu-xhci,p2=4,p3=0`, or on port 4 of QEMU's `usb-ehci` for the control |
| Guests | xHCI98's base images, only read, each on an overlay deleted after: XP SP3 (`winxp-base`), 2000 SP4 (`win2k-clean`) |
| The program | the earlier reading's test program (`WT.EXE`, not tracked): `dev 0 play`, `rec`, `duplex` and `two` for 12 s, through `waveOut` and `waveIn` |
| The unplug | QMP `device_del` of the model 0.3 to 6 s after the program started; the device plugged again with `device_add` before the next |
| The debugger | WDK 7.1's `kd.exe` on the guest's third serial port; on XP with Microsoft's public symbols, on 2000 with none (Microsoft's symbol server had none for this kernel), so 2000's structures were walked by hand at the offsets of 2000's `EPROCESS`, `ETHREAD` and `IRP` and checked against the values read (the process id in `Cid`, the empty list heads) |

A cycle counts as failed when the guest's command agent does not answer within 30 s after the program's own 40 s limit; the agent runs one command at a time, so a program that does not return keeps it from answering.

## Windows 2000

| Driver below `uac2wdm.sys` | Unplugs | Failed |
|---|---|---|
| `rdcuxhci.sys`, no debugger | 4 | the 4th (`two`, 6 s) |
| `rdcuxhci.sys`, `kd` attached | 1 | the 1st (`rec`, 6 s) |
| Windows 2000's own EHCI stack (`usb-ehci`), no `rdcuxhci.sys` | 5 | the 5th (`play` 48 kHz, 6 s) |

In each failure the desktop answered the keyboard (the Start menu opened), the test program's console window stayed open, and the agent did not answer again. Each failure was at an unplug 6 s into the stream; the seven unplugs that did not fail were 0.3 to 2.5 s in. Too few to say the time decides it.

With `rdcuxhci.sys`, its trace (port 0xE9) in both failures had the port change, the three SURPRISE_REMOVAL requests (minor 0x17) at the function PDO, the composite FDO and the composite parent's PDO, the isochronous pipes' records and the cancelled transfers counted, and no REMOVE_DEVICE (minor 2) after them. In the three unplugs that did not fail, read in the same trace, three REMOVE_DEVICE requests followed each (nine in all). `hcdPdoQuiesce` (`rdcu_hcd_pdo.c`) waits for `UrbsPending`, subject to its DMA-staging exception; deferred refusals counted in `RefusedPending` are drained only for REMOVE_DEVICE. The later composite FDO request is consistent with the function PDO's surprise-removal handler having returned, but does not establish that this driver held no requests.

After the failure under `kd` (Right Ctrl and Scroll Lock twice, `CrashOnCtrlScroll`, a manual stop 0xE2 into the debugger):

- The test program's three threads were each in a wait it had asked for itself (`NtWaitForSingleObject`, `NtWaitForMultipleObjects`); no address of `wdmaud.sys`, `portcls.sys`, `sysaudio.sys`, `ks.sys`, `uac2wdm.sys` or `rdcuxhci.sys` was on any of their kernel stacks.
- On the first thread's IRP list, of the first thirteen IRPs read, seven were IOCTL `0x002F4017` (IOCTL_KS_READ_STREAM) at `uac2wdm.sys`'s device, each with `portcls.sys`'s cancel routine set and `wdmaud.sys`'s completion routine, and six were `wdmaud.sys`'s own requests (device type 0x1D) at its own device.
- The loaded modules listed `wdmaud`, `portcls`, `sysaudio` and `uac2wdm`; `kmixer.sys` was among the unloaded modules.

The sampled reads remained pending at `uac2wdm.sys`'s device with PortCls cancel routines and wdmaud completion routines. This is consistent with capture requests remaining queued above the bus driver, but queue membership, cancellation history and the handles preventing removal were not read. After a surprise removal, Windows sends REMOVE_DEVICE only once the device's handles are closed. The single failure read with the debugger was a recording; the two failures without it were a playback (`play`) and two streams (`two`), whose IRPs were not read. With Windows 2000's own EHCI stack the same outward state was read (the Start menu, the open console, no answer); its IRPs were not read.

rdc-usb-class-drivers' design record 0015 (`docs/design/0015-test-set-and-uac1.md`, section 5.7, "Known issues, as usb-wdm-free records them") lists two of the same kind on Windows 98 SE, taken from usb-wdm-free's records and not read there: "Unplugging while it plays can stop Windows (...; `uac2` the same), with Windows' own driver too" and "A recording can stay stuck after an unplug, the recording program not responding until a restart, with `uac2` and Windows' own driver too". The readings here are of Windows 2000.

## Windows XP

| `rdcuxhci.sys` with | Unplugs | Stops |
|---|---|---|
| `kd` attached | 7 | 0 |
| no debugger | 27 | 0 |
| Driver Verifier on `uac2wdm.sys` and `rdcuxhci.sys` (special pool, pool tracking, I/O verification; `verifier /query` after the first 15 of these unplugs: 1,125 allocations, all from special pool, and `uac2wdm.sys` loaded and unloaded 15 times) and `kd` attached | 55 | 0 |

The unplugs were during `play` at 44.1 and 48 kHz, `rec`, `duplex` and `two`, 0.3 to 6 s in, twice after a series of plays and recordings as the earlier reading's. After each the agent answered, so the program had returned; in the traces read, the three REMOVE_DEVICE requests came. The stop of the earlier reading was not seen again, so its cause is not established: whether it is in this driver, in `uac2wdm.sys` or in Windows' audio stack is not known. No stop was observed in these 55 unplugs with Driver Verifier enabled; this does not exclude an IRP lifetime or pool-use defect.

## This driver, xHCI98 and WINUSB 1.4-pre

The path this driver takes at a function's SURPRISE_REMOVAL and REMOVE_DEVICE, `hcdPdoQuiesce` and the IRP's handling in `HcdDevicePdoPnp` (`src/wdm/rdcu_hcd_pdo.c`), came from xHCI98 (its `src/hcd_pdo.c`, `hcdPdoQuiesce`, at 3.6.0.0, commit `044021d`, SHA-256 `db4f2e73060deaf792dd6d015972ec1d8c87a7f72016d8c86641065d71d130f0`): it waits for `UrbsPending`, subject to its DMA-staging exception, and drains deferred refusals (`RefusedPending`) only for REMOVE_DEVICE. WINUSB 1.4-pre's WDM bridge completes the requests it has parked at both (`src/wdm/winusbw.c`, SHA-256 `70db2e252b28b4edc5bf627048da42a47e5ec49ffd9cfeec241b608ca5439a5e`, the PDO's PnP: SURPRISE_REMOVAL and REMOVE_DEVICE call `unpark_all`). Neither completes requests a class driver's own stack holds above it, as PortCls's queue of KS requests: those never reach the bus driver. No defect of code from WINUSB was found, so the maintainers' rule on WINUSB 1.4-pre's fixes has nothing to compare.

## Not read

- The XP stop's dump, and any XP reading with Windows' own EHCI stack.
- The pending IRPs of the 2000 failures without the debugger, and of the failure with Windows' own EHCI stack.
- `uac2wdm.sys`'s own state at the failure: its symbols for the committed image are not kept, and its trace build was not run.
- Real machines and real audio devices; other class drivers; Windows 98 SE, ME, Vista and later.
