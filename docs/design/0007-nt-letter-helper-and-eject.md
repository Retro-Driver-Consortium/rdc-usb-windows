# 0007 - The NT 3.1 to 4.0 driver's helper: drive letters that follow the USB disks, and eject

Code removed: the code this record is about, `src/nt` (`rdcuusb.sys`, with `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe`), is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired the NT 3.1 to 4.0 host, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve those systems on rdc-winwdm. The record stays as history; the code is in this repository's history.

**Status:** **Superseded by roadmap question 493** (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done."), asked what becomes of the host controller drivers for NT 3.1 to 4.0 and Windows 95 now that rdc-winwdm gives WDM 1.0 below Windows 98 SE: the host this record designs is to be retired; this project's WDM drivers serve that system through rdc-winwdm, which the user installs first (maintainers: "The idea is that OS older than 98SE, users will install WINWDM to get WDM 1.0 and NDIS5. Then install this rdc-usb-windows."; roadmap Phase 25). This record stays as history; the host stays in the tree, with no new work, until roadmap task 25.9 takes it out; what it built and read is material for roadmap task 25.2, which adds to rdc-winwdm what roadmap task 25.1 finds missing, as roadmap question 496 allows. Formerly: **Proposed, for the maintainers. That a helper is brought is decided (roadmap question 65); how it is brought is this record's proposal, adopted for the work, open to the maintainers. Every name and every user-visible string in it is a draft.**

**Since issue 0014, beneath the status above** (the CD case of section 2): kept as a fix to the retained legacy NT host, which the status above keeps in the tree with no new work. The fix was authorized before question 493 (maintainers, issue 0014: "Yes, fix it (Recommended)") and built then. Keeping it was put to the maintainers after the retirement (maintainers: "Keep the fix (Recommended)"). What it changes in section 2: a CD-ROM slot's `\Device\CdRomN` refuses an open for writing, so it is opened for reading alone from the start and is not flushed. `rdcuejct`'s own open of a drive letter that points at a CD-ROM device is the same. With `/f`, a CD's dismount that its file system does not have, as NT 3.51's, counts as done (roadmap questions 470 to 472; `docs/testing/rdcu-nt-cd-eject.md`). Disks are opened as before.

Roadmap tasks: 15.5 (begun, not ticked) and 15.2 (the image it changes). It answers design record 0006's questions 6 and 9 as the maintainers decided them. It leaves the keyboard during text-mode Setup to record 0008, and the installer that places the programs and starts the helper to task 11.

## Decided

- **A helper is brought** (roadmap question 65, with the question as put; it answers questions 56 and 59): "a letter-managing helper with eject". The other answers offered were fewer slots by default and leaving the letters as they are.
- **Names** (`AGENTS.md`): output files carry the prefix `rdcu`, within 8.3; settings are `RdcUsb` plus the parent's wording; new names are drafts until decided. **User-visible strings** are the maintainers' wording; new ones are drafts.
- **The control device's names** (roadmap question 45): `\Device\RdcUsb`, `\\.\RdcUsb`.
- **Every value read from the registry** is written by the driver's installation file and documented in `docs/using/` (`AGENTS.md`).
- **The installer's key** (`src/installer/README.md`): `HKLM\Software\RdcUsb`.
- **How the helper starts** (roadmap question 83 as entered on dev; it answers question 1 below): (maintainers: "At logon, via Userinit (Recommended)"), put to them as: "NT 3.1-4.0 drive-letter helper (rdcumon.exe): how should it start?" The option chosen reads: as WINUSB 1.4 does, Winlogon starts it when a user logs on and it can show its eject messages on the desktop; no letters for new sticks before logon. The other option was an NT service.
- **The 1 ms clock** (roadmap question 86; it answers question 3 below): (maintainers: "1 ms only while polling (Recommended)"), put to them as: "NT 3.1-4.0 driver: the 1 ms clock only helps the polled mode, which is the default today (as USBNT). With interrupts it hardly matters. Which way?" The option chosen reads: "Keep polling as the default (as USBNT); the helper asks for 1 ms only while the driver polls, a setting turns it off; measure later on a quiet host." Section 5 says how it is done; the measurement is owed (section 9).

## What it was written from

- WINUSB 1.4 (its NT line, as it stood at 1.3), https://github.com/ages2001/USBNT, commit `bf571d257a2d3527edfa154f171f9290072ec799`, in rdc-usb-core's mirror `external/USBNT`: `tools/usbmon.c` (1,796 lines) 1-627 and 1537-1796 in full, 629-1535 by its headings and function list; `tools/devmap.c` (362) and `tools/devmap.h` (42) in full; `tools/usbeject.c` (305) in full; `tools/mktools.bat` (how WINUSB 1.4 builds them); `src/ntinput.c` 920-1420 (the control device's requests); `src/ntscsi.c` 608-634 (`NtCtlEject`); `README.md`, "Installation" (how `usbmon` is started: appended to Winlogon's `Userinit` value) and its tools table.
- rdc-usb-class-drivers at the commit `src/nt/class.commit` names: `src/storage/usbscsi.h` (`SCSI_SLOT_INFO`, `UsbScsiGetSlot`, `UsbScsiSlotCount`, a request's `Internal`), and in `src/storage/usbmsc.c` (`rdcumssc.h` and `rdcumsco.c` since that repository's roadmap question 31, at the pin `2e9fe9e`; nothing this record reads changed with the names) what the request `Internal` 1 does (the slot is flushed with SYNCHRONIZE CACHE and marked ejected: it reads as not present until its device has gone).
- This repository: `src/nt` whole, design records 0004 and 0006, `docs/testing/rdcu-nt-class-cores.md` and `rdcu-nt-class-shutdown.md` (the letters as read without a helper), `scripts/arrival-nt`, `scripts/build-nt.ps1`, `scripts/settings/README.md`.

## 1. What is wrong without it

Read in `docs/testing/rdcu-nt-class-cores.md`: Windows NT 3.1 to 4.0 give out drive letters once, at their start, and `rdcuusb.sys` shows the disk driver every disk slot (`RdcUsbStorageMaxDisks`, 4) whether a stick is in it or not, so that a stick plugged in later has a disk device to appear on. On NT 4.0 the four slots held D: to G: and the CD drive H:; an empty slot is a removable drive with no disk, and a program that looks at it gets Windows' box "There is no disk in the drive". A medium is taken out after Windows has written it, with nothing to say when that is.

## 2. What the helper does

Two user-mode programs arrive from WINUSB 1.4, on Windows NT 3.1, 3.5, 3.51 and 4.0 alike (one build; nothing in them goes by the version):

**`rdcumon.exe`** (WINUSB 1.4's `usbmon`), a windowed program with no window shown, one copy at a time:

1. It waits up to 60 seconds for the control device `\\.\RdcUsb` to open. Where it does not, it stays, doing nothing, and its window says the driver is not running.
2. With `RdcUsbDriveLetters` not 0 it starts its letter thread, which works through passes; a pass is made at the start and after each change the driver reports (`IOCTL_USBNT_WAIT_CHANGE`, which waits in the driver until a device has come or gone or a medium changed).
3. **The first pass** finds the NT device of each slot: for `\Device\Harddisk0` to `31` and `\Device\CdRom0` to `15` it asks the device's SCSI address (`IOCTL_SCSI_GET_ADDRESS`, the device opened through a DOS device name of the program's own, defined for the moment, without touching the medium); a device on the driver's SCSI port (the port number is in the driver's tree) is the slot whose number is its target id. Then, once, **the boot letters are taken back** (`RdcUsbCompactBootLetters` and `RdcUsbLettersAfterLast` both not 0): every drive letter from C: to Z: that points at a slot's device is removed (`DefineDosDevice`), and a CD-ROM drive whose letter came right after the slots' moves down into the gap, unless Disk Administrator fixed its letter (`HKLM\SYSTEM\DISK`): it then has the letter it would have without the driver.
4. **Each pass,** empty slots first: a slot with no disk loses its letter; a slot with a disk and no letter gets one: the letter it had last time if that is free (remembered by the disk's identity in `HKLM\Software\RdcUsb\Letters`, the program's own record), else the first free letter after the last local disk or CD drive that is not a USB slot (`RdcUsbLettersAfterLast` 1) or the lowest free letter from D: (0). The further partition devices of a slot's disk (2 to 24; the disk driver made `RdcUsbStorageMaxPartitions` of them at start) get letters where the medium now in the slot has such a partition and lose them where it has not.
5. Each change of a letter is broadcast to the programs (`WM_DEVICECHANGE`, a volume arriving or removed) where Windows has `BroadcastSystemMessageA` (looked up by name; NT 4.0 has it), and written to the program's short list of what it did.
6. `rdcumon /show` shows its window (or that of the copy already running): the driver's state, the slots with their letters, the last eight things it did; **Hide** keeps it running, **Stop the monitor** ends it after a question. `rdcumon /restart` ends the running copy and takes over, with the settings as they then are.

So, while it runs: an empty slot holds no letter, a stick plugged in gets one within the pass that follows the driver's change notice, and a stick pulled out loses it. It changes names only (`\DosDevices\X:`); the disk devices, the slots and the driver are as they were.

**`rdcuejct.exe`** (WINUSB 1.4's `usbeject`), a console program:

- `rdcuejct D:` finds the slot of drive D: (its SCSI address), flushes, locks and dismounts every volume on that slot's disk (`FlushFileBuffers`, `FSCTL_LOCK_VOLUME` tried up to 20 times half a second apart, `FSCTL_DISMOUNT_VOLUME`), and then has the driver make the disk ready for removal (`IOCTL_USBNT_EJECT`: the storage core's SYNCHRONIZE CACHE, after which the slot reads as empty until the device has gone). A volume with open files stops it with a message naming the drive; `rdcuejct D: /f` dismounts anyway.
- **Since a code review** (section 9): the volumes are found through the slot's partition devices, `\Device\HarddiskN\Partition1` onwards (a CD-ROM slot: its `\Device\CdRomN`), so that a partition with no drive letter is dismounted too, not through the drive letters as WINUSB 1.4 did; a partition device that cannot be opened is passed over only where there is no medium (`ERROR_NOT_READY`) or it maps no partition of the medium, a write-protected one is opened for reading, and any other failure to open, lock (without `/f`) or dismount stops `rdcuejct` before the slot is released, naming the drive or the partition. A drive whose SCSI address cannot be read is refused ("Cannot tell which USB disk drive X: is"); WINUSB 1.4 took it for the slot when one slot alone held a disk, which could release another disk than the one named. `/slot N` stays the way to release a slot by number. A drive is a slot's only where the driver says its port is the USB disks' and the target id is a slot it lists (section 3). When the driver answers the eject with `ERROR_IO_DEVICE` (the device did not flush its cache), `rdcuejct` says that the disk is not safe to remove and exits 1.
- `rdcuejct /slot N` releases slot N without touching a volume; `rdcuejct /list` (and `rdcuejct` alone, after its usage line) lists the slots.
- Exit code 0 done, 1 not done, 2 the driver is not running.

After an eject the slot is not present in the driver's tree, so `rdcumon` takes its letter back in the pass that follows.

**What stays.** The driver's SCSI port, its slots and their placeholder media; `RdcUsbStorageMaxDisks` and `RdcUsbStorageMaxPartitions`; what the driver does at shutdown (it flushes the disks itself, with or without the helper). **Without the helper running** (not installed, stopped, nobody logged on yet, or `RdcUsbDriveLetters` 0) everything is as record 0006 left it: the letters Windows gave at its start stay, an empty slot answers as a drive with no disk, and a stick plugged in appears on the letter its slot already holds. A helper that ends leaves the letters as they are at that moment: a stick plugged in afterwards into a slot whose letter was taken back has no letter until the helper runs again (or until the next start of Windows).

## 3. What it needs of the driver's control device

`ntctl.c` carries three of the control device's requests (record 0004). Two more come back, and the tree's slots, as WINUSB 1.4 wrote them:

| Request | Used by | What changes in `ntctl.c` |
|---|---|---|
| `IOCTL_USBNT_QUERY_TREE` | `rdcumon` (`DevMapQueryTree`) | `FillTree` fills `ScsiPort` (`NtScsiPortNumber`), `SlotCount` and each slot from the storage core's `UsbScsiGetSlot`, which it left at 0 while the image had no storage |
| `IOCTL_USBNT_WAIT_CHANGE` | `rdcumon` | none |
| `IOCTL_USBNT_QUERY_SLOTS` | `rdcuejct` | the case comes back: the port number, the slot count, and for each slot whether a disk is present, its type, vendor and product |
| `IOCTL_USBNT_EJECT` | `rdcuejct` | the case comes back: an input of one `ULONG`, the slot; `NtCtlEject` (in `ntscsi.c` since the shutdown's flush, roadmap question 60) queues the storage core's removal request and waits for the worker thread to complete it |

| `IOCTL_USBNT_QUERY_STATE` (new) | `rdcumon`, `rdcuejct` | `USBNT_STATE`: whether the driver's SCSI port is the USB disks' (flag `USBNT_STATE_SCSI_PORT`: the port exists, the worker thread serves it and the shutdown has not closed it), its number and slot count, and whether the driver polls (`USBNT_STATE_POLLING`, section 5); since rdc-usb-core's record 0018, also whether a controller has failed (`USBNT_STATE_FAILED`: the core saw its fatal error, halted it and ended its transfers, with no recovery; the core's log line names it), which no program reads yet |

`usbntioc.h` declares all of them, the last added here (function `0x908`). Checks, WINUSB 1.4's: an input or output buffer too short is `STATUS_BUFFER_TOO_SMALL`; a slot number at or beyond the slot count, or a call not at PASSIVE_LEVEL, `STATUS_INVALID_PARAMETER`. **One addition:** `NtCtlEject` now has a caller in a program's thread, so once the shutdown has flushed the disks and is ending the worker thread (`ScsiDown`) it returns `STATUS_DEVICE_NOT_READY` instead of queueing a request nobody would complete. With `RdcUsbDisableStorage` 1 the slot count is 0, so the tree lists no slot and every eject is refused. The requests are open to any program that can open `\\.\RdcUsb`, as the tree and the log are; an eject without the volume's dismount (`/slot N`) can lose what Windows has not written yet, which is what `rdcuejct D:` is for. **What a code review found, and what changed** (section 9 for the readings):

- **The slots were read beside a device's removal.** `FillTree` and `IOCTL_USBNT_QUERY_SLOTS` called the storage core's `UsbScsiGetSlot` from the program's thread, which reads the slot's device state while the worker thread's detach (`MscDetach`) may clear the slot and free that state. Now both read the slots under the tree lock of record 0006, section 11.6 (merged from the same review's fixes on dev), which every worker iteration holds, and so every device's detach, and `StopAll`'s teardown; both list none where the port is not served. (A first version on this branch read them in the completion of a storage core request of its own, run by the worker thread; with the tree lock in place it was not needed, and rdc-usb-class-drivers is left as it is.)
- **The helper could take a system disk's letters.** The tree gave the port number `NtScsiPortNumber`, 0 where no port was made (`RdcUsbDisableStorage` 1, or the idle driver of roadmap question 61, whose slot count stayed at 4), and the helper took every device on that port for a slot: with a disk on SCSI port 0 its boot letters, C: among them, could be removed. Now the helper and `rdcuejct` ask `IOCTL_USBNT_QUERY_STATE` and touch nothing unless `USBNT_STATE_SCSI_PORT` is set, map only the slots the driver lists, and the tree and slot list list none without a served port.
- **An eject could wait for ever.** `NtCtlEject` tested the shutdown's flag and queued in separate steps, then waited without bound: a shutdown between them stops the worker thread and drains the queue before the request is queued; and an idle driver whose storage core was registered exposed the control device with no worker thread. Now the eject goes through the admission gate of record 0006, section 11.5: the test of the shutdown's flag and the queueing are one step under the gate's lock, so a request is either refused (`STATUS_DEVICE_DOES_NOT_EXIST`) or in the storage core's queue before the gate closes, and one queued that late is completed by `NtScsiDrain` after the worker thread has ended. And an eject is refused with `STATUS_DEVICE_NOT_READY` unless the port exists and the worker thread has been created (`NtScsiWorkerStarted`), so the idle driver answers at once.
- **A failed flush still said safe to remove.** The storage core ignored SYNCHRONIZE CACHE's result and `NtCtlEject` returned success in every case. Now the core returns it (a refusal as not supported, or no medium, counts as flushed; rdc-usb-class-drivers' record 0004, section 9) and leaves the slot as it was when it failed, and `NtCtlEject` returns the result mapped as an SRB's, `STATUS_IO_DEVICE_ERROR` for a failed flush (record 0006, section 11.4; both merged from dev, where the same finding was fixed), which `rdcuejct` reports as not safe to remove. The shutdown counts and logs a disk it could not flush and goes on.
- **Who may eject.** The requests are `FILE_ANY_ACCESS` on a device any program can open, and an eject carries no check of its own. This is kept, judged so: on NT 3.1 to 4.0 the user at the computer may take a removable medium out by hand at any time, which `/slot N` without the dismount amounts to, and `rdcuejct D:` itself needs a handle to the volume that the system's own security on the volume grants or refuses. A program in any account that can open `\\.\RdcUsb` can release a slot; the device is not reachable over the network. It is a limit, stated, and the maintainers may want a check (an administrator's token, or the volume's handle passed in).

One new import, `ObReferenceObjectByPointer` (record 0008, section 5): the driver imports 69 names, each exported by NT 3.1, 3.5, 3.51 and 4.0.

## 4. What is left out of what arrives, and why

Each is a permitted region with this reason.

| WINUSB 1.4's part | Lines | Why left out |
|---|---|---|
| The mouse wheel on NT 3.x, the horizontal wheel, the back and forward buttons, autoscroll and their settings under `HKCU\Software\UsbNt` | `usbmon.c` 66-67, 629-1535, and the lines of `StartThread`, `Refresh`, `MonProc` and `Entry` that serve them | They wait on the control device's wheel and mouse button requests, which the driver does not carry (record 0006, section 4 and question 5). Question 65 names letters and eject |
| The parts for Windows 2000 and XP: the mount manager's letters, a volume's bus type, the filter installed through `usbinst /filters`, Plug and Play's own removal (`pnpeject.h`) | `usbmon.c` 229-258, 391-461, and the `nt5` branches; `devmap.c` 15-21, 207-222; `usbeject.c` 13, 105-117, 200-229 | This driver serves NT 3.1 to 4.0; Windows 2000 and later are the WDM driver's |
| The button that starts WINUSB 1.4's `usbtree` | `usbmon.c` 1655-1657, 1703-1705 | `usbtree` is not carried; `rdculog /tree` lists the devices |
| `DevMapQueryTree2`, the tree's second form | `devmap.c` 340-354 | Only `usbtree` called it; no unreferenced code is kept |
| The icon resource | `usbmon.c` 1776 | `tools/res` is not carried; the window's class takes Windows' application icon |
| `usbinst`'s part: copying the programs, appending to `Userinit`, the program group | `tools/usbinst.c` | The installer is task 11's; section 5 says what it writes |

Kept as written, beside the letters: the window and its list of what the helper did, `/show` and `/restart`, the remembered letters, and in `rdcuejct` every form of its command line. The 1 ms system timer (`usbmon.c` 64, 1566-1574, and the window's line 1618), left out at first, came back with the maintainers' answer on it ("Decided"), with the condition of section 5.

## 5. How it starts, its settings and its names

**It starts at logon,** as WINUSB 1.4's does: the installation appends `,rdcumon.exe` to the value `Userinit` of `HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Winlogon`, which Winlogon runs for each user who logs on, on all four systems; the program is in `System32`. It runs in the user's session, so its broadcast reaches the user's programs and its window can be shown. A `.reg` file cannot append to a value, so `src/nt/rdcuusb.reg`, the draft installation file, states the line in its comments and the installer (task 11) writes it; the guest readings append it with a test program. The alternative, an NT service, was question 1; the maintainers chose the logon ("Decided", roadmap question 83).

**Three settings,** each a `DWORD` read by `rdcumon.exe` from the driver's own service key, `HKLM\SYSTEM\CurrentControlSet\Services\rdcuusb\Parameters`, written there at its default by `rdcuusb.reg` and documented in `docs/using/settings-nt.md`. WINUSB 1.4 kept them in `HKLM\Software\UsbNt`; they move so that the driver's installation file is what writes them, as for every setting, and so that `scripts/check-settings.ps1` holds them to it (`src/nt/rdcumon` is listed as a program in `scripts/settings/programs.list`).

| Registry value | WINUSB 1.4's | Default | What it sets | Name |
|---|---|---|---|---|
| `RdcUsbDriveLetters` | `DriveLetters` | 1 | 1: the helper gives and takes the USB disks' drive letters; 0: it leaves every letter as Windows gave it | draft |
| `RdcUsbLettersAfterLast` | `LettersAfterLast` | 1 | 1: a USB disk gets a letter after the last local disk or CD drive; 0: the lowest free letter from D: | draft |
| `RdcUsbCompactBootLetters` | `CompactBootLetters` | 1 | 1: at the helper's start the slots' boot letters are taken back and a CD drive right after them moves down; 0: they are left, and only empty slots lose their letters | draft |

**The 1 ms clock** (the maintainers' answer, "Decided"). While the driver polls, its transfers finish at the poll timer's tick, every millisecond only when the system clock runs at 1 ms. The helper asks Windows for a 1 ms clock (`timeBeginPeriod(1)` of `winmm.dll`, which it loads and looks up by name: not an import) only while the driver reports `USBNT_STATE_POLLING` (`IOCTL_USBNT_QUERY_STATE`: the poll timer runs and a running controller has no interrupt connected; set once in `DriverEntry`, where interrupts are connected), and gives it back (`timeEndPeriod(1)`) when the driver no longer polls and on every way the helper ends. It reads the state at its start and at each pass of its letter thread. `RdcUsbTimerResolution` 0, the driver's setting of that name, read from its key, turns it off; the driver's own `ExSetTimerResolution` attempt is kept, which none of NT 3.1 to 4.0 exports, so that it does nothing there. The window shows "1 ms timer: on (the driver polls)", "off (the driver does not poll)", "off (RdcUsbTimerResolution = 0)" or "not available", and its list "1 ms timer on: the driver polls" (drafts). **Owed:** the measurement the answer asks for, on a quiet host, on NT 4.0 and NT 3.51, with the clock on and off: a USB key's latency, the time to copy 64 MB to and from a stick, and the idle processor time.

**The remembered letters** are written with `KEY_SET_VALUE`, the least access that writes a value (WINUSB 1.4 asked for `KEY_ALL_ACCESS`), into `HKLM\Software\RdcUsb\Letters`, created with no security descriptor of its own: it takes that of `HKLM\Software`, as any program's key there. A write that fails is shown in the helper's list ("X: not remembered (error E)", a draft) and the letter is then not remembered; WINUSB 1.4 ignored it. A limit, stated: what any user who may write under `HKLM\Software` writes there decides only which free letter a disk is offered.

**Names, all drafts** (question 2):

| Name | What | WINUSB 1.4's |
|---|---|---|
| `rdcumon.exe` | the letter helper | `usbmon.exe` |
| `rdcuejct.exe` | the eject program | `usbeject.exe` |
| `RdcuMonitor` | the helper's window class, by which a second copy finds the first | `UsbNtMonitor` |
| `RdcuHelper` | the mutex that keeps it to one copy | `UsbNtHelper` |
| `RdcuProbe<process id>` | the DOS device name a program defines for a moment to open an NT device by its path | `UsbNtProbe<process id>` |
| `HKLM\Software\RdcUsb\Letters` | the remembered letters, one `DWORD` per disk identity (`XXXXXXXX`, and `XXXXXXXX.n` for partition n): the program's own record, not a setting, under the key decided for the installer's records | `HKLM\Software\UsbNt\Letters` |

The three object names begin `Rdcu`, not `RdcUsb`: `RdcUsb` begins a setting's name, and `scripts/check-settings.ps1` takes a string that begins so in a program's source for one. The source files keep WINUSB 1.4's names (`usbmon.c`, `devmap.c`, `devmap.h`, `usbeject.c`), in `src/nt/rdcumon`, as `src/nt` keeps `ntinput.c` and `usbntioc.h`.

## 6. The user-visible strings, all drafts

`rdcumon`'s window (title `USB Monitor`):

- `USB driver: running` / `USB driver: NOT running (rdcuusb.sys is not installed or did not start)` / `USB driver: waiting for rdcuusb.sys...`
- `Drive letters of USB disks: follow the disks` / `Drive letters of USB disks: fixed (RdcUsbDriveLetters = 0)`
- `slot N: <vendor> <product>  ->  X: Y:` / `slot N: empty`
- The list of what it did, each with the time: `started`; `the USB driver (rdcuusb.sys) is not running`; `boot letters X: - Y: of the USB slots taken back`; `CD-ROM X: moved to Y:`; `X: given to disk slot N`; `X: given to disk slot N, partition P`; `X: taken back (slot N is empty)`; `X: taken back (slot N has no such partition)`.
- Buttons `&Hide` and `&Stop the monitor`; the question `Stop the USB monitor? Drive letters of USB disks are then no longer updated until the next logon.`

`rdcuejct`:

- `usage: rdcuejct D: [/f]  |  rdcuejct /slot N  |  rdcuejct /list`
- `The USB driver (rdcuusb.sys) is not running.`; `Cannot query the USB driver.`
- `USB disk slots on SCSI port N:`, `  slot N: <vendor> <product>`, `  slot N: empty`
- `The disk in slot N can now be removed safely.`; `The driver refused to release slot N (error E).`; `The disk in slot N could not be flushed (error E); it is NOT safe to remove.`; `The USB driver serves no USB disks.`; `X could not be dismounted (error E); the disk in slot N was not released.`, where X is `Drive X:`, `Partition P of the disk in slot N`, `The CD-ROM in slot N` or `The disk in slot N`
- `Cannot open drive X: (error E).`; `Drive X: is not a USB disk of this driver.`; `Cannot tell which USB disk drive X: is; use rdcuejct /list and /slot N.`
- `Drive X: is one of N partitions of the disk in slot N (letters).`
- `Drive X: is in use; close all files and windows on it and try again,` / `or use rdcuejct X: /f to dismount it anyway.`; `Drive X: is in use, dismounting anyway.` (since the code review the first words may also be `Partition P of the disk in slot N` or `The CD-ROM in slot N`)

They are WINUSB 1.4's strings with this project's program, driver and setting names in place of its own, and with its other disk kinds (cards, NVMe drives) gone from two of them.

## 7. The build and the imports

`scripts/build-nt.ps1` builds both after `rdculog.exe`, with MSVC 6.0's `cl` and `link` against the NT 4.0 DDK's `kernel32.lib`, `user32.lib`, `gdi32.lib` and `advapi32.lib`, no C run time, entry `Entry`, subsystem and OS version 3.10 (`rdcumon.exe` windows, `rdcuejct.exe` console), warnings as errors; the include path holds MSVC 6.0's headers, the DDK's `src\storage\inc` (`ntddscsi.h`) and `src\nt` (`usbntioc.h`). WINUSB 1.4 builds them with the same switches (`tools/mktools.bat`) and Visual C++ 4. The images go to `out\nt\x86`, and `scripts/check-imports.ps1` holds each to a list of its own.

Measured on a trial build of the reduced files (MSVC 6.0, the switches above; `tests/guests/nt/checkexports.py` against each system's own `KERNEL32.DLL`, `USER32.DLL`, `GDI32.DLL` and `ADVAPI32.DLL`, expanded from `I386\` of its install image): every import is exported by NT 3.1, 3.5, 3.51 and 4.0 SP1.

| Binary | Imports | From |
|---|---|---|
| `rdcumon.exe` | 49 | `kernel32.dll` 23: `CloseHandle`, `CreateFileA`, `CreateMutexA`, `CreateThread`, `DefineDosDeviceA`, `DeviceIoControl`, `EnterCriticalSection`, `ExitProcess`, `GetCommandLineA`, `GetCurrentProcessId`, `GetLastError`, `GetLocalTime`, `GetModuleHandleA`, `GetProcAddress`, `InitializeCriticalSection`, `LeaveCriticalSection`, `LoadLibraryA` (since the 1 ms clock), `QueryDosDeviceA`, `Sleep`, `lstrcatA`, `lstrcmpA`, `lstrcpyA`, `lstrlenA`. `user32.dll` 20: `CreateWindowExA`, `DefWindowProcA`, `DispatchMessageA`, `FindWindowA`, `GetMessageA`, `IsDialogMessageA`, `IsWindowVisible`, `LoadCursorA`, `LoadIconA`, `MessageBoxA`, `PostMessageA`, `RegisterClassA`, `SendMessageA`, `SetForegroundWindow`, `SetTimer`, `SetWindowTextA`, `ShowWindow`, `TranslateMessage`, `wsprintfA`, `wvsprintfA`. `advapi32.dll` 5: `RegCloseKey`, `RegCreateKeyExA`, `RegOpenKeyExA`, `RegQueryValueExA`, `RegSetValueExA`. `gdi32.dll` 1: `GetStockObject` |
| `rdcuejct.exe` | 17 | `kernel32.dll` 15: `CloseHandle`, `CreateFileA`, `DefineDosDeviceA`, `DeviceIoControl`, `ExitProcess`, `FlushFileBuffers`, `GetCommandLineA`, `GetCurrentProcessId`, `GetLastError`, `GetStdHandle`, `QueryDosDeviceA`, `Sleep`, `WriteFile`, `lstrcpyA`, `lstrlenA`. `user32.dll` 2: `wsprintfA`, `wvsprintfA` |

`timeBeginPeriod` and `timeEndPeriod` of `winmm.dll` are not imports either: `winmm.dll` is loaded and they are looked up by name. `BroadcastSystemMessageA` is not an import: it is looked up in `user32.dll` by name at run time and not called where it is missing. The task that brought this record spoke of one new binary; two arrive because WINUSB 1.4 has two, a background program and a command (question 4).

## 8. How the code arrives

By `scripts/arrival-nt/arrival.py`, as `src/nt` arrived:

- **The plan** gains four rows, into `src/nt/rdcumon`: `tools/usbmon.c`, `tools/devmap.c`, `tools/devmap.h`, `tools/usbeject.c`, each under its own name.
- **The rename map** gains six rows, context `c-string`: the three settings and the three object names of section 5. Its row for the control device's names (`UsbNt` to `RdcUsb`) also turns `Software\UsbNt` into `Software\RdcUsb`.
- **The regions:** those of section 4, the strings of section 6, the settings' key, and in `ntctl.c` and `ntscsi.c` what section 3 says. `ntctl.c`'s regions shrink: the slots and the two requests are WINUSB 1.4's text again.
- **The manifest** `src/nt/ARRIVAL.tsv` gains the four rows and `docs/legal-provenance.md` theirs. The four source files state no notice of their own; they arrive on the author's grant as recorded there. No conclusion is drawn here.
- **The import lists** `scripts/imports/rdcumon.exe-x86.allow` and `rdcuejct.exe-x86.allow`, each row with `checkexports.py`'s reading.

## 9. How it is tested

**Checks:** `arrival.py check` at 0 differences and `arrival.py make` writing every file byte for byte; `scripts/build-nt.ps1` with no warning; `check-text.ps1`, `check-imports.ps1`, `check-settings.ps1`, `tests/test-checks.ps1`; the whole `scripts/build.ps1`.

**Guests,** emulator readings (QEMU), recorded in `docs/testing/rdcu-nt-letter-helper.md` with how many times each was read, on NT 4.0, NT 3.51 and NT 3.1, each with UHCI and with EHCI, logged on as Administrator, by `tests/guests/nt/helper`:

- **Installed and started at logon:** the driver as a boot-start service, the two programs in `System32`, `,rdcumon.exe` appended to `Userinit`; restart with a stick in the first slot.
- **No letter for an empty slot:** after logon, every drive letter and what it points at (`QueryDosDevice`, read by a test program that touches no drive) and `rdcuejct /list`: the stick's slot has a letter, the empty slots none.
- **A stick plugged in gets a letter and is readable:** a second stick added (`device_add`); the letters again; a known file copied off it and compared, a file written to it and compared.
- **Eject, then unplug, loses nothing:** `rdcuejct X:` at once after the write, its output; the letters (the letter gone); the stick removed from the machine; its image read on the host and the file compared with the one written.
- **Plugged in again:** the letter it had; the file written before compared in the guest. **Unplugged without eject:** the letter gone.
- **No "There is no disk in the drive" box:** the drives listed by Explorer (NT 4.0) or File Manager (NT 3.x), the screen kept and looked at.
- **The stick present at start, ejected before shutdown:** a file written, `rdcuejct`, shutdown; on the host the file compared and the volume's flags read.
- **Without the helper:** the same install with no `Userinit` entry: the letters after logon (the slots' boot letters), the drives listed, the screen kept; then the helper started by hand and the letters read again. And the helper ended while Windows runs: the letters as it left them.

**Read:** `docs/testing/rdcu-nt-letter-helper.md`, single readings on NT 4.0, NT 3.51 and NT 3.1 with UHCI and EHCI: each point above was read as planned and held. NT 3.5 was not read. "No box" was read as the shell's list of drives with and without the helper (no letter for an empty slot with it, four more letters without it); that list touches no drive, so it shows no box either way, and the box itself is what `docs/testing/rdcu-nt-class-cores.md` read when a batch file looked at an empty slot's letter.

**Read after a code review's fixes** (section 3 lists what a code review found; `docs/testing/rdcu-nt-letter-helper.md`, "After the code review", single emulator readings on NT 4.0 with UHCI and NT 3.51 with EHCI and UHCI, by `tests/guests/nt/helper/fixread.py`): a stick with two partitions, the second's letter taken away, ejected through the first's letter, both volumes whole and clean on the host; `rdcuejct` refused C: (not the driver's port on NT 4.0; no SCSI address on NT 3.51) and A: (no SCSI address); with `RdcUsbDisableStorage` 1 and the helper running, every letter stayed, C: among them; the system shut down while a program ejected a slot again and again; the state request said the driver polls with UHCI by default and not with its interrupt connected, and on NT 4.0 100 `Sleep(1)` took 203 ms with the helper running and polling, 1,562 ms with the interrupt. Read again after dev was merged (section 3 says how the two sets of fixes were joined), on NT 4.0 with UHCI (with and without storage and interrupts) and NT 3.51 with EHCI: the same. Not read: a failed flush (none could be injected), an eject admitted while the shutdown is in the driver, the measurement of the 1 ms clock that section 5 says is owed, NT 3.1.

Not read by this record: real machines; NT 3.5 beyond one reading if time allows; OHCI and xHCI with the helper (the helper sees slots, not controllers); an ordinary user's logon (whether such a user may redefine drive letters, lock a removable volume and write `HKLM\Software\RdcUsb\Letters`); a disk with several partitions; a USB CD drive; more than two sticks; a second logon while the first helper runs. Since the code review a disk with two partitions was read (above); more than two, and a write-protected or empty slot ejected through a letter, were not.

## 10. Order of work

1. This record.
2. The driver's side: `ntctl.c`, `ntscsi.c`, their regions.
3. The arrival of the four files, the rename rows, the regions, the manifest, the provenance rows.
4. The build and the import lists.
5. The settings: `rdcuusb.reg`, `docs/using/settings-nt.md`, `programs.list`.
6. The guest scripts, the readings and their record.

## 11. Questions for the maintainers

Each choice above is adopted for the work and open. A recommendation is given and is not a decision.

1. **How the helper starts.** Answered: (a), roadmap question 83 ("Decided"). (a) At logon through Winlogon's `Userinit`, as WINUSB 1.4 (done here): one method for the four systems, in the user's session; no letter is managed before someone logs on. (b) As an NT service: letters right before logon and with nobody logged on, but new code (the service entry and control handler, `advapi32`'s service calls), and a service has no window and its broadcast does not reach the user's programs. (c) (a) now and (b) later, the letter logic shared. Recommended: (a).
2. **The names** of section 5: `rdcumon.exe`, `rdcuejct.exe`, the three settings, `RdcuMonitor`, `RdcuHelper`, `RdcuProbe`, `HKLM\Software\RdcUsb\Letters`. (a) As drafted. (b) Others, for example `rdculet.exe` for the helper since it no longer watches the mouse. Recommended: (a); `rdcumon` leaves room for what WINUSB 1.4's monitor also did.
3. **The 1 ms timer.** Answered, roadmap question 86: neither as put; the helper asks for it only while the driver polls ("Decided", section 5). (a) Left out (done first). (b) Brought with the helper as WINUSB 1.4 has it, with a setting `RdcUsbHelperTimer`, after a reading of what it changes for a polled transfer's time on NT 4.0. Recommended: (a) until such a reading exists.
4. **One program or two.** (a) Two, as WINUSB 1.4 (done here). (b) One: `rdcumon /eject D:`, the eject command inside the helper's image. Recommended: (a): a console command's output and exit code are what a batch file needs.
5. **The strings** of section 6: the maintainers' wording is wanted for each.
6. **Where the three settings live.** (a) The driver's service key (done here), so that the installation file writes them and the settings check holds them. (b) `HKLM\Software\RdcUsb`, as WINUSB 1.4 had them under its own key, with the settings check taught a second installation key. Recommended: (a).
7. **The mouse wheel on NT 3.x and the extra buttons** stay out with record 0006's question 5; bringing the helper makes them a smaller step than before (the driver's two channels and `usbmon.c` 629-1535).
