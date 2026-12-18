# 0021 - Windows ME: a fault at `KERNEL32`'s addresses at a start with `rdcuehci.sys` loaded

**State.** Fixed on the branch for the take-over at `SYSSTATE_KERNEL32INITED` or later, with the driver quiet until then. No faults were observed in ten ME ICH9 emulator runs of the default-mode release package. The mechanism remains unknown. The same signature seen with the platform drivers (below) is followed up in their own repository.

## What was observed

`docs/testing/rdcuehci-dev-readings.md`: `rdcuehci.sys` built from `dev` at `1fe6fbf` (rdc-usb-core `9d85f66`, the qemu flavour), installed from the package's `98-me\` folder on Windows ME 4.90.3000 (xHCI98's `t37me/winme-stock-base.qcow2`, through new overlays) in QEMU 11.1.0 under TCG, `-machine pc -cpu pentium3 -m 256`.

| Start | Controller | What was on the screen about two and a half minutes after QEMU started |
|---|---|---|
| The fifth start of the ICH9 overlay, the third with the driver, the first with `RdcUsbDebugLevel` 4 (written with `regedit` at the start before, which shut down cleanly) | `ich9-usb-ehci1` with its three UHCI companions; a full-speed keyboard and mouse on ports 1 and 2 | The system's blue text screen: "An error has occurred. To continue: Press Enter to return to Windows, or Press CTRL+ALT+DEL to restart your computer ... Error: 0E : 0177 : BFF77328". Enter gave a black screen, then a text-mode cursor; QEMU was stopped after a minute. The next start went to Safe mode by itself (ScanDisk first); the start after that, with the log still at level 4, reached the desktop and worked |
| The third start of the `usb-ehci` overlay, the first with the driver | `usb-ehci` alone, no USB device at the start | The same screen, "Error: 0E : 0177 : BFF6E365". Keys sent for Start, Run then dismissed it to a black screen with a text-mode cursor; the driver's log showed the stick plugged in later enumerated and handed to Windows ("PnP: device 0 (46f4:0001) to Windows' USB drivers"), so the kernel and the driver were running. QEMU was stopped by hand; the next start went to Safe mode, the one after reached the desktop |

Both times the driver's log up to that point was the same as at a start that worked: loaded, the controller found and started, and at level 4 the full-speed devices handed to the companions. Exception 0Eh is a page fault; selector 0177h is a ring 3 selector, and `BFF6xxxx` to `BFF7xxxx` is where Windows ME's `KERNEL32.DLL` lies, so a program running at the start faulted in `KERNEL32`. The other four starts with the driver in normal mode (the ICH9 overlay's first, second and fourth with it, and the `usb-ehci` overlay's second with it) reached the desktop; the Safe mode starts do not load it. The fault was absent in the four starts of the same images before installation.

## Seen again

Each is an emulator reading; the earlier sightings below are single starts on new overlays. The take-over record describes the restored overlay and the two reruns for the later STOP leg.

- `docs/testing/issue-0016-0020-after-0022.md`: the ICH9 layer's first start with the driver, no USB device plugged in, "Error: 0E : 0177 : BFF7B018", the next start in Safe mode, the start after normal.
- `docs/testing/issue-0016-0020-dpc-watch.md`: the tenth start on the ICH9 set (trial i3), "Error: 0E : 0177 : BFF775DD", no desktop.
- `docs/testing/issue-0018-readings.md`: two blue screens in a guest's first start after the driver was put in place, before any USB device was plugged in, each not seen at the next start: ME, "Error: 0E : 0177 : BFF77328", on an image given the changed driver by a copy, and 98 SE, "A fatal exception 0E has occurred at 016F:BFF86EBD", at the cold start after the install. That record notes that `dev`'s build, with none of its change, gave the same screens and the same ME address, so the fault is not that change's.
- `docs/testing/rdcuehci-release-readings.md` and `rdcuehci-release-package.md`: the release flavour, 0 faults in the 2 starts with the driver loaded, in each record. The other readings were made with the qemu flavour; nothing here says the flavours differ.
- [The take-over record](../testing/rdcuehci-vmm-take-over.md): `memedata.r.k-me-stop`, Windows ME, the ICH9 set, the qemu driver image at `66187e2f`, second boot after restoring the pre-disable disk: "Error: 0E : 0177 : BFF77328", before the held desktop and before CM disable. The driver logged controller start, held take-over and defer, with no fault line. One occurrence in this leg; not repeated in its two reruns, `memedata.r.k-me-stop-rr1` and `memedata.r.k-me-stop-rr2`, which passed every check on both boots. The evidence neither attributes the fault to the driver nor clears it. [Issue 0035](0035-me-ehci-stale-fat-sector-at-shutdown.md) records the STOP reading's limits separately from its fixed storage failure.
- [Issue 0112](0112-me-kernel32-fault-at-start-with-the-usb4-network-drivers.md) records the same signature in Windows Me emulator starts with the USB4 network drivers installed and no controller in use under `rdcuehci.sys`.

## The faulting code on 98 SE

Two 98 SE runs on real-adapter rigs (emulator readings; QEMU 11.1.0 under TCG, `-machine pc -cpu pentium3 -m 256`, `usb-ehci`), each read from a memory dump taken at the fault screen, answer the request below to name the faulting program:

- `t2ub98bsod-98se-102`, boot 3, and `t2ub98final-98se-1`, boot 4: "A fatal exception 0E has occurred at 016F:BFF86EBD". Each is the first boot with `rdcuehci.sys` loaded (put in place by New Hardware at the boot before in the second run). The two fault frames, found on the ring 0 stack, are byte-identical: EIP BFF86EBD, CS 016F, error code 6 (a user-mode write to a page not present), EAX and CR2 00400000, ESP 0001E634, EBP 0001E6BC.
- The instruction is `mov word ptr [eax], di` in `KERNEL32`, in the function that starts at BFF86DE5. It reserves 0x20000 bytes ending at 0x400000 and commits 0x10000 of them read-write, then reserves and commits a second buffer at 0x420000; both calls succeed. Its first write to 0x400000 faults. It is building a table from `KERNEL32`'s own resource directory. So `KERNEL32` wrote to a page it had just committed and the pager did not resolve the fault.
- The process is the Win32 bootstrap, the first process, on the `KRNL386` stack. The fault came after Create_Process and before the first Create_Thread and Kernel32_Initialized, so Win32 exception dispatch was not yet up and the screen says "fatal"; after Escape the system has no Win32 core, which is the black screen.
- Count: 2 faults in about 22 such boots in the series (boot 3 passed in 19 of the 20 runs before and around the first). A rerun of the same kit with no other virtual machines on the host passed that boot. Host load does not explain it either: the first faulted under about 4 other emulators, two earlier runs passed under similar load, and the second faulted under low load.
- Nothing guest-visible differs from the passing runs: the QEMU command lines, the base image and the debug console log up to Create_Process match. The memory is not short (60.2k of 65.5k pages zero in both dumps). No code of rdc-winwdm is on the stack, and in the first run no USB device was attached. The controller driver is the only common factor, which is this issue's condition; a fault of the emulator (TCG) fits as well, and so does indirect corruption of paging state or stray EHCI DMA. The dump cannot tell them apart.

## ME emulator readings with interrupt and polling variants

These four instrumented variants are emulator readings on rig98
me-ich9, using the kit-781563d35 base and the release flavour with
port E9 markers.

| Variant | Emulator runs (round name suffix) | Boots with fatal exception 0E |
|---|---|---|
| Forced polling, no interrupt object | d7e4a through d7e4e | 2 of 5 |
| Connect only, with controller interrupts off | d7e1a through d7e1e | 2 of 5 |
| Line enabled after KERNEL32INITED | d7e2ba through d7e2be | 1 of 5 |
| Line enabled at controller start | d7e3a through d7e3e | 1 of 5 |

The ME fault addresses recorded for this issue are BFF77328, BFF7B018,
BFF6E365 and BFF775DD. The ME dump identifies the Win32 bootstrap on the
KRNL386 stack. KERNEL32's first write to the region at 0x400000 faults
after the memory was committed, and the pager does not resolve it. The
translated interrupt grant was level-sensitive and shared. ELCR and PIC
masks were unchanged around the connect.

In the four instrumented variants, the faulting boots started the
controller at VXDINITCOMPLETED (0x40000000), during the Win32 bootstrap.
The controller start includes contiguous DMA allocations and schedule
start. The forced-polling faults occurred without an interrupt object.

The earlier ME STOP-leg reading above also saw one fault with take-over
held. The later polled emulator reading d7e5be saw one fault at
0177:BFF77328 while take-over was still deferred under the new threshold.
The cause is still unknown.

In both delivery modes, the branch defers the whole take-over until
SYSSTATE_KERNEL32INITED (0x50000000) or later, after the Win32 bootstrap
has finished ([design record 0081](../design/0081-vmm-ehci-take-over.md)).
In automatic mode ME again prefers the interrupt line when Windows
grants one and the connection succeeds ([design record 0023, section
13.11](../design/0023-rdcuehci-completions-in-the-interrupt-dpc.md)).
Quiet deferral is a further mitigation. Until the worker observes
SYSSTATE_KERNEL32INITED, the VMM worker waits one second between state
checks without making a work pass, and the poll timer arms for one second.
On rig98 me-ich9 with the release flavour and port-E9 markers, the later
threshold with the worker waking every 10 ms saw one fault in five polled
emulator runs, during deferral, and no faults in 15 line runs. Quiet
deferral saw no faults in ten emulator runs, five line and five polled.
The instrumented emulator readings are rounds ehcislow-d7e1a through
ehcislow-d7e1e, ehcislow-d7e2ba through ehcislow-d7e2be,
ehcislow-d7e3a through ehcislow-d7e3e, ehcislow-d7e4a through
ehcislow-d7e4e, ehcislow-d7e5aa through ehcislow-d7e5ao,
ehcislow-d7e5ba through ehcislow-d7e5be, ehcislow-d7e6aa through
ehcislow-d7e6ae, and ehcislow-d7e6ba through ehcislow-d7e6be.

The no-driver baseline on rig98 me-ich9 (winme-stock-base.qcow2)
observed zero faults in ten emulator runs, ehcislow-d7e0a through
ehcislow-d7e0j. The package's rdcuehci.inf hardware ID was changed so
that nothing binds to the EHCI controller. Each run included three install starts and a use start with the keyboard and stick present.

The default-mode release package had zero observed faults in ten ME ICH9
emulator runs. In separate coverage, both 98 SE ICH9 stress runs passed.
See the [release-package reading](../testing/rdcuehci-interrupt-throughput.md#the-release-package-the-interrupt-and-mes-start).

The same ME signature, 0E at 016F:BFF62170, was also seen at the first start after installing the platform drivers (`PLAT.VXD`, no USB driver), which belong to a separate repository with its own follow-up. So the fault is not specific to `rdcuehci.sys`; it fits any rdc driver that is busy during ME's Win32 bootstrap.

## Earlier sightings, then the 98 SE reading

So the fault is not confined to ME: a 98 SE start has shown a page fault at a ring 3 address in the same region, with the driver put in place. The run of starts with the driver installed but disabled in the hardware profile, which the next reading asks for, has not been made.

## What to read next time

- On fresh ME overlays with the release package, force polling and check
  whether the first boot with the driver reaches the desktop.
- Read the VMM state directly at take-over on ME and on the first boot
  with the driver on 98 SE. Check for interrupt claims during use in
  automatic mode with the line connected.
- On 98 SE, run the control with the driver installed and disabled in
  the hardware profile.

## Counted with and without the controller

`docs/testing/issue-0016-0020-gate-and-timer-poll.md` (emulator readings): Windows ME on new overlays of a layer on which the driver had just been installed by the Add New Hardware wizard (`rdcuehci.sys` from `wt/ehcime` at `a6ea620b`, the qemu flavour), each start the first of its overlay, the screen read every 5 s for 300 s: 8 starts on `usb-ehci` with the driver loaded and 8 with no USB controller, the driver installed and not loaded, 0 blue text screens in either; each screen at 300 s in graphics mode. The 12 trials of the same record, 4 with `dev`'s image at `e683401a` and 8 with the branch's, each the first start of a new overlay with the driver loaded, all reached the desktop. With no fault in either set, the count does not say whether the driver's being loaded is needed for it; the earlier sightings were with other images (above), and whether that matters is not read.
