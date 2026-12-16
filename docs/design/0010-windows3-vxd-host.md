# 0010 - The Windows 3.x VxD host: 386 enhanced mode on a VxD of this project's own, for the interim xHCI core

**Status: Superseded** by roadmap question 141 (maintainers: "rdc-usb-dos only (Recommended)"): Windows 3.x in 386 enhanced mode is carried by rdc-usb-dos's Phase 7, and this record's work and decisions are carried by that phase's design record; this record is kept as history and is not a plan. Formerly: **Status: Proposed (draft).** Nothing here is agreed beyond the maintainers' answers quoted in sections 2 and 13. The direction is the maintainers' (section 2); the form, the services, the names and the order proposed here are drafts for them, and every name, default and sentence a user sees is a draft (`AGENTS.md`, "The rules that define this repository"). Where the maintainers have not answered, a choice this record makes is adopted for the work, open to them, and section 13 says so. Every statement this record could not confirm from a primary source is marked **to be verified**; section 12 lists them with their state. Revised after a reading of the first draft found faults in its clock for Windows 3.0, its exit, its interrupt fall-back, its claim about the event budget, the place of its coexistence check and its memory text; each is addressed below, by a change of design or as a stated limit or open item (section 14 lists them).

**Roadmap tasks:** 23.1 to 23.6 and 23.8 (Phase 23 as rewritten with this record); it leaves to later records the storage companion (section 8.3, rdc-usb-dos's), the mouse driver if one is made (section 8.2), the Windows-side programs (installer and USB Tree, tasks 23.8 and 23.10, beyond their form) and every controller type after the first (task 23.5).

**What it was written from.**

- This repository at `f86c8bf86d0176258613bc1b0bc0873ee9a92e20` (branch `dev`), with `dev`'s later roadmap questions merged: `AGENTS.md`; `docs/roadmap.md` ("The goal", Phase 23 and its tasks, questions 7, 8, 28, 82 and 87 to 90); design record 0003 (the Windows 95 VxD host) and `src/vxd` (`rdcuent.asm`, `rdcuvxd.c`, `rdcuos.c`, `rdcuhost.h`, `README.md`), `scripts/build-vxd.ps1` (its pin check, lines 52 and 86-101: `src/include`, `src/common`, `src/uhci` only), `scripts/imports/rdcuhcd.vxd-x86.allow`; design record 0006 and `src/nt/ntmain.c` (how the NT host builds the class cores in and connects the controller's line); `docs/testing/test-plan.md`; `docs/media-and-kits.md`.
- rdc-usb-core at `fdc97bdcba3fe4500d354361dd5d56aad4db9045`, the commit `src/vxd/core.commit` names: `src/include/usbos.h` (the interim seam, 23 services), `src/include/usbnt.h`, `src/include/rdcuhost.h`; `src/xhci-interim/hcxhci.c`, read for this revision at `WaitOp` (221-238), `XhciStart`'s reading of `RdcUsbUseInterrupts` (647), its waits (659, 687, 700-712, 734, 821) and its write of `IMAN` (817), `XhciStop` (842-855) and `XhciInterrupt` (1688-1719); `src/common/usbdisc.c`, `UsbShutdown` (186-211); its design records 0006, 0007, 0011 (sections 3 and 7) and 0013.
- rdc-usb-dos at `a28dba412983127025cf67530e96a662303b9d31`: `AGENTS.md`, `docs/roadmap.md` (Phase 7, D21, D22, questions 5 and 8), `docs/architecture.md` (WINUSB's arrangement), `docs/design/0001-winusb-placement.md` (section 5, the names `RDCUENH.386` and `RDCUMOUS.DRV`, question 8 and the VxD device id `6D40h`), `src/win386/README.md`.
- rdc-usb-class-drivers at `ada271b9e9dca5e0ba65d5416cb4d54ef0a67eba`: `src/hid/usbinput.h`, `src/storage/usbscsi.h`, `src/storage/README.md`, `docs/roadmap.md` (Phase 12).
- WINUSB 1.2, https://github.com/ages2001/WINUSB, commit `931b07fed072d1234be0c9c70c0760d43a746722`, in rdc-usb-core's mirror `external/WINUSB`, as interface documentation (`AGENTS.md`, "Third-party material and provenance"): `src/vxd/vxdent.asm`, `src/vxd/platvxd.c`, `src/build.sh`, `src/buildtools/genserv.py`, `MANUAL.md`. Where this record leans on it, it says so; what WINUSB only claims is marked to be verified.
- An evaluation of WINWDM 1.0 made for the maintainers before question 82, kept outside every repository, cited in words only (as in Phase 23): its 386 enhanced mode backend has no interrupt hook, no memory-mapped register mapping, no contiguous memory with physical addresses, no timer or clock, no settings read and no PCI configuration write, and supplies 4 of the 23 services of the interim seam under usable names. Nothing of WINWDM is used or carried here.
- **The Windows 3.0 DDK, as a reading reported with the findings (section 14)** (not reread for this revision): its chapter 39 (VTD's services: no `VTD_Get_Real_Time`), section 19.5 (`_PageAllocate`), sections 37.2 and 37.3 (VPICD, the sharing option), and its profile services. Section 12 marks what that reading settled.
- **The Windows 3.0 DDK as held since** (roadmap question 117, carried out): the kit of 5.25-inch 1.2 MB floppy images held as the folder `ddk/win30-ddk-1990-06-01-525-floppies` (`docs/references/README.md`; the SHA-256 of the archive it came from is `1903cc7408cc97546deda33ac1626d2c8a4fce60d9da39b59406159c4e123f65`). Its virtual device disks are `Vdk1.img` (SHA-256 `a74dff200c5a9be7a2a35d7c7f2198f57980106a188ab8d7988f40a3e5590d88`) and `Vdk2.img` (`ff3cfbda49c146c180e4cf011653868c445138925183e82549c6ac063065c6a7`); their files are stored in Microsoft's COMPRESS format and were decoded off the kit, nothing of it run. Read: `Vdk1.img`'s `INCLUDE\VMM.INC` (decoded SHA-256 `28bd6edaba10434dfcad26bfcdab8dbd1a3cc28100cd6910c67397d8c05f92e9`), `INCLUDE\VTD.INC` (`c9de8d18f2dc8529b9ea64e9f974aefdac3c4af6792ce60d958adff3414a695f`), `INCLUDE\VPICD.INC` (`2727ec5678b3a6085958d95542764526b25e518070473dccd580334044db5661`) and `INCLUDE\VKD.INC` (`11becff50b3fed4f080a795925788f670c2bde6f645926c8bf6198b61211b947`, the same file as the 3.1 kit's); the uses of `Get_System_Time` in the kit's sample VxDs; and the names in its debug `TOOLS\DEBUG\WIN386.SYM`. The disks carry no manual: the chapters and sections cited in the bullet above are of the printed guide, not in this kit, and stand as that reading reported them. Section 5.10 and section 12 say what this kit settles. **The Windows 3.1 DDK** is held (`win31-ddk.iso`); for section 5.10 only, its `VMM.INC`, `VTD.INC` and `VDAG31.TXT` were read (named with their SHA-256 there); every other 3.1 fact below is WINUSB's use or to be verified. No guest was run and nothing was built for this record.

## 1. What this record settles, and what it leaves open

It proposes the scope (section 3), the VxD's form, its states and loading (section 4), each service of the interim seam on the Virtual Machine Manager of Windows 3.x with where Windows 3.0 differs, the clock, the budget's true bound, interrupts, memory, the exit and Windows 3.0's clock (section 5), what is shared with the Windows 95 host (section 6), the startup gate (section 7), the class cores and how keyboard, mouse and storage reach Windows (section 8), the settings (section 9), the folder, toolchain, service list and installer (section 10), the tests (section 11), the facts to be verified (section 12), the questions (section 13), what a code review found and where each is answered (section 14), and the order of work (section 15). Phase 23 of `docs/roadmap.md` has been rewritten to this record.

## 2. Decisions that stand

Each is quoted from where it is recorded.

- **The host** (roadmap question 82): (maintainers: "Own VxD host later (Recommended)"), the option chosen reading: "a Windows 3.1 VxD host of our own for the interim xHCI core, needing nothing of WINWDM; a design record first, scheduled after the parity work". This record is that design record.
- **The code shared with the Windows 95 VxD** (roadmap question 87): (maintainers: "Common code + thin hosts"), the option reading: "Allocator, executor, seam helpers shared; lifecycle, services, settings, input kept per system; Windows 3.x parts under src/win3." (Section 6.)
- **The device id** (roadmap question 88): (maintainers: "Own id now, e.g. 6D41h"), the option reading: "A stable id of its own before anything needs to find the VxD; collision check first." (Section 4.2.)
- **Windows 3.0 first a loader test** (roadmap question 89): (maintainers: "Test the loader first (Recommended)"), the option reading: "Run the 3.0 loader test now; if 3.0 accepts it, one image for both is back on the table; if not, 3.1x first with 3.0 as the next milestone." (Section 3: the test was read, and 3.0 accepts it.)
- **One image for Windows 3.0 and 3.1x** (roadmap question 93): (maintainers: "One image for 3.0 and 3.1x (Recommended)"), the option reading: "Design for both from the start; the 3.0 clock gets its own design; differences chosen at run time from the VMM version." (Sections 3 and 5.2.)
- **The storage companion** (roadmap question 90): (maintainers: "Yes, as you suggest"), the option reading: "rdc-usb-dos owns the real-mode companion's source and record; rdc-usb-windows bundles its pinned binary for Windows 3.x; the record says how it relates to rdc-usb-dos's own 386 enhanced mode driver." (Section 8.3.)
- **The systems** (`roadmap.md`, "The goal"): "Windows 3.0, 3.1 and 3.11 and Windows for Workgroups 3.11, in 386 enhanced mode only; real and standard mode stay rdc-usb-dos's" (maintainers).
- **Beside rdc-usb-dos's 386 enhanced mode driver, never with it** (`roadmap.md`, "The goal"): ("Side by side, not together"); rdc-usb-dos D22 binds both repositories; "How that is held is rdc-usb-dos's question 5 (task 23.9 here)".
- **WINWDM** (`roadmap.md`, "The goal"): "WINWDM is an external dependency" ("External dependency"). Under question 82 this host needs nothing of it.
- **The interim xHCI core** (rdc-usb-core record 0011, "Decided"): (maintainers: "xHCI98 move, plus USBNT as a stopgap").
- **The wait** (rdc-usb-core record 0007): "A parked stack meets it (maintainers: "Yes, a parked stack is fine")".
- **Toolchain, imports, settings, names** (`AGENTS.md`; `roadmap.md`, task 0.1 and "Decided for every RDC repository"): Open Watcom 2 and NASM for the WINusb code; an explicit, checked list of each binary's imports; every setting written by the installation and documented in `docs/using/`; the prefix `rdcu`, within 8.3; settings `RdcUsb` plus xHCI98's wording.
- **New assembly needs a design record** (`AGENTS.md`, "Coding style"). This record is that record for the assembly section 10.1 names.

## 3. Scope

**In:** Windows 3.1 and 3.11 and Windows for Workgroups 3.11 in 386 enhanced mode on a PC with PCI, and Windows 3.0, in one image (question 93). One VxD of this project's own, loaded by Windows at its start, that runs rdc-usb-core's interim xHCI core and common code on the core's interim seam (`usbos.h`), polling; and, built into the same image, rdc-usb-class-drivers' HID core, with the storage core once its companion exists (section 8).

**Not in:** real and standard mode, DOS, Windows 1 and 2 (rdc-usb-dos's, decided); Windows/386 2.x; a machine with no PCI configuration mechanism #1 (section 5.6); more than one processor. WDM binaries are not loaded on Windows 3.x by this host: there is no shim and no WDM layer there (section 8.1).

**Windows 3.0.** Question 82's option names "a Windows 3.1 VxD host"; the goal names 3.0 with 3.1x. The maintainers asked for a loader test first (question 89). A loader test on the emulator, Windows 3.0's VMM answering `Get_VMM_Version` with 0300h, loaded test VxDs whose DDB says SDK 030Ah, 0300h and 0400h, and WINUSB 1.2's `.386`, each running `Sys_Critical_Init`, `Device_Init` and `Init_Complete` and reaching Program Manager; VMM 3.10 refused 0400h ("A device file specified in the SYSTEM.INI file is corrupted ...") and loaded 030Ah and 0300h. So Windows 3.0 loads a VxD stamped for 3.10 (an emulator reading; VMM 3.00 appears not to check the field). Then decided (question 93): one image for 3.0 and 3.1x, designed for both from the start, the differences chosen at run time from the VMM version (section 5), the 3.0 clock with a design of its own (section 5.10).

## 4. What the VxD is

### 4.1 Its form and its states

A static VxD, loaded by Windows at every start in 386 enhanced mode from a `device=` line in the `[386Enh]` section of `SYSTEM.INI` (Windows 3.x has no registry and no Configuration Manager). Its states, each named in its log:

| State | Entered at | What holds |
|---|---|---|
| **Off** | Load | Nothing taken |
| **Gated out** | `Device_Init`, the startup gate (section 7) finds another USB driver; or, on Windows 3.0, the clock check finds no millisecond clock (section 5.10) | Nothing taken, no controller touched, logged with the reason; stays so until Windows exits |
| **Prepared** | `Device_Init`, the gate passed | Settings read, PCI BIOS asked, the pool taken, the windows mapped and checked; no controller register written, no time-out armed |
| **Ready** | `Init_Complete` | The readiness gate set; the time-out armed; the next global event starts the worker |
| **Starting** | The worker is about to enter `UsbInit` | The core may be writing controllers; the host counts the start as begun before the call (section 5.9) |
| **Running** | `UsbInit` returns | Deferred runs and worker passes |
| **Stopping** | `System_Exit` | Admission closed; the exit of section 5.9 |
| **Stopped** or **Stop failed** | End of the exit | Every controller halted, or one that would not halt named and handled as section 5.9 says |

The control messages:

| Message | What the host does |
|---|---|
| `Sys_Critical_Init` | Clears its uninitialized data (VMM does not clear those pages) |
| `Device_Init` | The startup gate first (section 7), before any write to a controller or to configuration space. Then: the settings from `SYSTEM.INI` (section 9); the PCI BIOS asked once (section 5.6); the pool (section 5.5); the PCI functions of class 0C03h found and the memory window of each it may take mapped and checked (section 5.5); the interrupt mode chosen for all controllers before any start (section 5.4). Every service restricted to initialization is called here and never again |
| `Init_Complete` | Sets the readiness gate and arms the time-out. No global event does work before the gate is set, and no keystroke or pointer event is delivered before it (VKD gives forced keys to the focus VM, which must exist; WINUSB holds them for the same reason, `platvxd.c` 364-376) |
| `System_Exit` | The exit of section 5.9 |
| `Sys_Critical_Exit` | Nothing more |

Why `Device_Init`: on Windows 3.0 `_PageAllocate` with `PageUseAlign` and the profile services are restricted to initialization (section 12, confirmed for 3.0), WINUSB takes its pool and maps its controllers there, and `_MapPhysToLinear` may be restricted the same way (to be verified).

### 4.2 The DDB, the name and the id

- **The DDB.** WINUSB builds its Windows 3.x DDB from the same source as its Windows 95 one, with SDK version `030Ah` (`vxdent.asm` 42-46). This host's Windows 3.x DDB is its own file under `src/win3` (section 6). Windows 3.0 loads a DDB stamped `030Ah` (section 3, the loader test; section 12, item 1); Windows 3.1 refuses one stamped `0400h`.
- **The file and module name:** `RDCUHCD.386`, module `RDCUHCD ` (question 4, adopted for the work). rdc-usb-dos's enhanced mode driver is `RDCUENH.386`.
- **The device id:** an id of its own from the start (question 88: "Own id now, e.g. 6D41h"), `6D43h` (the first proposal, `6D41h`, is the platform's: The maintainers decided the RDC VxD id registry: `6D40h` rdc-usb-dos, `6D41h` the platform VxD (rdc-platform-drivers), `6D42h` winhid, `6D43h` this Windows 3.x host.), beside rdc-usb-dos's provisional `6D40h` and like it an unregistered, self-chosen id defined in one place, with the collision check first: before it is fixed, the ids of the VxDs on the media of Windows 3.0, 3.1, 3.11 and Windows for Workgroups 3.11, of WINUSB (`3D33h` to `3D35h`) and of rdc-usb-dos are read and the id is shown to be none of them, the check recorded beside the names check (`docs/names-to-avoid.md`). With an id the host can export an entry that other software finds by id with INT 2Fh AX=`1684h` (BX the id), the Windows 3.x way: finding a VxD by name (`Get_DDB`) is a Windows 95 addition (section 12, confirmed). Two VxDs with one id cannot both load, so the id also keeps two copies of this host from loading.
- **Its entry:** a V86 and protected-mode API with one function in the first image, "version and state" (section 4.1's states), so that the installer, rdc-usb-dos's installer and the storage companion can find a running host; more functions only with the sections that need them.
- **Init order** `Undefined_Init_Order`, after VPICD, VTD and VKD, whose services it calls. The 3.0 kit's `VMM.INC` gives the same order (`VPICD_Init_Order` 0C000000h, `VTD_Init_Order` 14000000h, `VKD_Init_Order` 38000000h, `Undefined_Init_Order` 80000000h).
- **What the 3.0 kit says of the DDB and the id.** Its `VMM.INC` stamps `DDB_SDK_Version` with `DDK_Version`, 300h there, and marks the field reserved to VMM; nothing in the kit says whether VMM 3.00 checks it, so the loader test (section 12, item 1) stays the evidence for `030Ah`. Its device ids run from `VMM_Device_ID` (1) to `TSRLoad_Device_ID` (1Eh); `6D43h` is none of them, one part of the collision check, which still reads the VxDs on the media.
- **No INT 2Fh multiplex id** and no real-mode part of its own.

## 5. The seam, service by service, on the Windows 3.x VMM

The seam is rdc-usb-core's `src/include/usbos.h`, frozen until rdc-usb-core's record 0006 replaces it with `rdcuhost.h`. Every core call is made from the host's global event, or at `System_Exit` (section 5.9); from the time-out nothing of the core, and from the interrupt handler only the core's claim (section 5.4).

**What a global event makes safe, and what it does not.** A global event runs when VMM is at a point where it may call VxD services; it does not make an arbitrary call into Windows, the BIOS or DOS safe. VMM is not reentrant into a VM's code from there; DOS may be inside a function in any VM; the BIOS may be in the middle of a call. So the host makes no BIOS, DOS or Windows call from the time-out, the interrupt handler or a global event: the PCI BIOS and the gate's INT 2Fh scan are made only at `Device_Init`, through nested execution in the System VM with its client state saved and restored (sections 5.6, 7); the keyboard is given to VKD by its service (section 8.2); the mouse's delivery into Windows' code, if one is made, has its own System VM contract (section 8.2). The time-out calls only `Schedule_Global_Event` and `Set_Global_Time_Out`, which may be called asynchronously (section 12, confirmed for `Schedule_Global_Event` on 3.0 and 3.1); the interrupt handler only the core's claim, `VPICD_Phys_EOI` and `Schedule_Global_Event`.

| Seam | Windows 3.1 and 3.11, WfW 3.11 | Windows 3.0 | Windows 95 host (record 0003) |
|---|---|---|---|
| `OsAlloc`, `OsFree`, `OsDmaAlloc`, `OsDmaFree` | One pool from `_PageAllocate` (`PG_SYS`; `PageUseAlign`, `PageContig`, `PageFixed`) at `Device_Init`; `OsDmaFree` does nothing (section 5.5) | The same; confirmed for 3.0 (section 12) | The same, at `Init_Complete` |
| `OsTimeMs`, `OsStallUs` | `VTD_Get_Real_Time` (the 3.1 DDK, section 5.2) | `Get_System_Time`, a count of milliseconds, behind a check at start; a stall rounded up to whole milliseconds (section 5.10, proposed): `VTD_Get_Real_Time` is not a service of Windows 3.0 | `VTD_Get_Real_Time` |
| `OsSleepMs`, `OsEventWait`, `OsWakeWorker`, the deferred run | `Set_Global_Time_Out` schedules `Schedule_Global_Event`; the worker on its parked stack | The same | The same |
| `OsLock`, `OsUnlock`, events | Interrupts off and EFLAGS saved; events a flag | The same | The same |
| The interrupt | VPICD, one descriptor per physical IRQ (section 5.4); not on by default | The same; sharing confirmed on 3.0 | Polling only |
| `OsMapMmio`, `OsUnmapMmio` | `_MapPhysToLinear` at `Device_Init`, checked, answered from a table | The same, to be verified | Nothing mapped |
| `OsPciRead`, `OsPciWrite` | Mechanism #1; the PCI BIOS asked once at `Device_Init` | The same | Mechanism #1 |
| `OsIn*`, `OsOut*` | Port instructions at ring 0 | The same | The same |
| `OsLogStr` | Port `E9h` | The same | The same |
| `OsGetConfig` | `SYSTEM.INI` at `Device_Init` | The same | The registry |
| `OsNotifyChange` | Counted | The same | Counted |

### 5.1 The lock

As record 0003, section 6.4: one processor; ring 0 code is not preempted by another VM's ring 0 code; the global event runs to its end unless it blocks, and this host never blocks in one; only an interrupt handler can run inside it. `OsLock` saves EFLAGS and turns interrupts off, `OsUnlock` puts them back, which also excludes the interrupt handler of section 5.4; a park is never made with the lock held.

### 5.2 Time

**Windows 3.1 and later:** `VTD_Get_Real_Time` (1,193,182 counts a second), read as `src/vxd/rdcuvxd.c` reads it on Windows 95. Windows 3.1's VTD has it: the 3.1 DDK's `VTD.INC` lists it and its `VDAG31.TXT` documents it (the count in EDX:EAX, in a unit the text gives as 0.8 microseconds, the timer's 0.838).

**Windows 3.0: section 5.10.** With one image for 3.0 and 3.1x (question 93) the 3.0 clock is required; it is designed in section 5.10, proposed. `VTD_Get_Real_Time` is not in Windows 3.0's documented VTD services (section 12, refuted for 3.0). The first draft's fall-back, reading the timer chip's channel 0 and counting its wraps at every event, cannot measure elapsed time: an event delayed past one reload misses a wrap, and VTD may reprogram the reload at any time (a program's request for a faster tick), so the count's period is not known to the host. It is withdrawn. Until section 5.10's clock is agreed, built and its check read (R12), the image refuses to start USB on VMM 3.00, logged.

**The rate of the time-out.** A global time-out fires no more often than VTD's interrupt period, whose default in enhanced mode is to be verified; if it is too long, the host asks for a shorter one with `VTD_Begin_Min_Int_Period` at `Init_Complete` and gives it back with `VTD_End_Min_Int_Period` at `System_Exit`. The first reading logs the longest gap between events, as the Windows 95 host does.

### 5.3 The worker, and what the budget does and does not bound

As record 0003, section 6.3: a time-out every 10 ms schedules a global event; the event runs `UsbTick` at most once a millisecond and resumes the worker on its own 16 KB stack; a seam wait (`OsSleepMs`, `OsEventWait`) stalls in 50 us steps with the deferred run between them until the event's budget of 2 ms is spent, then parks.

**The claim, narrowed.** The 2 ms budget bounds only the stretches that end in a seam wait. It does not bound the interim xHCI core's own register waits: `WaitOp` (`hcxhci.c` 221-238) loops on `OsStallUs(200)` without going through the seam's wait, so it cannot park. Its uses, each inside one global event, during which no VM runs (interrupts stay enabled):

| Where | Wait | Longest |
|---|---|---|
| `XhciStart`, Controller Not Ready after power (659) | `WaitOp` | 1,000 ms |
| `XhciStart`, halting a controller the firmware left running (687) | `WaitOp` | 100 ms |
| `XhciStart`, reset and Controller Not Ready (734) | Two `WaitOp` | 2,000 ms |
| `XhciStart`, running (821) | `WaitOp` | 100 ms |
| `XhciStop` (852) | `WaitOp` | 50 ms |

The firmware's 220 ms (700-702, rdc-usb-core record 0013) is an `OsSleepMs` loop and parks. So a controller's start may hold Windows still for up to about 3.2 seconds, and each stop for 50 ms, on a controller that is slow or broken; a healthy controller (QEMU's, as read on the other hosts) answers in microseconds. This is stated as a limit of the first image. Making `WaitOp` park is rdc-usb-core's decision, not this host's (section 14, item 4; question 17).

### 5.4 Interrupts

The first image polls; the line through VPICD is the next step and is **not on by default** until each controller's interrupt mode, the routing, the acknowledgement and the shutdown below are settled and read (question 6, adopted for the work).

**The mode is chosen before any start, for all controllers at once.** `XhciStart` reads the one global setting `RdcUsbUseInterrupts` (`hcxhci.c` 647) and writes the controller's `IMAN` with its Interrupt Enable from it (817); a controller started with interrupts on raises its line from then on. So the host cannot fall back to polling for one controller after its start. In the first version with interrupts:

1. At `Device_Init`, for every function the host may take, it reads the line from configuration space (offset 3Ch); a value of 0 or `FFh`, or a line above 15, means no line.
2. It groups the controllers by physical IRQ and virtualizes **each IRQ once**, with one IRQ descriptor (`VPICD_Virtualize_IRQ`, the option `VPICD_Opt_Can_Share`, its hardware interrupt handler) whose reference data names the controllers on that line.
3. If any controller has no line or any virtualization fails, the host answers `RdcUsbUseInterrupts` with 0 for every controller (a global fall-back to polling), leaves the lines it virtualized masked and gives them back if VPICD lets it (`VPICD_Force_Default_Behavior`, to be verified), and logs which failed.
4. Only when every one succeeded does it answer 1, and unmask each line (`VPICD_Physically_Unmask`) after the core has started the controllers on it.

A per-controller mode needs the core to read the mode per controller (the host contract's `RDCU_START` carries one, rdc-usb-core record 0006, "The header's first form", item 11); until then the fall-back is global (section 14, item 3; question 18).

**The handler.** At interrupt time, under the seam's lock, it calls the core's `HCD_OPS.Interrupt` for each running controller on that IRQ, as the NT host's `Isr` does for its one (`src/nt/ntmain.c` 167-178), and claims if any claims. In INTx mode the interim core's claim (`XhciInterrupt`, 1688-1719) reads Interrupter 0's `IMAN`, takes the interrupt as its own only with Interrupt Pending and Interrupt Enable both set, clears `USBSTS.EINT`, clears Interrupt Pending by writing `IMAN` back, and reads `IMAN` back so that the clearing write has left the posted buffers before it returns: on a level-triggered line that is what deasserts the line before the host's end of interrupt. Then the handler calls `VPICD_Phys_EOI` and schedules the global event, where `UsbPollAll` runs. If none claims, it returns with carry set so that VPICD offers the interrupt to the next sharer. (MSI and MSI-X stay off for another reason: with them the controller clears Interrupt Pending itself once the message is written, and the claim would answer "not ours"; rdc-usb-core record 0011, section 7.)

**At exit,** the lines are masked before the controllers are stopped (section 5.9), so that an interrupt pending at the stop does not reach a handler whose controller is gone.

**Level and edge.** How VPICD of Windows 3.0 and 3.1 handles a level-triggered PCI line shared with a device whose own handler does not chain, and whether the line stays masked after a storm, is to be verified in readings (R9).

### 5.5 Memory and registers

**Three things kept apart.** The RAM installed in the machine; the RAM Windows manages (what its memory manager took at start, which may be less: a limit of the release, a `SYSTEM.INI` limit, or what DOS kept); and, for each page, its physical address (what a controller is given) and the linear address the host uses. `_PageAllocate` returns both for a fixed, contiguous run (`PageFixed`, `PageContig`, `PageUseAlign`; the physical address out; confirmed for Windows 3.0, section 12); every `OsDmaAlloc`'s physical address is the pool's plus the offset; nothing assumes the linear address says anything about the physical one.

**The pool.** One pool, taken at `Device_Init` (the flags above are initialization-only on 3.0), as an experimental ladder (question 13, adopted for the work): 256 pages (1 MB), then 128, then 64; each refusal logged with its size, the size obtained logged, and the host stops cleanly (Prepared is not reached; no controller touched) if even 64 pages are refused. The highest page given to `_PageAllocate` is exclusive (section 12, confirmed for 3.0), so the host gives `100000h`, the first page at 4 GB. There is no ISA 16 MB ceiling for a PCI xHCI: it masters the PCI bus with 32-bit addresses, so the pool may lie anywhere below 4 GB. The heap for `OsAlloc` is 128 KB of the pool; the rest is whole pages for `OsDmaAlloc`.

**`OsDmaFree` is a no-op, and the pool is retained** for the life of Windows: memory a controller may still reach is never handed out again (rdc-usb-core record 0008, gap U15). When Windows exits, VMM gives the pool's pages back to DOS's memory managers; a controller that has not halted by then could write into memory DOS reuses, which is why section 5.9 treats a stop that fails as its own case.

**The register windows.** At `Device_Init`, for each class 0C03h function the host may take (programming interface 30h in the first image), the host reads BAR 0: a memory BAR (not I/O); 64-bit with a high half of 0, or 32-bit; its address below 4 GB. A BAR below 4 GB does not prove VMM can map it: `_MapPhysToLinear` is called for 64 KB at that address and its result checked (a failure value, to be verified, or a first read of all ones); then the capability registers are read through the mapping (`CAPLENGTH`, `HCIVERSION`, `HCSPARAMS1`, `DBOFF`, `RTSOFF`) and the doorbell array (to the last slot) and the runtime registers (to Interrupter 0) are checked to lie within the 64 KB the core uses (discovery's `MmioLen`, rdc-usb-core record 0011, section 7). Any check that fails leaves that controller untaken and logged; nothing is written to it. `OsMapMmio` then answers from the table by physical address and length, and fails, logged, for anything else; `OsUnmapMmio` does nothing (no undo of `_MapPhysToLinear` is known on 3.x, to be verified), the mappings kept for the life of Windows.

### 5.6 PCI configuration

**At run time: mechanism #1** through ports `0CF8h` and `0CFCh`, the address register saved and put back with interrupts off across each pair, as on Windows 95 (question 14, adopted for the work). Ring 0 port access is not trapped by VMM's I/O handlers.

**At `Device_Init`: the PCI BIOS asked once.** INT 1Ah with AX=`B101h`, made in the System VM's V86 mode by nested execution: `Save_Client_State`, `Begin_Nest_V86_Exec`, the client registers set, `Exec_Int`, the results read, `End_Nest_Exec`, `Restore_Client_State` (WINUSB makes its INT 2Fh calls the same way, `platvxd.c` 595-618). Its results (section 12, confirmed): carry clear and AH 0 when present, EDX the signature `PCI `, AL the mechanisms (bit 0 #1, bit 1 #2), BX the interface version, CL the last bus. The host starts no USB when the BIOS says no PCI or mechanism #1 is absent, and bounds the core's scan by the smaller of `RdcUsbMaxPciBus` and CL. Whether every PCI BIOS of the period accepts the call in V86 mode from a VxD's nested execution is to be verified; when the call fails, the probe of mechanism #1 the Windows 95 host makes decides.

### 5.7 The log

Port `E9h` (QEMU's `isa-debugcon`; real hardware ignores the port). A release build's log is record 0003's question 5, shared.

### 5.8 `OsGetConfig`, `OsNotifyChange`

Section 9; `OsNotifyChange` counted.

### 5.9 The exit: a shutdown protocol

The first draft's exit (cancel the time-out, call `UsbShutdown`) is not safe, for five reasons a code review found, each answered here.

1. **A partly started controller.** The Windows 95 host sets its "USB started" flag only after `UsbInit` returns, so an exit while the worker is parked inside `UsbInit` skips `UsbShutdown` and leaves a controller that may already be running. Here the host records **Starting** before it calls `UsbInit` (section 4.1), and the exit treats a start in progress as a running one.
2. **A parked worker holding a command.** The worker may be parked in a wait inside an xHCI command (up to 2,000 ms) or inside the start. `UsbShutdown` (`usbdisc.c` 186-211) first detaches every device, which issues commands, and only then stops the controllers; running it on the exit's stack beside a parked command would enter the core twice.
3. **Interrupt sources.** A controller with interrupts on can raise its line during and after the stop.
4. **Completions still owed.** A command or transfer the controller has accepted completes only through the poll.
5. **A controller that will not halt.** `XhciStop` (842-855) clears Run/Stop and waits 50 ms for HCHalted but ignores the result; the controller is then marked not running whatever it did. A change under way in rdc-usb-core makes a controller that will not halt keep its DMA memory; this host must not let Windows exit believing it stopped.

**The protocol, proposed:**

1. **Close admission.** State Stopping: the time-out is cancelled, no new worker pass starts, the class cores' upcalls deliver nothing more (no forced keys after this point).
2. **Mask the lines.** If interrupts are on, each virtualized IRQ is masked (`VPICD_Physically_Mask`); from here the exit polls.
3. **Bring the worker to rest.** If the worker is parked (in a command or in the start), the exit resumes it inline: it runs the deferred run and resumes the worker, as the global event would, until the worker is idle between passes or ended, for at most the core's command time-out plus a margin (2,500 ms); a wait off the work stack is served inline (`rdcuos.c`, `wait_until`). The completions owed are serviced by those deferred runs.
4. **Stop.** If the worker came to rest: `UsbShutdown`, which detaches the devices and stops the controllers. If it did not: the core is not entered again; the controllers are left as they are and marked **Stop failed**, since stopping without detaching is not an entry the interim seam has (section 14, item 2; question 18).
5. **Check the halt.** After the stop the host reads each controller's `USBSTS` through its mapping (a read, not controller logic) and logs whether HCHalted is set. A controller not halted, or one left in step 4, is **Stop failed**. What the host does then is decided (question 10; roadmap question 92, "Safe stop first, hand-back later (Recommended)"): it clears Bus Master Enable in that function's PCI command register as the last resort, so that the controller cannot write the pool's pages after VMM gives them back, and logs it; no hand-back to the BIOS is made before it has its own design, once rdc-usb-core carries WINUSB's hand-back.
6. **Give the lines back** (`VPICD_Force_Default_Behavior`, if section 12 confirms it) and log the figures, as the Windows 95 host does.

The core's own teardown (rdc-usb-core record 0006, open choice 8) will replace steps 3 and 4 when the host contract arrives.

### 5.10 The Windows 3.0 clock

**Status:** proposed; option (a) of question 19 chosen by the maintainers (roadmap question 114). Required by question 93 ("the 3.0 clock gets its own design").

**What Windows 3.0's VMM lacks, and what it has.** The Windows 3.0 DDK is now held and its include files read (roadmap question 117, carried out; the kit and the files with their SHA-256 in "What it was written from"; cited below as the 3.0 kit). Its disks carry no reference text: they give each service's name and number, not its resolution or its calling rules. For those this section reads the Windows 3.1 DDK (`win31-ddk.iso`, 483,975,168 bytes, SHA-256 `1d8ee1917880c6ea5ea7f77e8075dfa864fe0872abb0d0cde45b0e9d00e5e523`): `WIN31\DDK\386\INCLUDE\VMM.INC` (SHA-256 `37a636e5a3591cd7e29359a3606bf752236eea2eb930928d1fdafc6bc1c4d23b`), `WIN31\DDK\386\INCLUDE\VTD.INC` (`aa6f4ee931cdcd113c47d17ed3cf4f4ad218f0832d016a05d85baf477f6c1f4b`) and `WIN31\DDK\DOCUMENT\VDAG31.TXT`, the Virtual Device Adaptation Guide (`30832a50ec446a86d60f9f1918611c284cceac1f2512fe855affd9563ac5fb62`).

- **Lacking: `VTD_Get_Real_Time`.** In the 3.1 kit's `VTD.INC` it is the last of VTD's eight services, after `VTD_Get_Version`, `VTD_Update_System_Clock`, `VTD_Get_Interrupt_Period`, `VTD_Begin_Min_Int_Period`, `VTD_End_Min_Int_Period`, `VTD_Disable_Trapping` and `VTD_Enable_Trapping`, as a service added in 3.1 would be. **The 3.0 kit confirms it:** its `VTD.INC` lists exactly the other seven, in the same order and so at the same numbers (`VTD_Get_Version` 0, `VTD_Update_System_Clock` 1, `VTD_Get_Interrupt_Period` 2, `VTD_Begin_Min_Int_Period` 3, `VTD_End_Min_Int_Period` 4, `VTD_Disable_Trapping` 5, `VTD_Enable_Trapping` 6), and no `VTD_Get_Real_Time`; nor does the kit's debug `WIN386.SYM` name one among its VTD symbols (section 12, item 15).
- **Present: `Get_System_Time`.** In the 3.1 kit's `VMM.INC` it is VMM service 3Fh (the kit's own count, which its `.errnz` at `Test_DBCS_Lead_Byte`, 0D1h, checks), among the time-out and system timer services, above the line "END OF 3.00 SERVICE TABLE MUST NOT SHUFFLE SERVICES BEFORE THIS POINT FOR COMPATIBILITY": the kit places it in the 3.00 table at that number. **The 3.0 kit confirms it:** its `VMM.INC` has `Get_System_Time` at 3Fh, under the same heading of time-out and system timer services; its VMM table has 209 services, 00h to 0D0h (its own `.errnz` checks `Debug_Test_Cur_VM` at 0CCh), and they are, name for name and number for number, the first 209 of the 3.1 kit's. The 3.0 kit gives no resolution and no calling rule for it. What its sample VxDs show, as use and not as documentation: `PAGESWAP.ASM` calls `Get_System_Time` from `PageSwap_In`, declared `Async_Service` (which the kit's `VMM.INC` describes as callable under interrupt); `VCD.ASM`'s hardware interrupt and EOI handlers call `Get_Last_Updated_System_Time` instead. `VDAG31.TXT` documents it for 3.1: the time in milliseconds since Windows started, "accurate to 1 millisecond", "an asynchronous service"; it "must call the timer device to update the clock", that is, it reads the timer between ticks; it wraps after 49.7 days. `Get_Last_Updated_System_Time` (0CFh, also in the 3.00 part) is "accurate to approximately 50 milliseconds" and is not used. Whether Windows 3.0's `Get_System_Time` is also accurate to a millisecond, that is whether 3.0's VTD reads the timer between ticks, neither kit says: **to be verified** by the check below and R12 (the 3.0 kit read, it has no text on it).
- **The rate.** `Get_System_Time` and `VTD_Get_Real_Time` both come from the timer chip's 1,193,182 Hz oscillator through VTD, so a millisecond of the one is a millisecond of the other; what VTD may lose is a tick held off longer than its period with interrupts off, which makes the count slow, never fast.

**What the host needs from a clock.** From the Windows 95 host's code the executor shares (`src/vxd/rdcuvxd.c`, `rdcu_ms`, `rdcu_udelay`, `rdcu_budget_spent`; `src/vxd/rdcuos.c`, `wait_until`) and the core's calls (rdc-usb-core at the commit section 1 names):

1. **`OsTimeMs`**, monotonic, stepping by at most a millisecond: the core's sleeps (`OsSleepMs(1)`, `OsSleepMs(2)` and longer, in `usbxfer.c`, `usbenum.c` and `hcxhci.c`) end when it passes their deadline, and its time-outs (`WaitOp`; the port reset's 500 and 200 ms in `hcxhci.c` 939-957; the hub's 500 ms in `usbhub.c` 254-267) are measured on it. A clock that steps by a tick would end a 2 ms sleep at once.
2. **`OsStallUs`**, never shorter than asked. The interim xHCI core calls it in one place, `WaitOp`'s `OsStallUs(200)` (`hcxhci.c` 236), outside its lock (whose regions are 388-405); the UHCI, OHCI and EHCI cores, for later images, with 10 to 100 microseconds.
3. **A fine count** for the executor: the global event's 2 ms budget, the 50 microsecond step of a wait between deferred runs, and the figures logged (the longest run, the longest event gap). On Windows 95 and 3.1 it is `VTD_Get_Real_Time`'s count.
4. **Only asynchronous services** from where it is read (section 5's opening): `Get_System_Time` is one on 3.1; on 3.0 the kit documents no calling rule, and its one sample that calls it from an `Async_Service` (`PAGESWAP.ASM`) is a hint, so it stays to be verified with the rest of it.

**The options.**

- **(a) The millisecond count alone.** On VMM 3.00, `Get_System_Time` is both `OsTimeMs` and the fine count, at one count a millisecond. A stall waits for the count to advance by whole milliseconds, rounded up; the wait's step is "until the count changes"; the budget is two counts. Nothing is calibrated, and only one service is used, one the 3.1 kit places in the 3.00 table. Each stall takes 1 to 2 ms. It rests on `Get_System_Time` stepping by a millisecond on 3.0, which a check at start reads on each machine.
- **(b) (a), with a delay loop calibrated against it at start** (port `80h` reads a millisecond, the fastest of several windows taken so that a window an interrupt lengthened does not make the loop short) for `OsStallUs` and the wait's step. Finer stalls; but the calibration's error is the machine's (bus speed, System Management Mode, an emulator's port exits), and a loop shorter than it should be makes a stall short, the one error a stall must not have.
- **(c) (a), with the processor's time stamp counter** where `CPUID` reports one, calibrated against `Get_System_Time` (WINUSB's way, `platvxd.c` 112-127 and 579-592), and (a) or (b) without it. The finest; but two paths on 3.0 chosen by processor, and a counter whose rate changes with power management on some later processors.
- **(d) (a), with the timer chip's channel 0 read for short intervals:** the counter's difference across a piece shorter than half the smallest reload, with interrupts off for each piece. No calibration; but it reads a counter VTD owns, whose mode (mode 2 counts down by one, mode 3 by two, twice a period) and reload are VTD's and may change, while `VTD_Get_Interrupt_Period` gives the period only in milliseconds.
- **Not considered further:** programming channel 2 of the timer or the clock chip's periodic interrupt, hardware other software uses (the speaker, programs, the BIOS); and the withdrawn wrap count of section 5.2.

**If `Get_System_Time` on 3.0 steps by more than a millisecond** (question 20): (i) USB is not started on that machine, logged; (ii) the host asks VTD for a 1 ms period with `VTD_Begin_Min_Int_Period` while USB runs (3.0 has that service, VTD's number 3 in the 3.0 kit), at the cost `VDAG31.TXT` states ("on some machines a timer interrupt of 1 millisecond will degrade total machine throughput by 10% and disk I/O by up to 50%"); (iii) the count is interpolated between ticks by (b) or (c).

**Recommended, adopted for the work, open to the maintainers: (a) on VMM 3.00 only, Windows 3.1x keeping `VTD_Get_Real_Time` (question 21); where the check fails, (i), with (ii) considered only after a reading shows a 3.0 machine that needs it.** Why: (a) needs one service and no calibration; it measures with the same timer as the 3.1 path, so its rate is Windows' own; each of its errors (a stall rounded up, a tick lost while interrupts were off) lengthens a wait and never shortens one; and its cost falls on the start and on error paths, not on transfers: `WaitOp` polls every 1 to 2 ms instead of every 200 microseconds, about 10 ms more for each healthy controller's start (five `WaitOp` in `XhciStart`). (b) or (c) stays open for a later core whose stalls make (a) too slow (task 23.5).

**The design, as adopted for the work.**

1. **The choice,** at `Device_Init`: `Get_VMM_Version` below `030Ah` takes the 3.0 clock; otherwise `VTD_Get_Real_Time`. Logged.
2. **The clock check,** on VMM 3.00, at `Device_Init` before the pool and before any controller is touched, with interrupts on: `Get_System_Time` read in a loop until it has advanced 100 counts or a bound on the number of reads passes; the distinct values seen and the largest step logged. It passes when at least 95 of the 100 values were seen and no step exceeded 2. Otherwise the host is **Gated out** (section 4.1), logged with the step it saw. WINUSB spins on `Get_System_Time` at `Device_Init` (`platvxd.c` 579-592 and 1594-1604), a hint that the count advances there; the 3.0 kit's `VMM.INC` describes `Sys_Critical_Init` as the phase for work needed before interrupts are enabled and allows the System VM's `Exec_Int` at `Device_Init`, a second hint, not a statement on the clock; that it does on 3.0 is to be verified (section 12, item 18), and if it does not, the check moves to `Init_Complete`, before the readiness gate. The 3.0 kit has `VTD_Get_Version` and `VTD_Get_Interrupt_Period` (VTD's 0 and 2), so the range of periods and the current one are logged beside it.
3. **`OsTimeMs`:** `Get_System_Time` behind the guard `rdcu_ms` already has: a count that goes back is taken as no time passed; differences are unsigned, so the wrap after 49.7 days passes as on Windows 95.
4. **The fine count:** the same count, at a rate of one a millisecond. The executor takes the rate and the wait's step from the host instead of the constants it has now (1,193 counts a millisecond; 50 microseconds): the one change this clock makes to the shared code (section 6), and `RDCUHCD.VXD`'s behaviour stays as it is.
5. **`OsStallUs(Us)`** with interrupts on: waits until the count has advanced by `Us` in milliseconds rounded up, plus one, so that a stall is never short: 1 to 2 ms for anything up to 1,000 microseconds.
6. **The wait's step** (`wait_until`'s 50 microsecond stall): until the count changes, at most a millisecond, then the deferred run; the deferred run already runs at most once a millisecond (section 5.3).
7. **The budget:** spent when the count has advanced by 2 since the event began, between 1 and 2 ms of real time; the run and gap figures are logged in milliseconds on 3.0, and the log says so.
8. **With interrupts off** (the lock held, or a caller that turned them off), the count may not cross a tick, so a stall or wait cannot rest on it: it is served by a bounded loop of port `80h` reads, one per microsecond asked (WINUSB's fall-back, `platvxd.c` 126-127), counted and logged once. Such a stall may be short on a fast bus or in an emulator: a stated limit. No core built calls `OsStallUs` with the lock held (point 2 above), and the count shows if one does; a wait with the lock held is already a counted breach (`wait_until`).
9. **At `System_Exit`** the exit's inline waits (section 5.9, step 3) run with interrupts on and use the count as above.
10. **The time-out's rate** (section 5.2) is a separate matter: this clock asks VTD for no period of its own.

**How it is read: R12** (section 11).

**What it does not settle.** The rate of the time-out on 3.0 (section 12, item 5); `Get_System_Time`'s resolution and calling rules on 3.0, on which the 3.0 kit read for question 22 has no text (its service numbers and VTD's services it settles); a real 3.0 machine (every reading above is an emulator's, whose timer is emulated).

## 6. What is shared with the Windows 95 host

Answered (question 87, "Common code + thin hosts"): the allocator, the executor and the seam helpers are shared; the lifecycle, the system services, the settings and the input are each system's own; the Windows 3.x parts live under `src/win3`. By part of `src/vxd` today:

| Part | Shared, or each system's own |
|---|---|
| The pool's heap and DMA pages (`rdcuos.c`, `OsAlloc` to `OsDmaFree`) | Shared: the allocator |
| The work stack and its switch (`rdcuswt.asm`), the worker's states, parking and resume (`rdcuvxd.c`), the seam's waits and events (`rdcuos.c`) | Shared: the executor, its budget and wait step measured at the rate the host's clock gives (section 5.10) |
| The lock, port I/O, mechanism #1, the log, the settings table's lookup, the HID usage to scan code table (`src/nt/ntkeys.c`'s), `rdcuhost.h` | Shared: the seam helpers |
| The DDB, the control entry, the states of section 4.1, the exit of section 5.9 | Each system's own: the lifecycle (`src/win3` for 3.x; the Windows 95 host keeps its own) |
| The VMM, VTD, VPICD and VKD wrappers; the clock; the pool's taking; the mapping ahead; the PCI BIOS call | Each system's own: the services |
| `SYSTEM.INI` (3.x) and the registry (95) | Each system's own: the settings |
| VKD and the mouse (3.x) | Each system's own: the input |

**What the split asks of the build.** Two service lists, `scripts/imports/rdcuhcd.vxd-x86.allow` as now and `rdcuhcd.386-x86.allow`; the 3.x service numbers generated from the Windows 3.1 DDK's tables with an evidenced Windows 3.0 subset beside them (question 3), so that a Windows 95 service named in a 3.x file does not assemble. **The pin check:** `scripts/build-vxd.ps1` compares only `src/include`, `src/common` and `src/uhci` against `core.commit` (its line 52); a host that builds `src/xhci-interim` must compare that folder too, and the class cores' folders against a `class.commit`, or a build at a moved checkout passes unnoticed. The shared files' Windows 95 behaviour is unchanged by the split: `RDCUHCD.VXD` keeps its 16 services and is read again on Windows 95 after it.

## 7. The startup gate: the controllers it leaves alone, and rdc-usb-dos's driver

The gate is the first thing `Device_Init` does, before any image takes hardware: before any write to configuration space or a controller, before the pool. If it finds another USB driver, the host goes to **Gated out** (section 4.1) and touches nothing; it does not take some controllers and leave others.

- **rdc-usb-dos's driver** (question 9, adopted for the work: at startup, before hardware). Its DOS driver answers INT 2Fh at a multiplex id it finds at run time in `C0h` to `FFh`, with the RDC signature (rdc-usb-dos record 0001, question 8, adopted there for the work); its enhanced mode driver `RDCUENH.386` is loaded by that DOS driver at Windows' start through INT 2Fh AX=`1605h`. The gate scans `C0h` to `FFh` by nested execution of INT 2Fh in the System VM (as section 5.6) for that signature. It does not look for `RDCUENH.386` by name: `Get_DDB` is a Windows 95 addition and is not on Windows 3.x (section 12, confirmed). A loaded `RDCUENH.386` implies its DOS driver, which the scan finds. Whether the scan is safe at `Device_Init` is to be verified.
- **WINUSB.** Its DOS driver answers INT 2Fh AH=`D4h` with BX=`3357h` (rdc-usb-dos record 0001, section 5). Found the same way; the host is Gated out while it is present.
- **The other way round.** rdc-usb-dos's installer and enhanced mode driver find this host by its id (section 4.2) with INT 2Fh AX=`1684h`; that is rdc-usb-dos's to adopt.
- **A controller type not built in.** As on Windows 95: the host answers `RdcUsbDisableControllers` with the bits of every type it does not build (UHCI, OHCI and EHCI in the first image: value 7).
- **The BIOS.** The core takes an xHCI from the BIOS by its legacy support capability; nothing is given back at exit until the hand-back has its own design (question 10, answered).

The gate is the order of work's first host step (section 15): no image that writes to a controller is read before it.

## 8. The class cores, and how keyboard, mouse and storage reach Windows

### 8.1 How the class cores attach

As on the NT host (record 0006): rdc-usb-class-drivers' cores built into the host's image, pinned by a `class.commit`, registered in rdc-usb-core's class table; the host implements their upcalls (`OsKbdInput`, `OsMouseInput` of `usbinput.h`; the storage core's `OsScsiMediaChange` and request interface of `usbscsi.h`). No shim, no WDM layer, no separate class driver binary on Windows 3.x. The upcalls are made inside the global event; they queue, and delivery runs at the end of the event, only after the readiness gate (section 4.1) and before Stopping.

**The first images serve the keyboard only, so they do not meet Phase 23's exit** (a keyboard, a mouse and a stick); the mouse and storage are later steps (sections 8.2, 8.3).

### 8.2 Keyboard and mouse

**Keyboard: VKD.** `VKD_Force_Keys` gives scan codes of set 1 to the VM with the keyboard focus, as if typed; `VKD_Get_Kbd_Owner` names that VM. WINUSB delivers its keys so on Windows 3.x (`platvxd.c`, `plat_key` and `vxd_event`). The HID core's usages are turned into set 1 by the NT host's table, shared as a seam helper (section 6). Keys are held until the readiness gate and while VKD reports the focus VM being created or not executable, as WINUSB holds them. The lock lights follow the owner VM's BIOS shift state; whether VKD keeps that byte current in each VM, whether forced keys pass VKD's hot keys, and whether `VKD_Force_Keys` may be called from a global event on 3.0 and 3.1 are to be verified.

**Mouse: answered** (question 7; roadmap question 91, "Own .DRV, D3h only a test (Recommended)"): a Windows mouse driver of this project, designed separately; `D3h` a bounded experiment; chaining the user's existing mouse driver studied as an option. What is known:

- A **replacement Windows mouse driver** (a 16-bit `.DRV` in place of `MOUSE.DRV`, as WINUSB's `WINMOUSE.DRV`) is the route Windows 3.x documents for a pointing device. It needs its own design: how the VxD hands it motion (its entry, section 4.2, and an event in the System VM), and its **System VM delivery contract**: motion accumulated in the global event, delivered only by `Call_Priority_VM_Event` to the System VM, with interrupts enabled and the VM able to run, into the driver's callback by nested execution (`Begin_Nest_Exec`, `Simulate_Far_Call`, `Resume_Exec`, `End_Nest_Exec`), never from the time-out, the interrupt handler or another VM; at most one delivery outstanding; coalesced, not queued without bound. A replacement `.DRV` does not by itself give a wheel: Windows 3.x has no wheel message, and WINUSB gives its wheel through a separate program (`WINWHEEL.EXE`). And it replaces the user's mouse driver, so the PS/2 or serial mouse needs either its own code (WINUSB's VxD has `ps2.c`) or **chaining**: the `.DRV` loading the original mouse driver and passing its events through, a separate option to be designed and read.
- **PS/2 packets through the keyboard controller's command `D3h`** to Windows' own mouse driver change no file of Windows, but in enhanced mode VKD and the mouse's virtualized interrupt stand between; it stays a **bounded experiment**: a fixed set of readings (each release, with and without a PS/2 mouse, a stretch of motion and clicks), adopted only if all pass, dropped otherwise.
- **VMD.** Whether Windows 3.1's VMD has any service that puts pointer motion into Windows is to be investigated in the 3.1 kit.

The record had recommended `D3h` first if its readings passed, else a `.DRV`; a code review recommended a separately designed `.DRV`, `D3h` only as a bounded experiment and the VMD options investigated; the maintainers chose the latter (question 91). The VMD options are still to be investigated in the 3.1 kit.

### 8.3 Storage: the companion

**Answered** (question 90, "Yes, as you suggest"): the real-mode companion's source and its record are rdc-usb-dos's; this repository bundles its binary, built at a pinned rdc-usb-dos commit, for Windows 3.x. Storage is not in the first images (question 8, adopted for the work).

**Why a companion.** A drive letter on Windows 3.x is DOS's, and a USB disk this host serves only while Windows runs has none unless something resident in DOS holds one. Letters are not all fixed at boot: a network redirector, `SUBST` or `ASSIGN` can map one later, so the companion's record says which letters it takes and how it avoids those; and Windows for Workgroups 3.11's 32-bit file access goes through its own file system layer, which adds requirements the companion's record states (which calls reach a block device, and whether its drives must be kept from 32-bit file access). Windows 3.0 has no BlockDev (WINUSB, `platvxd.c` 1014).

**How it relates to rdc-usb-dos's own drivers.** The companion holds letters and forwards each request to this host through the host's entry (section 4.2) while Windows runs; it drives no controller itself. rdc-usb-dos's enhanced mode driver (`RDCUENH.386`) and its full DOS driver are not on such a machine (not installed together, decided; the gate of section 7 refuses to start beside them, and must tell the companion from the full DOS driver by its signature). Whether the companion is a build of rdc-usb-dos's DOS driver with its controllers left out or a separate program is that record's.

**What the companion's record must cover** (and this host's side of it, a section here when it is written): DOS reentrancy (a request arrives in V86 mode in any VM, possibly with DOS busy; the host must not call DOS from it); serialization (one request at a time per drive, the calling VM blocked until the worker completes it, never the global event); media change (the storage core's `OsScsiMediaChange`, answered to DOS as changed media); caching (SMARTDRV and Windows for Workgroups' cache holding data for a drive that goes away); removal (a stick pulled with writes cached); and exit with media mounted (after `System_Exit` the host is gone: the companion answers "not ready" in DOS, and data still cached is lost unless flushed before the exit).

## 9. The settings

Read once, at `Device_Init`, with `Get_Profile_Decimal_Int` or `Get_Profile_String` (initialization only; ESI names the section, 0 meaning `[386Enh]`; section 12, confirmed), into the table `rdcuos.c` keeps.

| Value | Default | This host |
|---|---|---|
| `RdcUsbDebugLevel` | `2` | As the Windows 95 host |
| `RdcUsbMaxPciBus` | `255` | Bounded by the PCI BIOS's last bus (section 5.6) |
| `RdcUsbDisableControllers` | `0` | UHCI, OHCI and EHCI always left alone besides what the value says |
| `RdcUsbVendorConfig` | `1` | As the Windows 95 host |
| `RdcUsbUsb3Hubs` | `1` | As the Windows 95 host |
| `RdcUsbUseInterrupts` | `0` | Answered 0 in the first image; then as section 5.4 decides, the same for every controller |

The names are the other hosts'; no new name. **The section:** `[RdcUsb386]` (question 11, adopted for the work; a draft name), apart from rdc-usb-dos's `[RdcUsb]`, so a value one driver left behind is never read by the other. Every value is written by the installation (section 10.3) and documented in a draft `docs/using/settings-win3.md`.

## 10. Folder, toolchain, service list, installer

### 10.1 Folder and toolchain

Adopted for the work, following question 87 (question 3): the Windows 3.x host and the Win16 parts under `src/win3`, built from their own files and the shared VxD files of section 6 (which stay in `src/vxd`, or a folder of their own if the split shows that cleaner); Open Watcom 2 and NASM for the VxD, linked as `format windows vxd` (static) and fixed up by `fixvxd.py`, as WINUSB links its `.386`; Open Watcom 2's 16-bit compiler for the Win16 parts; the Windows 3.1 service numbers generated from its kit at build, with the Windows 3.0 subset held to evidence (the 3.0 kit's include files, section 10.2) beside them. The layout tables of `README.md` and `AGENTS.md` and roadmap question 28 follow once agreed.

**New assembly** under this record: the 3.x DDB and control entry, the wrappers of `_MapPhysToLinear`, VPICD, VKD, the profile reads, the client-state and nested-execution services and the interrupt handler's thunk, each from WINUSB's `vxdent.asm` by the arrival method where it has the wrapper, written new where it has not.

### 10.2 The service list

`scripts/imports/rdcuhcd.386-x86.allow`, drafted from the first image; each row to carry whether Windows 3.0 has it, from the 3.0 DDK, and its number from the 3.1 DDK. **Read in the 3.0 kit:** every service the table names except `VTD_Get_Real_Time` is in its include files, at the same number as in the 3.1 kit; its VMM, VTD, VPICD and VKD tables are the leading part of the 3.1 kit's, name for name (VMM 00h to 0D0h; VTD 0 to 6; VPICD 0 to 11h; VKD 0 to 0Eh, the whole of 3.1's). The VMM numbers: `Get_VMM_Version` 00h, `Schedule_Global_Event` 0Eh, `Cancel_Global_Event` 12h, `Call_Priority_VM_Event` 14h, `Set_Global_Time_Out` 3Ch, `Cancel_Time_Out` 3Eh, `Get_System_Time` 3Fh, `Simulate_Far_Call` 48h, `_PageAllocate` 53h, `_MapPhysToLinear` 6Ch, `Begin_Nest_V86_Exec` 82h, `Begin_Nest_Exec` 83h, `Exec_Int` 84h, `Resume_Exec` 85h, `End_Nest_Exec` 86h, `Save_Client_State` 8Dh, `Restore_Client_State` 8Eh, `Get_Profile_Decimal_Int` 0ABh, `Get_Profile_String` 0B3h; VPICD's `VPICD_Virtualize_IRQ` 1, `VPICD_Phys_EOI` 4, `VPICD_Physically_Mask` 8, `VPICD_Physically_Unmask` 9, `VPICD_Force_Default_Behavior` 11h; VKD's `VKD_Force_Keys` 7, `VKD_Get_Kbd_Owner` 8.

| Device | Services | Step |
|---|---|---|
| VMM | `Get_VMM_Version`, `Schedule_Global_Event`, `Cancel_Global_Event`, `Set_Global_Time_Out`, `Cancel_Time_Out`, `_PageAllocate`, `_MapPhysToLinear`, `Get_Profile_Decimal_Int` or `Get_Profile_String` | First image |
| VMM, nested execution | `Save_Client_State`, `Restore_Client_State`, `Begin_Nest_V86_Exec`, `Exec_Int`, `End_Nest_Exec` | First image (the PCI BIOS, the gate) |
| VMM, the 3.0 clock | `Get_System_Time` (service 3Fh in the 3.0 kit's `VMM.INC`, and in the 3.00 table by the 3.1 kit's), called on VMM 3.00 only | The first image that runs USB on 3.0 (section 5.10) |
| VTD | `VTD_Get_Real_Time` (3.1 and later; the 3.1 kit; not in the 3.0 kit); `VTD_Begin_Min_Int_Period`, `VTD_End_Min_Int_Period` if section 5.2 needs them; `VTD_Get_Version` and `VTD_Get_Interrupt_Period`, logged on 3.0 (both in the 3.0 kit, section 5.10) | First image |
| VPICD | `VPICD_Virtualize_IRQ`, `VPICD_Phys_EOI`, `VPICD_Physically_Mask`, `VPICD_Physically_Unmask`, `VPICD_Force_Default_Behavior` | Interrupts |
| VKD | `VKD_Force_Keys`, `VKD_Get_Kbd_Owner` | Keyboard |
| VMM, the mouse | `Call_Priority_VM_Event`, `Begin_Nest_Exec`, `Simulate_Far_Call`, `Resume_Exec`, `End_Nest_Exec` | Mouse, `.DRV` route only |

No CONFIGMG and no registry service.

### 10.3 The installer (task 23.8)

Adopted for the work (question 12): for the first images the guest scripts write the `device=rdcuhcd.386` line under `[386Enh]` and the `[RdcUsb386]` section, and `docs/using/` documents them; for a release, a 16-bit Windows program under `src/win3` making the same changes through Windows' profile calls (`WritePrivateProfileString`), with a script installer beside it. It refuses where rdc-usb-dos's driver or WINUSB is installed (rdc-usb-dos's question 5), and copies the storage companion's pinned binary once there is one (question 90). It neither looks for nor names WINWDM.

## 11. Tests

Every reading is an emulator reading and is called that; a single reading is called single (`AGENTS.md`). Guest scripts in `tests/guests/rdcu-win3`; the test record `docs/testing/rdcuhcd-win3-first-image.md`. QEMU, `-machine pc`, MS-DOS 6.22 under Windows, port `E9h` on `isa-debugcon`; the existing QEMU guests of Windows 3.0, 3.1 and Windows for Workgroups 3.11; a Windows 3.11 guest to be made from the held floppies. Controllers `qemu-xhci` and `nec-usb-xhci`; devices `usb-kbd`, `usb-mouse`, `usb-storage`, `usb-hub`.

| Reading | What is read |
|---|---|
| R1. Build | `build.ps1` passes: the arrival check, both service lists, the settings check, both images; the pin check covering `src/xhci-interim`; `RDCUHCD.VXD` with the same 16 services |
| R2. Gate | With rdc-usb-dos's DOS driver loaded, and with WINUSB's: Gated out logged, no configuration write and no controller register write (QEMU's trace of the xHCI's registers empty); without them: Prepared |
| R3. Load | On Windows 3.1: the log shows the states, the settings, the PCI BIOS's answer, the pool's ladder, each window mapped and checked; Program Manager reached |
| R4. Enumeration | A keyboard and a stick on each xHCI model's root ports, behind a hub, plugged and unplugged while Windows runs |
| R5. Keyboard | Types in Notepad and in a DOS session; lights follow; Alt+Tab, Ctrl+Esc; the PS/2 keyboard still types; no key before the readiness gate |
| R6. Exit | A clean exit (Stopped, HCHalted read set); an exit while a device enumerates (the worker parked in a command); an exit during the start (Starting); `WIN` started again loads it again; what a USB keyboard does at the DOS prompt afterwards |
| R7. Releases | R2 to R6 on Windows 3.11 and Windows for Workgroups 3.11, and on Windows 3.0 with its own clock (section 5.10), after R12 |
| R8. Memory | The pool's ladder and figures with a keyboard, a mouse, a stick and a hub at once; guests with 8 MB, 32 MB and 64 MB, the pool's physical address logged (above 16 MB where Windows places it there). A guest reading cannot show how much RAM Windows manages on a given real machine; that is logged, not inferred |
| R9. Interrupts | With interrupts on: two xHCI on one IRQ and on two; simultaneous sources (port change and transfer events at once); repeated interrupts over minutes; a virtualization that fails (an IRQ taken first by another VxD), giving global polling; an exit with an interrupt pending; the line shared with a device whose handler does not chain; the event gap and a key's latency against polling |
| R10. Mouse | The `D3h` experiment's fixed readings; the `.DRV` route once designed |
| R11. Stop failure | A controller that does not halt cannot be made in QEMU without changing it; the Stop failed path is read by a test build that treats HCHalted as not set, showing the log and the Bus Master Enable write |
| R12. The 3.0 clock | On Windows 3.1, a test build that takes the 3.0 clock on VMM 3.10 logs `Get_System_Time` beside `VTD_Get_Real_Time` once a second for ten minutes: the drift between them, and the check's figures (values seen, largest step). On Windows 3.0: the check's figures, and the host's millisecond count logged once a second on port `E9h` against the host machine's clock (the harness stamping each line as it reads QEMU's debug console); each stall's length against its request, read by the test build from the time stamp counter on the Pentium-class guest; guests with `-cpu 486` (no time stamp counter) and a Pentium-class processor; a guest whose check fails, if one can be made, showing Gated out and no controller touched. Emulator readings; a real Windows 3.0 machine is still owed |

## 12. To be verified

State after the reading of the Windows 3.0 DDK reported with the findings, and after the 3.0 kit held since was read (its include files; "What it was written from"); "open" items are to be confirmed from the Windows 3.1 DDK, the PCI BIOS specification or a guest before the code that rests on them.

1. Windows 3.0 loads a DDB stamped `030Ah`. **Confirmed for 3.0**, an emulator reading (the loader test of section 3; VMM 3.00 appears not to check the field); Windows 3.1 refuses `0400h` and loads `030Ah` and `0300h`. The 3.0 kit's `VMM.INC` stamps 300h and calls the field reserved to VMM; it says nothing of a check (section 4.2).
2. Finding a VxD by name (`Get_DDB`) is a Windows 95 addition. **Confirmed.**
3. `_PageAllocate` with `PageUseAlign`, `PageContig` and `PageFixed` returns a fixed contiguous run and its physical address, is initialization-only, and takes the highest page as exclusive. **Confirmed for 3.0** (3.0 DDK, section 19.5); **open for 3.1**.
4. `VTD_Get_Real_Time` on Windows 3.0. **Refuted** (3.0 DDK, chapter 39; and the 3.0 kit's `VTD.INC`, seven services without it); the 3.0 clock is designed in section 5.10. On 3.1: **confirmed** (3.1 DDK, `VTD.INC` and `VDAG31.TXT`).
5. VTD's default interrupt period in enhanced mode, and whether `VTD_Begin_Min_Int_Period` is needed. **Open.**
6. `Schedule_Global_Event` may be called asynchronously (from a time-out or an interrupt) on 3.0 and 3.1. **Confirmed.**
7. VPICD's sharing option on 3.0. **Confirmed** (3.0 DDK, sections 37.2 and 37.3; the 3.0 kit's `VPICD.INC` defines `VPICD_Opt_Can_Share`). How VPICD treats a level-triggered shared PCI line with a non-chaining sharer, and `VPICD_Force_Default_Behavior` to give a line back: **open**; the service itself is in the 3.0 kit (VPICD's 11h).
8. `_MapPhysToLinear`: initialization-only or not, its failure value, mapping above the top of memory on 3.0, any undo. **Open.** The 3.0 kit has it (VMM 6Ch) and does not place it among the services it assembles as initialization code (`VMM_ICODE`, where the profile services are); that does not settle it, since the include marks whole services and not a service's options (`_PageAllocate`'s initialization-only flags are not marked either).
9. The PCI BIOS `B101h` results: carry clear, AH 0, EDX `PCI `, AL the mechanisms, BX the version, CL the last bus. **Confirmed.** Acceptance of the call in V86 mode from a VxD's nested execution on the BIOSes of the period: **open**.
10. The profile services are initialization-only, ESI selects the section, 0 meaning `[386Enh]`. **Confirmed.**
11. VKD: `VKD_Force_Keys` and `VKD_Get_Kbd_Owner` on 3.0 (both in the 3.0 kit's `VKD.INC`, VKD's 7 and 8: **confirmed**), callable from a global event; forced keys and VKD's hot keys; the BIOS shift state per VM. **Open.**
12. A VMD service that puts pointer motion into Windows on 3.1. **Open.**
13. `D3h` packets reaching Windows' own PS/2 mouse driver in enhanced mode. **Open** (the bounded experiment).
14. WINUSB's claim that its `.386` runs on Windows 3.0. **Open**, a hint only.
15. `Get_System_Time` and VTD's services on Windows 3.0, for section 5.10. `Get_System_Time` in the 3.00 service table at 3Fh: **confirmed** by the 3.1 kit (`VMM.INC`'s 3.00 boundary) and by the 3.0 kit (its `VMM.INC`, 3Fh). VTD's services on 3.0: **confirmed**, the seven other than `VTD_Get_Real_Time`, at the 3.1 numbers 0 to 6 (the 3.0 kit's `VTD.INC`). Its accuracy of a millisecond and its being asynchronous on 3.0: **open**; the 3.0 kit has no text on either, and its samples are hints only (`PAGESWAP.ASM` calls it from an `Async_Service`; `VCD.ASM`'s interrupt handlers use `Get_Last_Updated_System_Time`); the check of section 5.10 and R12 read them.
16. INT 2Fh by nested execution at `Device_Init` (the gate's scan) is safe at that point. **Open.**
17. A stall or wait with interrupts off: no core built for this host calls `OsStallUs` with the lock held (the interim xHCI core's only call, in `WaitOp`, is outside its lock). **Confirmed by reading** at the core commit section 1 names; to be read again for each core added (task 23.5).
18. `Get_System_Time` advances during `Device_Init` on Windows 3.0 (the clock check's place, section 5.10). **Open**; WINUSB's calibration there is a hint, and so is the 3.0 kit's `VMM.INC`, which puts work needed before interrupts are enabled at `Sys_Critical_Init` and allows the System VM's `Exec_Int` at `Device_Init`; neither says the count advances.

## 13. Questions for the maintainers

1. **Windows 3.0.** (a) One image for 3.0 and 3.1x; (b) 3.1x first, 3.0 a later step; (c) 3.1x only, 3.0 listed as not carried. First answered in part: (maintainers: "Test the loader first (Recommended)"), put to them as: "Windows 3.0: whether its loader rejects a VxD stamped for 3.10 is unknown. A cheap test settles it: load a minimal VxD stamped 3.10 (and WINUSB's .386, read-only) on a Windows 3.0 guest. Then decide scope.", the option reading: "Run the 3.0 loader test now; if 3.0 accepts it, one image for both is back on the table; if not, 3.1x first with 3.0 as the next milestone." The test was read (section 3). Answered: (maintainers: "One image for 3.0 and 3.1x (Recommended)"), put to them as: "Windows 3.x host: Windows 3.0's loader accepts our 3.10-stamped VxD (tested). The remaining 3.0 gap is its missing clock service (needs its own timekeeping design). Scope?", the option reading: "Design for both from the start; the 3.0 clock gets its own design; differences chosen at run time from the VMM version." The other option was 3.1x first, 3.0 next. (Roadmap question 93.) That is (a); section 5.2's 3.0 clock is now required and still open.
2. **Sharing with the Windows 95 host.** Answered: (maintainers: "Common code + thin hosts"), put to them as: "Sharing code with the Windows 95 VxD.", the option reading: "Allocator, executor, seam helpers shared; lifecycle, services, settings, input kept per system; Windows 3.x parts under src/win3." Section 6.
3. **Folder and toolchain** (roadmap question 28). Adopted for the work, open to the maintainers, following question 2's answer: Open Watcom 2 and NASM; the Windows 3.x host and the Win16 parts under `src/win3`, using the shared VxD files; the 3.1 ordinals generated from its kit plus an evidenced 3.0 subset. Section 10.1.
4. **The VxD's file and module name.** Adopted for the work, open to the maintainers: (a) `RDCUHCD.386`, module `RDCUHCD`.
5. **The device id.** Answered: (maintainers: "Own id now, e.g. 6D41h"), put to them as: "Device id for the Windows 3.x VxD.", the option reading: "A stable id of its own before anything needs to find the VxD; collision check first." Section 4.2: `6D43h`, after the collision check. The id moved from `6D41h` to `6D43h` because `6D41h` is the platform's; The maintainers decided the RDC VxD id registry: `6D40h` rdc-usb-dos, `6D41h` the platform VxD (rdc-platform-drivers), `6D42h` winhid, `6D43h` this Windows 3.x host.
6. **Interrupts.** Adopted for the work, open to the maintainers: polling first; VPICD next, but not on by default until each controller's interrupt mode, the routing, the acknowledgement and the shutdown are settled (section 5.4, R9).
7. **The mouse.** Answered: (maintainers: "Own .DRV, D3h only a test (Recommended)"), put to them as: "Windows 3.x host, mouse (keyboard comes first either way). How should USB mouse movement reach Windows 3.x?", the option reading: "A separately designed Windows mouse driver of this project; injecting PS/2 packets through the keyboard controller (D3h) kept as a bounded experiment; chaining the user's existing mouse driver studied as an option." The other option was D3h injection first, a .DRV only if that fails. (Roadmap question 91.) The keyboard comes first; the mouse reaches Windows through a Windows mouse driver of this project, designed in a section or record of its own with the System VM delivery contract of section 8.2; `D3h` stays a bounded experiment; chaining the user's existing mouse driver is studied as an option. Section 8.2.
8. **Storage.** Adopted for the work, open to the maintainers: (a) not in the first images; its route answered by question 16.
9. **Not installed together, at Windows' start.** Adopted for the work, open to the maintainers: (b), the VxD checks too, at startup, before it takes any hardware (section 7).
10. **At Windows' exit.** Answered: (maintainers: "Safe stop first, hand-back later (Recommended)"), put to them as: "Windows 3.x host, at Windows exit: stop the controllers (a USB keyboard the BIOS served may be dead at the DOS prompt), or hand each back to the BIOS?", the option reading: "First images stop each controller with a confirmed halt (bus mastering off as last resort); BIOS hand-back only after its own design, once the core carries WINUSB's hand-back." The other option was hand-back from the start. (Roadmap question 92.) The first images stop each controller with a confirmed halt (section 5.9), Bus Master Enable cleared as the last resort for a controller that will not halt, which this answer settles; the hand-back to the BIOS comes only after its own design, once rdc-usb-core carries WINUSB's hand-back.
11. **The settings' section.** Adopted for the work, open to the maintainers: (b) `[RdcUsb386]`.
12. **The installer's form.** Adopted for the work, open to the maintainers: (a).
13. **The pool.** Adopted for the work, open to the maintainers: (a) as an experimental ladder (1 MB, 512 KB, 256 KB) with each step's capacity logged and a clean failure below the last (section 5.5).
14. **PCI mechanism #2.** Adopted for the work, open to the maintainers: (a) mechanism #1 only, the PCI BIOS asked once.
15. **The other lines that name WINWDM for Windows 3.x.** Adopted for the work, open to the maintainers: (a), rewritten under question 82 with each maintainers' quote kept. Done in this repository: Phase 23 and the goal section's line; `AGENTS.md` and `README.md`, each with a line beside the maintainers' line, which stands as written; `docs/architecture.md`, `docs/build-and-test.md`, `docs/testing/test-plan.md`, `docs/media-and-kits.md`, `docs/legal-provenance.md`, `docs/gap-analysis/README.md` and `external/README.md`, with each maintainers' quote kept; questions 7 and 8, each kept as first put after a line on question 82. Remaining, in the other repositories: rdc-usb-class-drivers' Phase 12 and rdc-usb-dos's D22 and task 7.7.
16. **The storage companion.** Answered: (maintainers: "Yes, as you suggest"), put to them as: "Windows 3.x storage companion: source in rdc-usb-dos, binary shipped by rdc-usb-windows from a pinned rdc-usb-dos commit. Confirm?", the option reading: "rdc-usb-dos owns the real-mode companion's source and record; rdc-usb-windows bundles its pinned binary for Windows 3.x; the record says how it relates to rdc-usb-dos's own 386 enhanced mode driver." Section 8.3.
17. **The interim core's unparkable waits** (for rdc-usb-core). `WaitOp` holds a global event for up to 1,000 ms per wait (section 5.3). (a) A limit of the interim core, stated; (b) `WaitOp` waits through `OsSleepMs` between reads, which parks on hosts with no thread and is a sleep on NT; (c) left until xHCI98's engine replaces the interim core. **Recommended: (b)**, put to rdc-usb-core, since it changes the core.
18. **Stopping without detaching, and a per-controller interrupt mode** (for rdc-usb-core). (a) The interim seam gains no entry; this host's exit leaves a controller as it is when the worker does not come to rest, and the interrupt fall-back stays global; (b) the core gives a stop that halts every controller without issuing commands, and reads the interrupt mode per controller; (c) both wait for the host contract (`rdcuhost.h`). **Recommended: (b)** for the stop, (c) for the interrupt mode.
19. **The Windows 3.0 clock** (section 5.10; question 93 asked for its design). (a) `Get_System_Time`'s millisecond count alone, each stall rounded up to whole milliseconds, checked at start; (b) (a) with a delay loop calibrated against it, for stalls shorter than a millisecond; (c) (a) with the time stamp counter where the processor has one, (a) or (b) without; (d) (a) with the timer chip's channel 0 read for short intervals with interrupts off. **Recommended: (a)**, adopted for the work, open to the maintainers: one service, no calibration, errors that only lengthen a wait; (b) or (c) kept for a later core whose stalls make it too slow. Answered: (a) (maintainers: "The ms count alone (Recommended)"), put to them as: "Windows 3.0 driver: which clock?" The option reads: Get_System_Time only; each wait rounds up to whole ms plus one, so it's never short. The other options were plus a calibrated loop, plus the CPU's TSC, and plus timer channel 0. The answer adopted for the work is now the maintainers'; `docs/roadmap.md`, question 114.
20. **Where the 3.0 clock check fails** (`Get_System_Time` stepping by more than a millisecond on a machine). (a) USB not started there, Gated out and logged; (b) a 1 ms timer period asked of VTD with `VTD_Begin_Min_Int_Period` while USB runs, at the cost the 3.1 kit states (up to 10% of throughput and 50% of disk I/O on some machines), if 3.0 has the service; (c) the count interpolated between ticks by question 19's (b) or (c). **Recommended: (a)**, adopted for the work, open to the maintainers; (b) considered only after a reading shows a 3.0 machine that needs it. Answered: (a) (maintainers: "Don't start USB, log (Recommended)"), put to them as: "Windows 3.0: if the start-up check shows the ms count steps by more than 1 ms on a machine." The other options were to ask for a 1 ms tick, and to fill in between ticks. The answer adopted for the work is now the maintainers'; `docs/roadmap.md`, question 115.
21. **Windows 3.1x's clock.** (a) `VTD_Get_Real_Time` as on Windows 95, the 3.0 clock on VMM 3.00 only, chosen at run time (question 93); (b) the 3.0 clock on every Windows 3.x, one path to read; (c) the 3.0 clock on every Windows 3.x with `VTD_Get_Real_Time` logged beside it on 3.1x as a check. **Recommended: (a)**, adopted for the work, open to the maintainers: 3.1x keeps the clock the shared executor already runs on Windows 95, and R12's test build reads the 3.0 clock on 3.1 without making it the default. Answered: (a) (maintainers: "Keep VTD_Get_Real_Time (Recommended)"), put to them as: "Windows 3.1x: which clock?" The other options were the 3.0 clock everywhere, and the 3.0 clock with the other logged. The answer adopted for the work is now the maintainers'; `docs/roadmap.md`, question 116.
22. **The Windows 3.0 DDK.** Held since (`docs/media-and-kits.md`); section 12's items 15 and 18 rest on the 3.1 kit and guests. (a) Fetched and read before the 3.0 image is used, section 12 brought up to date from it; (b) not fetched: the guests' readings (R12) and the 3.1 kit stand in for it, stated as such. **Recommended: (a)**, adopted for the work. Answered: (a) (maintainers: "Fetch and read it first (Recommended)"), put to them as: "The Windows 3.0 DDK: none is in the kits; the facts above come from the 3.1 DDK." The option reads: get the 3.0 DDK (download allowed if lawfully available) and confirm the service list before the 3.0 image is used. The other option was to rely on the 3.1 kit and readings. The answer adopted for the work is now the maintainers'; `docs/roadmap.md`, question 117. **Carried out:** the kit fetched and its include files read ("What it was written from"); section 5.10, section 10.2 and section 12's items 1, 4, 7, 8, 11, 15 and 18 brought up to date from it. It confirms the service list and VTD's lack of `VTD_Get_Real_Time` and contradicts nothing adopted; `Get_System_Time`'s resolution and calling rules on 3.0, on which it has no text, rest on the check and R12.

## 14. What a code review found, and where each is answered

| Finding | Where | How |
|---|---|---|
| 1. The Windows 3.0 fall-back clock cannot measure elapsed time; `VTD_Get_Real_Time` is not a 3.0 service | 5.2, 12 (items 4, 15) | Withdrawn; after question 93 brought 3.0 in, the 3.0 clock designed in section 5.10 (questions 19 to 22) |
| 2. The exit is not a safe shutdown | 4.1, 5.9, 13 (10, 18) | States; the start counted before `UsbInit`; lines masked first; the worker brought to rest with completions serviced; `UsbShutdown` only then; the halt read back; Stop failed handled; the core's gaps put to rdc-usb-core |
| 3. "VPICD refused, so poll" is incomplete | 5.4, 13 (18) | The mode chosen for all before any start, globally to polling on any failure; one descriptor per physical IRQ |
| 4. The 2 ms budget does not bound xHCI execution | 5.3, 13 (17) | The claim narrowed; the unparkable waits listed as a limit; the change put to rdc-usb-core |
| 5. The coexistence check must gate startup; `Get_DDB` is not on 3.x | 4.1, 7, 15 | The gate first in `Device_Init`, by INT 2Fh signatures and this host's exported id; first in the order of work |
| 6. A global event does not make arbitrary calls safe | 5 (its opening), 4.1, 8.2 | Asynchronous services only in the time-out and handler; BIOS and DOS calls only at `Device_Init`; the mouse's System VM contract; the readiness gate at `Init_Complete` |
| 7. The Interrupt Pending note described MSI; R9 too narrow | 5.4, 11 (R9) | The INTx claim's clear and read-back before the end of interrupt; R9 widened |
| 8. Installed RAM, managed RAM, physical and linear addresses; no 16 MB ceiling; a BAR below 4 GB not proof of a mapping; the 64 KB window | 5.5, 11 (R8) | Kept apart; the ceiling withdrawn; the mapping and the window's bounds checked, rejecting safely; R8 narrowed to what it can show |
| 9. `D3h` a bounded experiment; a `.DRV` gives no wheel by itself; chaining a separate option | 8.2, 13 (7) | As stated, with that recommendation beside the record's |
| 10. Letters not all fixed at boot; WfW 32-bit file access; what the companion's record must cover | 8.3 | Stated, with the list for the companion's record |
| 11. Client-state services; the pin comparison; `OsDmaFree` and the pool's retention; the tense of the Phase 23 rewrite; the keyboard-first images and Phase 23's exit | 10.2, 6, 5.5, 1 and 13 (15), 8.1 | Added or corrected |

## 15. The order of work

Scheduled after the parity work (question 82). Each step ends in something checkable.

1. This record; the maintainers' answers to section 13 (question 89's loader test read). The 3.0 clock's design (section 5.10, proposed), agreed before any image runs USB on Windows 3.0; its check and R12 read with step 5, before R7 on 3.0.
2. The facts of section 12 the kits settle: the Windows 3.1 DDK extracted and read with the 3.0 DDK's subset beside it; this record corrected.
3. The split of `src/vxd` into shared and per-system files (question 87), `RDCUHCD.VXD` building the same 16 services; R1 for it, and a reading on Windows 95 again.
4. **The startup gate first:** the 3.x image that reaches Prepared and touches no controller (no time-out, no `UsbInit`); R2 and R3's log. No image that writes to a controller is read before R2 passes.
5. The image that starts the interim xHCI core, polling, with the exit of section 5.9; R3 to R6 on Windows 3.1; then R7.
6. The keyboard through VKD; R5. The pool's ladder; R8.
7. Interrupts through VPICD, off by default; R9.
8. The mouse as question 7 decides; R10.
9. The test record, the roadmap's state in words, provenance for what of WINUSB's lines arrive, READMEs, `docs/using/settings-win3.md`.

Later, each with a section added here or a record of its own: storage with rdc-usb-dos's companion (section 8.3); the installer (section 10.3); the Tree (task 23.10); UHCI, OHCI and EHCI (task 23.5); xHCI98's engine in place of the interim core (rdc-usb-core record 0011). Phase 23's exit is met only once the mouse and storage are there.
