# Base images for the EHCI driver's readings: 98 SE with no NUSB, and 2000 SP3

Design record 0015, section 9.2, needs two guests no installed image provides: Windows 98 SE with no USB 2.0 stack, and Windows 2000 SP3 or earlier. This record says how each base image was made, what it is, and what its smoke start showed. Emulator readings, single. Nothing of this project's drivers was installed; `rdcuehci.sys` waits for the EHCI branch.

The scripts are in `tests/guests/bases/` (`baseimg.py`, its README) as committed with this record. Each image is named by its role; where it is kept is the user's own.

## Media

| Medium | SHA-256 |
|---|---|
| `win9x/win98se-4.10.2222.iso` (`docs/references/README.md`) | `c048c31e414e3fe4fec1cdbba42c62452f7df5e9f3afd62464823de4def7f584` |
| `win2k/win2k-pro-sp3-oem.iso` (`test-plan.md`); its `I386\SETUPP.INI` reads `Pid=51873OEM` | `f6d880e6447933d224061897503055f5a6345ca3507f3b9f4c7ba2f6aa6fc2a5` |

Product keys came from the user's key file alone, typed into Setup by `baseimg.py typekey` and never printed, logged or kept (`tests/guests/bases/README.md`, "The product key").

## The 98 SE base: made

The base `w98se-nonusb.qcow2`, qcow2, 2 GiB virtual, read-only; SHA-256 `4fe54dfbb5df04cf8f3968e4a68a8279a503840b9df7f5c424ef1513d6e1c3c9`.

| Item | What was done |
|---|---|
| Machine | `vm9x.py`'s: `-machine pc -cpu pentium3 -m 256`, standard VGA, no network, no USB controller while installing |
| Disk | `baseimg.py disk98`: 2048 MiB raw, the BIOS geometry 520 cylinders, 128 heads, 63 sectors; one active FAT16 partition (type 06h) from sector 63, 32 KB clusters, holding the CD's `win98` folder (101 files) as `C:\WIN98` |
| Setup | `baseimg.py floppy98` from the CD's boot floppy: `FDISK /MBR`, `SMARTDRV`, `C:\WIN98\SETUP.EXE A:\MSBATCH.INF /IS /IE /IM`, the batch file with no key (Typical, `C:\WINDOWS`, no startup disk, no network setup, user and organisation `RDC`). Booted once from the floppy (`-boot once=a,order=c`) |
| Pages Setup still showed | At the first start from the disk: user information (Enter), licence (Alt+A, Enter), the key (`typekey`, Enter), Finish; after hardware detection, a logon box (Enter, no password; not shown again); a monitor wizard (Enter, the floppy search cleared); the Welcome screen (its box cleared, closed) |
| Restarts | Each restart the guest made itself stopped at the Windows logo: the CPU in real mode waiting for the BIOS tick count at 0040:006C, which never changed; the PIC had IRQ 0 pending and unmasked, interrupts were on, and the local APIC's LINT0 was masked (its value after reset), where after a cold start it was ExtINT. A QEMU reset did the same. Each such start was a quit and a cold start |
| PCI bus | Windows had found no PCI bus: every device was a root device and the Plug and Play BIOS node had a problem. Added by hand: Add New Hardware, System devices, (Standard system devices), PCI bus; each device's wizard answered (host bridge, ISA bridge, IDE controller, VGA, power management controller), No at each restart question, then shut down and started cold twice, the second start with no wizard and no question |
| Scrub | `baseimg.py scrub` with the guest shut down: 53,272 free clusters and the slack of 2,692 files zeroed. Every file and directory and everything before the data area compared equal before and after (a first scrub, checked so). `keycheck`: the key appears 2 times, both in `\WINDOWS\SYSTEM.DAT`, where Windows keeps it |
| Source files | `C:\WIN98` stays: Windows finds its own driver files there without its CD |

## The 98 SE base: smoke start

On a qcow2 overlay of the base, with the ICH9 set (`ich9-usb-ehci1` at 00:1D.7, `ich9-usb-uhci1` to `uhci3` at 00:1D.0 to 1D.2 as its companions), the CD, and a medium of `tests/guests/rdcu-9x/guest`:

- Windows offered its wizard for each "Standard Universal PCI to USB Host Controller", found `C:\WINDOWS\INF\USB.INF` and installed it from its own files, and offered "PCI Universal Serial Bus" (the EHCI), which was cancelled: no driver for it.
- `RDSNAP.BAT` on COM1, the configuration manager's nodes: the three UHCI controllers (`PCI\VEN_8086&DEV_2934`, `2935`, `2936`) and their three `USB\ROOT_HUB` nodes started (status `DN_STARTED` set), problem 0. The EHCI had no node. The VGA had problem 12 (the standard VGA's resources), as installed.
- A `usb-kbd` plugged on the EHCI's port 1 (QEMU listed it on that bus) produced no HID node and no wizard in that start, and the token typed on it did not arrive on COM1.

### The smoke start read again

A new overlay of the same base (SHA-256 checked first: it begins `4fe54dfb` and ends `c3c9`), the same ICH9 set, the CD and the medium. Three starts, the guest shut down by Windows each time (QEMU ended, so the next start was cold):

1. **First start.** The wizard for each of the three UHCI controllers as above (Enter through "search", no location, `C:\WINDOWS\INF\USB.INF`, Finish); the EHCI's wizard cancelled (Esc); Windows showed one more "New Hardware Found" balloon, then the desktop. Shut down.
2. **Cold start.** The EHCI's wizard came again (cancelled). `RDSNAP.BAT` on COM1: the three UHCI nodes and their `USB\ROOT_HUB` nodes present, no EHCI node. The restart after the UHCI install is therefore not what the token needed.
3. **The keyboard.** `plug kbd` as `vm9x.py` makes it gave `usb_version = 2`: QEMU's `usb-kbd` is then a high-speed device (`info usb`: 480 Mb/s), and a high-speed device on the EHCI's port is not routed to a UHCI companion. With no EHCI driver nothing reads it, so no wizard and no token can come. With `usb_version=1` (12 Mb/s) added at that point, hot plugged on port 1 and again on port 3, Windows still showed nothing and `RDSNAP.BAT` listed no device under `Enum\USB`. The same keyboard (`usb_version=1`, `bus=xh.0`, `port=1`) given on QEMU's command line at the third, cold start was found at once: the HID wizard (found `C:\WINDOWS\INF\HIDDEV.INF`, installed with the CD-ROM drive ticked and the location cleared), then the EHCI's wizard again (cancelled). `Enum\USB` then held `VID_0627&PID_0001` and `Enum\HID` its HID device. The keyboard alone (`ukeys`, `utype`) opened Run and ran `RDKBD.BAT K123456`: `RD KBD K123456` arrived on COM1.

What the smoke start shows, as an emulator reading, single: on this base Windows' own UHCI driver runs the three companions with the EHCI left without a driver; a full-speed keyboard present at a cold start is enumerated through its companion and works; a hot plug of that keyboard onto the EHCI's ports was not seen in this start (whether the cause is Windows' UHCI driver or QEMU's routing is unread and not pursued). A reading that needs a keyboard should start QEMU with the keyboard on its command line, full speed (`usb_version=1`), and not rely on `vm9x.py plug kbd`, which makes a high-speed one.

The overlay and the medium folder were deleted afterwards. Kept in the guest work folder: the three serial logs, QEMU's output and command lines, and the screendumps the text above reads (the first UHCI wizard's last page, the EHCI wizard twice, the HID wizard's start and last page, the desktop after the token).

## The 2000 SP3 base: first attempt, not made

Setup ran with `WINNT.SIF` on the floppy, on `run_rdcu.py`'s profile `2000` (`-machine pc,acpi=off -cpu pentium3,-apic -m 512`, Cirrus VGA) and a 4 GiB disk: text mode read the answer file but asked for the partition and the file system (FAT, then FAT32), copied its files and restarted; GUI mode installed its devices and stopped at the key page. Setup refused, as "The Product ID you entered is not valid", the key file's row for this CD (the same key as its rows for the first release and SP1) and its row for SP4, each typed into five empty boxes (the boxes read by their pixels as holding text before Next). The media is OEM (`Pid=51873OEM`); no key in the key file was accepted, and none other was used. Setup was stopped there and its disk deleted.

## The 2000 SP3 base: made

After that attempt the key file's row for this CD was given an OEM key (maintainers). The base `w2k-sp3.qcow2`, qcow2, 4 GiB virtual, 682,491,904 bytes, read-only; SHA-256 `48b7a4c3dcc327a28b410d799de1d7dd221d485ed9e687121c3bac9732cc677c`.

| Item | What was done |
|---|---|
| Machine | `baseimg.py`'s `2000`: `-machine pc,acpi=off -cpu pentium3,-apic -m 512`, Cirrus VGA, no network, no USB controller while installing |
| Disk | A raw 4 GiB disk, empty; Setup partitioned it (Enter on the unpartitioned space) and formatted it FAT32 (Down, Enter at the file system list, Enter at the 2048 MB notice) |
| Setup | `baseimg.py floppy2k` (`WINNT.SIF`), booted once from the CD (`--boot once=d`), the floppy still attached. Text mode copied its files and restarted by itself; GUI mode installed its devices, then showed the message that a Setup parameter is missing (Enter) and the key page with five empty boxes. `typekey` typed 25 characters, Enter: accepted at the first try, no `--clear`. Networking, final tasks and the restart followed with no further question |
| First start from the disk | "User Interface Failure: the Logon User Interface DLL msgina.dll failed to load", a Restart button. Restart (a click) brought the logon box (Administrator, no password: Enter), then the desktop with "Getting Started", its "Show this screen at startup" box cleared and the window closed. The same message came again at the first start of the smoke start below, and Restart again cleared it. Cause not looked into (emulator, single; question 235) |
| Shutdown | Shut Down from the desktop: "It is now safe to turn off your computer"; QEMU quit |
| Scrub | `baseimg.py scrub`: 683,359 free clusters and the slack of 6,091 files zeroed. `keycheck`: the key appears 0 times (2000 keeps it in a form the check does not match) |
| Source files | None kept on the disk: Windows asks its CD for a driver it does not already hold |

## The 2000 SP3 base: smoke start

On a qcow2 overlay of the base, with the ICH9 set, the CD, and a medium of `tests/guests/rdcu-nt/guest` (`start --system 2000 --ich9 --cdrom ... --medium ...`):

- After the Restart of the msgina message and the logon, one Found New Hardware wizard: "Universal Serial Bus (USB) Controller", the EHCI. Search with the floppy box cleared and the CD box set found no driver; "Skip driver installation" chosen (question 236). The three UHCI controllers were installed by Windows with no wizard.
- `RINFO.VBS pnp` on COM1 (`cscript //nologo D:\RINFO.VBS pnp > COM1`, from Start, Run): three `uhcd` "Standard Universal PCI to USB Host Controller" nodes and three `usbhub` "USB Root Hub" nodes, code 0; the EHCI (`PCI\VEN_8086&DEV_293A...`) as "Universal Serial Bus (USB) Controller", code 28 (no driver), no service. The one other non-zero code is `NtApm` (22, the legacy interface node). Nothing else of the 63 lines had a problem.
- A `usb-kbd` plugged on the EHCI (`vm9x.py plug kbd`): QEMU's `info usb` listed it at 480 Mb/s on port 1, and Windows showed no wizard in 30 s: with no EHCI driver nothing of it reaches the guest, as in the 98 SE smoke start. The token on a USB keyboard was therefore not typed; that waits for the EHCI driver.

The logs kept, in the setup work folder: `serial-setup.log`, `serial-smoke.log` (the 63 lines above), each start's `cmdline-*.txt` and `qemu-*.out`.

## The 2000 SP3 base: the msgina message looked into

Question 235 (b), looked for because 2000's restart in the readings of `rdcuehci-release-readings.md` depended on it: there the message stood through 5 Restarts. Nothing was written to the base: the files were read from a raw copy of it, deleted after, and every start was on a new qcow2 overlay, deleted after. Emulator readings; each line of the table is a count of single starts.

- **The files.** Every PE image in the copy's `WINNT\system32` (1,122) and `WINNT\system32\drivers` (124) has a correct PE checksum; every DLL that `msgina.dll` imports, directly or through another, resolves to a file in `system32` (22 files); `Winlogon` names no `GinaDLL`; the System and Application event logs hold no entry about it. File damage is not what these show; other causes are not excluded by them.
- **The starts.** The base with no USB controller and no medium, `baseimg.py`'s 2000 machine, QEMU 11.1.0 under TCG, each start's screen read at about 45 and 90 s (at about 40, 80 and 120 s on the second machine) as the Log On box or the "User Interface Failure" box. Once up, neither changed between the screendumps of a start.

| Where the guest ran | Change to the machine | Starts | With the message |
|---|---|---|---|
| Main build machine, no other guest of this reading | none | 1 | 0 |
| The same | `-rtc base=` a fixed date | 1 | 1 |
| The same | `-m 256` | 1 | 0 |
| The same | `-cpu pentium2` | 1 | 0 |
| The same | `-icount shift=auto` | 1 | 0 |
| Main build machine, two guests of this reading at once | none | 4 | 4 |
| The same | `-rtc base=` fixed at three different dates | 10 | 5 |
| Second build machine, other guests running (7 or 8 counted at the end of each of the last three starts) | none | 2 | 2 |
| The same | `-icount shift=auto` | 1 | 1 |
| The same | `-icount shift=0,sleep=off` | 1 | not read: still at "Starting Windows" at 120 s |

- **What they show.** The message comes and goes with the same machine and the same clock: a fixed date alone does not decide it, and the checks of the files found no damage. It came at 1 of 5 starts with no other guest of this reading, at 4 of 4 with two at once, and at 3 of 3 on the second machine with other guests running. That it follows the load of the host (a time limit in the logon's start that a slow guest misses) is inferred from those counts, not shown; the counts are small. `-icount shift=auto` did not remove it on the loaded machine (1 start).
- **What is taken.** The base is kept as made and readings answer the message as question 235 (a) has it; a reading that needs 2000's restart runs with no other guest of its own on a machine with spare capacity, and counts the Restarts. No change is made to `baseimg.py`'s 2000 machine. Not read: more starts of each kind, run alone, to test the inference, and `-icount shift=0,sleep=off` given time to reach the logon.

## Questions

Numbered from 230; each decided under the maintainers' standing instruction (maintainers: "If agent raises a question or you need to make a decision, you may take the recommended option and consult [an independent review] with it."), the review pending. The words in brackets stand in for a name in the instruction as given.

230. **The base images have no USB controller while installing.** (a) None: the controllers are attached by each reading, Windows' own UHCI driver installed on its overlay at its first start. (b) The ICH9 set attached while installing, so that the base already holds the companions' driver. Recommended: (a), as xHCI98's and the other bases were installed; a reading then starts from a system that has never seen the EHCI. Taken: (a).
231. **The 98 SE base keeps `C:\WIN98`.** (a) Kept, so that Windows installs its own drivers without its CD. (b) Removed, Setup's source path then the CD. Recommended: (a). Taken: (a).
232. **The 98 SE base's PCI bus added by hand.** (a) The PCI bus node added from Windows' own list, as the Windows 95 bases of the RDC repositories were made. (b) The Plug and Play BIOS node's driver replaced by the PCI bus. (c) ACPI. Recommended: (a). Taken: (a).
233. **The 2000 base's file system.** (a) FAT32, readable on the host by the scripts. (b) NTFS. Recommended: (a). Taken: (a), for the attempt above and for the base made.
234. **How the smoke start's keyboard is attached.** (a) On QEMU's command line, full speed (`usb_version=1`), present at the cold start. (b) Hot plugged with `vm9x.py plug kbd`, which makes a high-speed keyboard that no companion can serve. (c) `vm9x.py` changed to make a full-speed keyboard. Recommended: (a) for these readings now; (c) is a change to a tool another record owns. Taken: (a). Whether 98 SE's UHCI driver sees a full-speed hot plug on a companion port is left unread.
235. **The 2000 base's first-start message.** The first start of the installed system, and the first start of an overlay, showed "The Logon User Interface DLL msgina.dll failed to load"; Restart cleared it each time. (a) The base kept as made, the message answered by each reading's script (a click on Restart). (b) The cause looked for before any reading uses the base. Recommended: (a) now, (b) if a reading's cold start depends on it. Taken: (a). Since: (b) looked for ("The 2000 SP3 base: the msgina message looked into"): no damaged file found, the message coming at some starts and not others of the same machine; the cause is not shown; (a) stands.
236. **The 2000 base's EHCI wizard.** The EHCI's Found New Hardware wizard has to be answered at an overlay's first logon. (a) Skip driver installation, the node staying at code 28. (b) Disable the device (code 22 afterwards). Recommended: (a), the state the EHCI driver's installation starts from. Taken: (a).
