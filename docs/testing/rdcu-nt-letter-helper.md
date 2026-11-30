# The NT 3.1 to 4.0 driver's letter helper and eject program: first readings

Code removed: the code this record is about, `src/nt` (`rdcuusb.sys`, with `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe`), is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired the NT 3.1 to 4.0 host, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve those systems on rdc-winwdm. The record stays as history; the code is in this repository's history.

What was read of `rdcumon.exe` and `rdcuejct.exe` (design record 0007; roadmap question 65) with `rdcuusb.sys` on Windows NT 4.0, NT 3.51 and NT 3.1, each with a UHCI and with an EHCI controller. Every reading here is an emulator reading, in QEMU; nothing here was read on a real machine. Each row of the tables is one reading (single). Roadmap tasks 15.5 and 15.2 are not ticked by it.

## Answer

- **With the helper started at logon, an empty slot holds no drive letter.** After logon the stick present at start had one letter and the three empty slots none, on every reading; on NT 4.0 and NT 3.51, whose guests have a CD drive, the CD drive was back at D:, the letter it has without the driver, and the stick at E: (without the helper the four slots held D: to G: and the CD drive H:).
- **A stick plugged in gets a letter and is readable and writable.** The second stick, added while Windows ran, had a letter at the reading made 30 seconds later (three times that on NT 3.51); a known file copied off it compared equal and a file written to it compared equal.
- **Eject, then unplug, loses nothing.** `rdcuejct` on the second stick's letter, run at once after the write, said "The disk in slot 1 can now be removed safely." with exit code 0, and the letter was gone at the next reading (on NT 3.51 it was still listed by the reading made in the same step, and gone 30 seconds later); the stick was then taken from the machine, and the file read from its image on the host was the file written, byte for byte. Before this, the same step without an eject needed a wait (`docs/testing/rdcu-nt-class-shutdown.md` waited 40 seconds before pulling).
- **Plugged in again, the stick has the letter it had,** and the file written before compares equal in the guest. **Pulled without eject, its letter is gone** at the next reading.
- **No "There is no disk in the drive" box.** With the helper running, the drives listed by Explorer (NT 4.0) and File Manager (NT 3.51, NT 3.1) show the stick's letter and no letter for an empty slot; the screens kept show no message box.
- **The stick present at start, written, ejected and the system shut down:** `LAST.BIN`, copied to it as the last thing and followed at once by `rdcuejct`, was on the host the file written; the volume's flags were clean (boot sector byte 37 = 00, FAT entry 1 = FFFF).
- **Without the helper** (the same install, no `Userinit` entry): the letters are those Windows gave at its start, one for each of the four slots, as before this work. Started by hand, the helper took them back within the reading's 25 seconds and gave the stick its letter. Ended while Windows ran, it left the letters as they were; a stick plugged in after that got no letter.
- **After a code review's fixes** (section "After the code review" below; design record 0007, section 9): a stick with two partitions, the second without a drive letter, was ejected through the first's letter and both volumes were whole and clean on the host; `rdcuejct` refused C: and A:; with `RdcUsbDisableStorage` 1 and the helper running, C: and every other letter stayed; the system shut down while a program ejected a slot again and again; the helper asked for a 1 ms clock where the driver polls and not where it uses interrupts. A failed flush was not read.
- **The control device's two requests refuse what they should:** `IOCTL_USBNT_QUERY_SLOTS` with an output buffer one byte short or none fails with error 122 (`ERROR_INSUFFICIENT_BUFFER`), exact returns 232 bytes; `IOCTL_USBNT_EJECT` with an input of 3 bytes or none fails with 122, with a slot equal to the slot count or 0xFFFFFFFF with 87 (`ERROR_INVALID_PARAMETER`). Every reading.

## What was read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/nt-helper`: `src/nt` as committed in `1bda8d2` (the image also holds the keyboard lent during text-mode Setup, design record 0008); the guest scripts of `tests/guests/nt/helper` as committed in `1dabc87` for the NT 4.0 and NT 3.1 readings and in `c8535e4` (the later listing after an eject) for the NT 3.51 readings |
| rdc-usb-core | the sibling checkout at `fdc97bdcba3fe4500d354361dd5d56aad4db9045`, the commit `src/nt/core.commit` names |
| rdc-usb-class-drivers | the sibling checkout at `ada271b9e9dca5e0ba65d5416cb4d54ef0a67eba`, the commit `src/nt/class.commit` names |
| The image read | `rdcuusb.sys`, 209,832 bytes, SHA-256 `542acba4167416af83fa2b522c0444320fbd0dcb4de63e85d85fccdd61b723ec`, built by `scripts/build-nt.ps1`; no compiler or linker warning; 68 imports, within `scripts/imports/rdcuusb.sys-x86.allow`. The build is not byte for byte repeatable: the image the whole `scripts/build.ps1` built later from the same source differs from this one in 11 bytes, the linker's time stamps and the header's checksum (4 bytes in each of the programs below) |
| `rdcumon.exe` | 10,240 bytes, SHA-256 `268faea95e3d3ef2eaf3e8705a7bd31d39beb93998a737c18c0dcdf350b24fda`; 48 imports |
| `rdcuejct.exe` | 5,632 bytes, SHA-256 `7f06bbdf748af62669c779e5226b5c8decdf40f459e5871e15ae80327b5f02f7`; 17 imports |
| `rdculog.exe` | 3,584 bytes, SHA-256 `3f9194abc48834be1497301fe1d436bf6ddffab4777f628003500bfac81e2339` |
| Test programs | `hltest.exe`, 5,120 bytes, SHA-256 `e7f47e618f44101aa930b7fe66d95db5bb9e65bfb23e9a70e3b3c1dd61ddbaa4`, built by `tests/guests/nt/helper/build.cmd`; `ntsvc.exe`, the binary `docs/testing/rdcu-nt-lifecycle.md` lists |
| `src/nt/rdcuusb.reg` | SHA-256 `0579fbc26751ee3808cb8ad0c8a73f00e549f01a2e7d5c9b828669174b2389e1` |
| Emulator | QEMU 11.1.0 (`qemu-system-i386`), its SeaBIOS |
| Guests | the installed disks of the earlier records (NT 3.1, NT 3.51, NT 4.0 SP1), each read through a fresh qcow2 overlay; the installed disks were not written. Logged on as Administrator |
| The sticks | the 64 MB FAT16 image (label `RDCUCLS`, `KNOWN.BIN`) and the 32 MB one (label `RDCUHOT`, `KNOWN.BIN`) of `docs/testing/rdcu-nt-class-shutdown.md`, fresh copies for each reading. `WRITE.BIN`: 204,923 random bytes |

Every import of the two programs and of `hltest.exe` is exported by NT 3.1, 3.5, 3.51 and 4.0 SP1 (`tests/guests/nt/checkexports.py` against each system's `KERNEL32.DLL`, `USER32.DLL`, `GDI32.DLL` and `ADVAPI32.DLL`, expanded from `I386\` of its install image).

## How it was read

`tests/guests/nt/helper/nthelper.py read`, three boots a reading, one processor, the driver polling:

1. **Boot 1,** the first stick attached. `lc inst boot`: the driver installed as a boot-start service from `rdcuusb.reg`'s values, as in the earlier records. `hl inst`: `rdcumon.exe` and `rdcuejct.exe` copied to `System32`, and `,rdcumon.exe` appended to Winlogon's `Userinit` value by the test program (`userinit,nddeagnt.exe` became `userinit,nddeagnt.exe,rdcumon.exe`). Restart.
2. **Boot 2.** Logon; the helper is started by it. `hl let 1`: every drive letter with the NT device it points at, read with `QueryDosDevice` (no drive is opened), and `rdcuejct /list`. `cl chk 1 L W` on the stick's letter. `start explorer /e,c:\` (NT 4.0) or `start winfile` (NT 3.x), the screen kept. The second stick added (`device_add`), a wait, `hl let 2`, `cl chk 5 L W` on its letter, `hl ej 3 L` (`rdcuejct L:`, its output and exit code, the letters again) with no wait between; where those letters still showed the ejected stick's, they were read again 10 seconds later (`hl let 31`; this and the like reading after `hl last 10`, `hl let 101`, were added to the scripts for the NT 3.51 readings). `device_del`, a wait of 15 seconds, and `WRITE.BIN` read from the stick's image on the host. The stick added again, `hl let 4`, `cl chk 7 L`. `device_del` with no eject, `hl let 6`. `hl ctl 8`: the two requests with bad buffers and slots. `hl noinit 9`: the `Userinit` entry taken out, for boot 3. `hl last 10 L`: `WRITE.BIN` copied to the first stick as `LAST.BIN` and `rdcuejct L:` at once, and the letters again (and 10 seconds later where the stick's letter was still there). Shutdown. On the host: `WRITE.BIN`, `LAST.BIN` and the volume's flags from the first stick's image.
3. **Boot 3,** no helper at logon. `hl let 11`; the drives listed again, the screen kept; `hl mon 12` (`start rdcumon`), a wait of 25 seconds, `hl let 13`; `rdcumon /show`, the window kept on the screen, Hide; `hl stop 14` (the helper told to end, as `rdcumon /restart` tells a running copy); the second stick added, `hl let 15`. Shutdown.

The machines are `lifecycle.py`'s: with UHCI a hub on root port 2, the keyboard on root port 1, the mouse and the first stick behind the hub, the second stick on hub port 3; with EHCI the three on root ports 1 to 3 and the second stick on port 4. NT 3.51 ran with `-cpu pentium,-apic` and `-icount shift=auto,sleep=on`, its waits three times as long.

A drive letter is counted as a USB slot's when it points at a partition of a disk other than disk 0 (the guests have one hard disk).

## The readings: the helper started at logon

"eq, eq": `fc /b` in the guest found no differences for `KNOWN.BIN` copied off the stick and for `WRITE.BIN` written to it.

| System | Controller | Letters after logon | First stick: read, write | Letters with the second stick in | Second stick: read, write | `rdcuejct` on it; letters then | Host: its `WRITE.BIN` after eject and pull | Plugged in again: letters; `WRITE.BIN` | Pulled without eject: letters | First stick: `LAST.BIN` written, `rdcuejct`, shutdown |
|---|---|---|---|---|---|---|---|---|---|---|
| NT 4.0 SP1 | UHCI | E: (CD D:) | eq, eq | E: F: (CD D:) | eq, eq | safe to remove, exit 0; then E: (CD D:) | the file written | E: F: (CD D:); eq | E: (CD D:) | safe to remove, exit 0; then none (CD D:); host: `WRITE.BIN` the file written, `LAST.BIN` the file written; flags 00, FFFF |
| NT 4.0 SP1 | EHCI | E: (CD D:) | eq, eq | E: F: (CD D:) | eq, eq | safe to remove, exit 0; then E: (CD D:) | the file written | E: F: (CD D:); eq | E: (CD D:) | safe to remove, exit 0; then none (CD D:); host: `WRITE.BIN` the file written, `LAST.BIN` the file written; flags 00, FFFF |
| NT 3.51 | UHCI | E: (CD D:) | eq, eq | E: F: (CD D:) | eq, eq | safe to remove, exit 0; then E: F: (CD D:); 30 s later E: (CD D:) | the file written | E: F: (CD D:); eq | E: (CD D:) | safe to remove, exit 0; then E: (CD D:); 30 s later none (CD D:); host: `WRITE.BIN` the file written, `LAST.BIN` the file written; flags 00, FFFF |
| NT 3.51 | EHCI | E: (CD D:) | eq, eq | E: F: (CD D:) | eq, eq | safe to remove, exit 0; then E: F: (CD D:); 30 s later E: (CD D:) | the file written | E: F: (CD D:); eq | E: (CD D:) | safe to remove, exit 0; then E: (CD D:); 30 s later none (CD D:); host: `WRITE.BIN` the file written, `LAST.BIN` the file written; flags 00, FFFF |
| NT 3.1 | UHCI | D: | eq, eq | D: E: | eq, eq | safe to remove, exit 0; then D: | the file written | D: E:; eq | D: | safe to remove, exit 0; then none; host: `WRITE.BIN` the file written, `LAST.BIN` the file written; flags 00, FFFF |
| NT 3.1 | EHCI | D: | eq, eq | D: E: | eq, eq | safe to remove, exit 0; then D: | the file written | D: E:; eq | D: | safe to remove, exit 0; then none; host: `WRITE.BIN` the file written, `LAST.BIN` the file written; flags 00, FFFF |

## The readings: without the helper

| System | Controller | Letters after logon, no helper | After the helper was started by hand | The helper told to end | Then the second stick plugged in: letters |
|---|---|---|---|---|---|
| NT 4.0 SP1 | UHCI | D: E: F: G: (CD H:) | E: (CD D:) | ended | E: (CD D:) |
| NT 4.0 SP1 | EHCI | D: E: F: G: (CD H:) | E: (CD D:) | ended | E: (CD D:) |
| NT 3.51 | UHCI | D: E: F: G: (CD H:) | E: (CD D:) | ended | E: (CD D:) |
| NT 3.51 | EHCI | D: E: F: G: (CD H:) | E: (CD D:) | ended | E: (CD D:) |
| NT 3.1 | UHCI | D: E: F: G: | D: | ended | D: |
| NT 3.1 | EHCI | D: E: F: G: | D: | ended | D: |

In the last column the second stick's slot has no letter: the helper had taken the slot's boot letter back, and nothing gives one once it has ended (design record 0007, section 2).

The helper's window, on NT 4.0 with UHCI (the screen kept): "USB driver: running", "Drive letters of USB disks: follow the disks", "slot 0: QEMU QEMU HARDDISK  ->  E:", "slot 1: empty" to "slot 3: empty", and its list: "started", "boot letters D: - G: of the USB slots taken back", "CD-ROM H: moved to D:", "E: given to disk slot 0".

## What the readings found beside the answer

- **Which letter a stick gets.** On NT 4.0 and NT 3.51 the helper's first act moved the CD drive from H: back to D:, so the stick, placed after the last local drive, was E: and the second stick F:. On NT 3.1, whose guest has no CD drive, the sticks were D: and E:. Started by hand in boot 3, the helper gave the first stick the letter it had in boot 2 (its remembered letter).
- **The shell's list of drives touches no drive,** so neither listing (with and without the helper) shows Windows' box; what the listings show is the letters: one for the stick with the helper, four for the slots without it (File Manager's drive bar on NT 3.1: a, c, d with the helper and a, c, d, e, f, g without). The box itself was read in `docs/testing/rdcu-nt-class-cores.md`, when a batch file looked at an empty slot's letter; with the helper there is no such letter to look at.
- **On NT 3.51 the letter goes a little after the eject.** In each NT 3.51 reading, after both ejects (the second stick's and `LAST.BIN`'s), the letters listed in the same step, at the instant `rdcuejct` had returned, still showed the ejected stick's letter, and the listing made 30 seconds later did not: the helper takes the letter back in its pass after the driver's change request completes, and under QEMU's instruction counting that pass had not yet run. `rdcuejct` had already said the stick could be removed, and the files compared on the host were whole. The first NT 3.51 readings, made before the scripts read the letters a second time, showed the same at the instant of the eject; they are not in the tables, which hold their repetitions.
- **One reading was made twice.** The first NT 4.0 EHCI reading did not log on in its first boot (the key sequence did not take while the host was also running this repository's build), so nothing was installed and it read nothing; it is not in the tables. The reading in the tables is its repetition.
- **An earlier trial** on NT 4.0 with UHCI, made with the helper's first build (its window class and mutex then named otherwise), read the same as the row in the tables; it is not counted.

## After the code review

A code review (static reading) found faults in the driver's slot and eject requests, the helper and `rdcuejct` (design record 0007, section 3, lists them and what changed; the storage core's part is rdc-usb-class-drivers' design record 0004, section 9). Read with the fixed build, emulator readings, each row one reading (single).

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/nt-helper`: `src/nt` as committed in `905eb5b`; the guest scripts as committed in `ee822b9` (`tests/guests/nt/helper/fixread.py`, `hl.cmd`, `hltest.c`) |
| rdc-usb-class-drivers | `cb2ee235a096d36d780052e248a607fe1d95b585` (its branch `wt/nt-helper-first`, kept for this record: the storage core's eject returning its flush result and a request run by the worker thread to read the slots), which `src/nt/class.commit` named then |
| rdc-usb-core | `fdc97bdcba3fe4500d354361dd5d56aad4db9045`, as above |
| The image read | `rdcuusb.sys`, 211,508 bytes, SHA-256 `c9818d3147b1765109da4b3ca0473afbe66d93be7f6c5f89146ad1b03bcc8e1f`; 69 imports, within its list |
| `rdcumon.exe`, `rdcuejct.exe` | 11,776 bytes, SHA-256 `3a2bcbb1d0b5e841569dd18016777adb8e369ea2263051ca1397dd0fbd6fa547`, 49 imports; 6,656 bytes, SHA-256 `5c58f5cf1104937d21531071e882d68cacb1270a5d6cd86d32c43fd572147ec9`, 17 imports |
| `hltest.exe` | 6,656 bytes, SHA-256 `2ece242980192d61f59a1aea0d21ffe1567e27aa22185cfdae36a4ffe577b557` |
| The sticks | the 64 MB stick of the readings above in the first slot; a 64 MB image with two primary FAT16 partitions of 32 MB, made by `fixread.py twopart`, plugged in while Windows ran |

`fixread.py read`, two boots: the install as above (the helper started at logon), then `hl state 21` (the driver's state request, and 100 `Sleep(1)` timed twice: about 100 ms with a 1 ms system clock, a second or more without), `hl let 22`; the two-partition stick plugged in, `hl let 23`, `WRITE.BIN` written to the second partition as `P2.BIN` and to the first as `P1.BIN`, the second partition's letter taken away (`DefineDosDevice`), `rdcuejct` on the first partition's letter at once, the stick pulled and both files and both volumes' flags read on the host; `rdcuejct C:` and `rdcuejct A:`; `hltest ejloop 0` started in the background (slot 0 ejected again and again) and the system shut down at once. With `RdcUsbDisableStorage` 1 the same without the stick, the letters read again 30 seconds later. NT 4.0 with Explorer, NT 3.51 with `-icount` as above.

| System | Controller, settings | State request; 100 x Sleep(1) | Letters after logon | Two-partition stick: letters; `rdcuejct` on the first with the second unlettered | Host: `P1.BIN`, `P2.BIN`; flags | `rdcuejct C:`; `rdcuejct A:` | Shutdown while ejecting |
|---|---|---|---|---|---|---|---|
| NT 4.0 SP1 | UHCI, defaults | port yes (2), polling yes, 4 slots; 203 ms, 203 ms | E: (C: D: CD) | F: (partition 1), G: (partition 2); "can now be removed safely", exit 0; F: and G: gone | both the file written; both 00, FFFF | "Drive C: is not a USB disk of this driver." exit 1; "Cannot tell which USB disk drive A: is" exit 1 | ended at "It is now safe to turn off your computer"; the driver's log: the slot ejected by the loop, "shutdown: ... the disks flushed", "controllers stopped" |
| NT 4.0 SP1 | UHCI, `RdcUsbUseInterrupts` 1, `RdcUsbDisableStorage` 1 | port no, polling no, 0 slots; 1562 ms, 1563 ms | A: C: D:, the same 30 s later | - | - | both refused as above; `/list`: "The USB driver serves no USB disks." | ended as above |
| NT 3.51 | EHCI, defaults | port yes (1), polling yes, 4 slots; 110 ms, 771 ms | E: (C: D: CD) | F:, G:; safe to remove, exit 0; F: and G: gone | both the file written; both 00, FFFF | "Cannot tell which USB disk drive C: is" exit 1; the same for A: | ended as above, with the same log lines |
| NT 3.51 | UHCI, `RdcUsbDisableStorage` 1 | port no, polling yes, 0 slots; 120 ms, 1002 ms | A: C: D:, the same 30 s later | - | - | both "Cannot tell", exit 1; `/list`: "The USB driver serves no USB disks." | ended as above |

What these readings say beside the table:

- **The 1 ms clock follows the driver's polling** (design record 0007, section 5): on NT 4.0, polled, 100 `Sleep(1)` took 203 ms with the helper running; with the interrupt connected (`USBNT_STATE_POLLING` clear) 1,562 ms, the default clock. On NT 3.51 the times under QEMU's instruction counting differ between two runs in the same step (110 and 771 ms; 120 and 1,002 ms) and say nothing either way; there only the state flag was read. The helper's window and list were not looked at; the measurement the maintainers' answer asks for (latency, copy time, idle processor time, on a quiet host) is owed.
- **On NT 3.51 C: has no SCSI address** (its disk driver answers no `IOCTL_SCSI_GET_ADDRESS`), so `rdcuejct C:` is refused there as a drive it cannot tell; before the fix, with one slot holding a disk, it would have been taken for that slot. On NT 4.0 C: is on the IDE port (SCSI port 0), not the driver's port 2, and is refused as not a USB disk. A: (the floppy) has no SCSI address on either.
- **The shutdown during ejects** shows that the shutdown ended with a program's ejects coming; Windows ends the logon's programs before it sends the drivers the shutdown notice, so the loop had most likely ended before the driver's shutdown began, and the race the fix closes (an eject admitted while the shutdown stops the worker thread) was not produced; the admission is read only in that it lets the ejects through and the shutdown end.

**Read again after dev was merged** (the same review's other fixes: the admission gate, the eject's flush result, the tree lock, the input queues; design record 0007, section 3, says how the two were joined). `wt/nt-helper` at `24a9d4f`; rdc-usb-class-drivers at `11a47ca390a53ed614bf5c33a8c067f14d3e4dcd`, the commit `src/nt/class.commit` names; `rdcuusb.sys` 219,224 bytes, SHA-256 `f3c840d9df4ed13d133ae423b2e9b4689621e46526b59e4d3382a715101c643b`, 69 imports; `rdcumon.exe` SHA-256 `a5e01e8c6d0ff03fce9f601465b1062eb309687c88aaed6c7b8a32298b4e6775`, `rdcuejct.exe` SHA-256 `b299831b64e40d84645bba588998ae12369fcb72f783481d5aee3d1675a0863a` (the same source as above, built again). The same `fixread.py read`, single readings:

| System | Controller, settings | State request; 100 x Sleep(1) | Two-partition stick | Host | `rdcuejct C:`; `A:` | Shutdown while ejecting |
|---|---|---|---|---|---|---|
| NT 4.0 SP1 | UHCI, defaults | port yes (2), polling yes; 203 ms, 203 ms | F:, G:; safe to remove, exit 0 | both files written; both 00, FFFF | not a USB disk; cannot tell | ended at "It is now safe to turn off your computer" |
| NT 4.0 SP1 | UHCI, `RdcUsbUseInterrupts` 1, `RdcUsbDisableStorage` 1 | port no, polling no; 1563 ms, 1563 ms; letters A: C: D:, the same 30 s later | - | - | refused as above; "serves no USB disks" | ended, the driver's log to "controllers stopped" |
| NT 3.51 | EHCI, defaults | port yes (1), polling yes; 100 ms, 140 ms | F:, G:; safe to remove, exit 0 | both files written; both 00, FFFF | cannot tell, both | ended at "It is now safe to turn off your computer"; the log as above |

And the lent keyboard once more on NT 4.0 with this image (`docs/testing/rdcu-nt-text-setup-keyboard.md`, "After the code review").

Not read after the code review: a failed flush (QEMU's `blkdebug` was tried on the host with an error injected on flush and did not fail the flush; no device that fails SYNCHRONIZE CACHE was at hand), so "NOT safe to remove" was not seen; a write-protected or empty slot ejected through a letter; `/f`; an eject while the shutdown is in the driver; NT 3.1; a multiprocessor kernel.

## Not read

Real machines. NT 3.5. OHCI and xHCI with the helper. An ordinary user's logon: whether such a user may redefine drive letters, lock a removable volume and write `HKLM\Software\RdcUsb\Letters`. `rdcuejct` on a drive with open files (its refusal and `/f`) and `rdcuejct /slot N`. A disk with more than two partitions; a USB CD drive; more than two sticks. `RdcUsbDriveLetters`, `RdcUsbLettersAfterLast` and `RdcUsbCompactBootLetters` at 0. A second logon while a helper runs; a logoff. The broadcast to the programs (that Explorer's open window follows a letter that comes or goes) beyond the lists kept on the screens. How long after a plug the letter is there, more finely than the reading's wait.
