# A USB keyboard during Windows NT's text-mode Setup: first readings

Code removed: the code this record is about, `src/nt` (`rdcuusb.sys`, with `rdculog.exe`, `rdcumon.exe` and `rdcuejct.exe`), is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired the NT 3.1 to 4.0 host, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve those systems on rdc-winwdm. The record stays as history; the code is in this repository's history.

What was read of the keys `rdcuusb.sys` lends to the class connection of the PS/2 keyboard's port (design record 0008; roadmap question 66): the search on installed systems of NT 3.1, 3.5, 3.51 and 4.0, with the keyboard port drivers of their service packs; the switch; and text-mode Setup of NT 4.0 and NT 3.51 with the driver given on a driver disk. Every reading here is an emulator reading, in QEMU; nothing here was read on a real machine. Each row of the tables is one reading (single) unless it says otherwise. Roadmap tasks 15.5 and 15.2 are not ticked by it.

## Answer

- **The search finds the connection on every system read, at the same place.** With the driver started after the keyboard class driver (a demand start after logon, the state text-mode Setup is in), a line typed on the USB keyboard alone arrived in the command prompt on NT 3.1, NT 3.5, NT 3.51 and NT 4.0 SP1, and with i8042prt.sys of NT 3.1 SP3, NT 3.5 SP3, NT 3.51 SP5, NT 4.0 SP3 and NT 4.0 SP6a (the last with SP6a's `kbdclass.sys` too) in place of the system's own. In each, the driver's log names the port whose connection it found and where: at offset 24 of i8042prt's device extension, the extension being 688 bytes on NT 3.1, 3.5 and 3.51 (their own drivers and NT 3.1 SP3's and 3.5 SP3's), 696 with NT 3.51 SP5's and on NT 4.0 SP1, and 736 with NT 4.0 SP3's and SP6a's. No offset is assumed by the code; the table records what the scan found.
- **On NT 4.0 the port driver is found through its driver object** (`\Driver\i8042prt`, the log says "the class driver of i8042prt"); **on NT 3.1, 3.5 and 3.51 by the port's name** (`\Device\KeyboardPort0`), since their kernels export no `ObReferenceObjectByName` (design record 0008, section 3).
- **The first USB key is not delivered:** it is what starts the search. The readings send a Shift first.
- **The switch works.** With `RdcUsbLendKeyboard` 0 on NT 4.0 the same reading typed nothing: no line arrived, the log has no line about a class driver, and Windows ran on and shut down.
- **Text-mode Setup of NT 4.0 (from its CD) and of NT 3.51 (from its boot floppies and CD) was answered from the USB keyboard alone from the moment Setup had loaded the driver, to its restart.** The driver was given at the mass storage list ("S", "Other", the driver disk, its one entry). From the screen on which Setup then listed "RDC USB driver - Windows NT 3.1 to 4.0", every key went to the USB keyboard: on NT 4.0 21 keys (a Shift, an Enter, C, eleven Page Downs through the licence, F8, and six more Enters: the hardware list, the partition, the file system, the directory, the disk examination, the restart); on NT 3.51 11 keys (a Shift, C, nine Enters, two of them at Setup's requests for a floppy and for the driver disk), read twice. Setup created the partition, formatted it, copied its files and restarted.
- **The system Setup installed starts with the driver,** as the service Setup made from the driver disk: at its first start the driver's log came through COM1 (the reading's driver disk set `RdcUsbDebugPort`, so the `Parameters` values of `TXTSETUP.OEM` were written), it set the keyboard class driver's `ConnectMultiplePorts` to 1 ("was 0"), and the class drivers, which start after it, connected to its keyboard and pointer ports. On NT 4.0 Enter on the USB keyboard at GUI-mode Setup's first page ("Next") moved it to "Preparing for Installation". On NT 3.51 the letters u, s, b typed on the USB keyboard appeared in the name box of GUI-mode Setup's first dialog (second reading).
- **A limit of the emulator:** QEMU's firmware emulates no PS/2 keyboard from a USB one, so the keys before the driver was loaded (Setup's first screens, "S", the walk to "Other", the Enters that load the driver) were sent to QEMU's PS/2 keyboard. "A USB-only keyboard" is true of these readings from the driver's load on. QEMU's machine has a keyboard controller, which the feature needs (design record 0008, section 6).
- **During Setup the driver logs nothing:** Setup loads it before the values of the driver disk are in the registry, so `RdcUsbDebugPort` was 0 there. That it lent its keys there is read from Setup answering the USB keyboard, which nothing else in that Setup drives; on which path (the driver object `\Driver\setupdd` seen or not) was not read.

## What was read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/nt-helper`: `src/nt` as committed in `1bda8d2`; the guest scripts of `tests/guests/nt/setupkbd` as they stand in `34a026a` (the Setup readings were made with `setupkbd.py` while that commit's changes to it were being made) |
| rdc-usb-core, rdc-usb-class-drivers | the sibling checkouts at `fdc97bdcba3fe4500d354361dd5d56aad4db9045` and `ada271b9e9dca5e0ba65d5416cb4d54ef0a67eba`, the commits `src/nt/core.commit` and `class.commit` name |
| The image read | `rdcuusb.sys`, 209,832 bytes, SHA-256 `542acba4167416af83fa2b522c0444320fbd0dcb4de63e85d85fccdd61b723ec`; 68 imports, within its list; the file `docs/testing/rdcu-nt-letter-helper.md` read |
| The driver disk | a 1.44 MB FAT12 image made by `setupkbd.py disk` from `src/nt/TXTSETUP.OEM` (SHA-256 `9ba87cf916e4156905fe7fbc12235a9a005bc893bbdca292dd700d14479855af`) with one value changed for the reading, `RdcUsbDebugPort` 3f8 (the file on the disk: SHA-256 `9dbdd490635a159146eeeb00d4cee5d10cd273350455cf15d94e64be0db51571`), `src/nt/rdcuusb.tag` and the image above |
| Test programs | `ntsvc.exe` and `rdculog.exe`, as `docs/testing/rdcu-nt-letter-helper.md` lists them |
| Emulator | QEMU 11.1.0 (`qemu-system-i386`), its SeaBIOS; `-machine pc` |
| Installed guests | the installed disks of the earlier records (NT 3.1, NT 3.5, NT 3.51, NT 4.0 SP1), each read through a fresh qcow2 overlay |
| Setup media | NT 4.0 Workstation with Service Pack 1, CD, SHA-256 `4b397a3d60cab870d0b27c4fe2fe1f2942343cda5494733dfd268ae0d3695f42`; NT 3.51 Workstation, CD, SHA-256 `b9d0e8417c1f502d1de22c249401b593be2a7fe59524b27a624dfa8dedaa099c`, and its three setup floppies (`docs/references/README.md`, "Install media"); an empty 500 MB disk. Neither Setup asked for a product key in the part read |
| The service packs' drivers | expanded from the archives `docs/references/README.md` lists; the table below gives each file's size and SHA-256 |

## The search on installed systems

`tests/guests/nt/setupkbd/lent.py read`: with a service pack's driver, a first boot in which `SWAP.CMD` copies it over the system's own in `System32\drivers`, and a restart; then `lc inst demand` (the driver installed as a demand-start service, no value written but the log's), `lc start` (`net start rdcuusb`), a wait, a Shift on the USB keyboard, a wait, the line `echo USBkbd_lent>a:\lent.txt` typed on the USB keyboard alone (QMP `input-send-event` to the display head the `usb-kbd` is bound to), the file read from the floppy image, `rdculog` to a file, shutdown. UHCI; the keyboard on root port 1. The keyboard class driver had connected to i8042prt's port at the system's start and does not connect to the driver's, created afterwards.

| System | Port driver read | Line typed on the USB keyboard | Found through | i8042prt's extension, bytes | The connection's offset |
|---|---|---|---|---|---|
| NT 3.1 | its own | arrived | the port's name, `\Device\KeyboardPort0` | 688 | 24 |
| NT 3.1 | NT 3.1 SP3's i8042prt.sys | arrived | the port's name, `\Device\KeyboardPort0` | 688 | 24 |
| NT 3.5 | its own | arrived | the port's name, `\Device\KeyboardPort0` | 688 | 24 |
| NT 3.5 | NT 3.5 SP3's i8042prt.sys | arrived | the port's name, `\Device\KeyboardPort0` | 688 | 24 |
| NT 3.51 | its own | arrived | the port's name, `\Device\KeyboardPort0` | 688 | 24 |
| NT 3.51 | NT 3.51 SP5's i8042prt.sys | arrived | the port's name, `\Device\KeyboardPort0` | 696 | 24 |
| NT 4.0 SP1 | its own | arrived | the driver object `\Driver\i8042prt` | 696 | 24 |
| NT 4.0 SP1 | NT 4.0 SP3's i8042prt.sys | arrived | the driver object `\Driver\i8042prt` | 736 | 24 |
| NT 4.0 SP1 | NT 4.0 SP6a's i8042prt.sys and kbdclass.sys | arrived | the driver object `\Driver\i8042prt` | 736 | 24 |
| NT 4.0 SP1 | its own, `RdcUsbLendKeyboard` 0 | did not arrive | - | nothing looked for | - |

The swapped files: NT 3.1 SP3 `i8042prt.sys`, 35,284 bytes, SHA-256 `f6a977a705c1fd465eb9d98f60fd31be83c815ab795404c0c0e4bde37d886274`; NT 3.5 SP3 `i8042prt.sys`, 25,808 bytes, SHA-256 `8e61b3c51a06e616f70730b46e5f47c0c8564167fea604fc493896e813fb1cf8`; NT 3.51 SP5 `i8042prt.sys`, 24,048 bytes, SHA-256 `4ccbea818cd0ca79453a384e4488aaf6c26db008c0d7194ca717f79b9c016a1d`; NT 4.0 SP3 `i8042prt.sys`, 29,744 bytes, SHA-256 `b829984b2090c8b14e82b377f2f7af6051b7ded4efacd135e2d36a7d0a51487c`; NT 4.0 SP6a `i8042prt.sys`, 29,680 bytes, SHA-256 `851985a9bbaf4d341475065dddd9f3b9328bf357f31ad971576d9a631125ef00`; NT 4.0 SP6a `kbdclass.sys`, 9,392 bytes, SHA-256 `f64c695e345d064ecfd5b8fe442df46971de259265661ac452c95cd4a262630f`.

The log's two lines, as on NT 4.0 SP1: "keyboard: no class driver on our port, USB keys go to the class driver of i8042prt" and "keyboard: that port's extension is 696 bytes, the connection at offset 24".

## Text-mode Setup

`tests/guests/nt/setupkbd/setupkbd.py run`, then `first`: QEMU with a UHCI controller (`piix3-usb-uhci`) and a `usb-kbd` on its root port 1, an empty disk on IDE, the CD on IDE; NT 4.0 booted from its CD, NT 3.51 from its first setup floppy (with `-cpu pentium,-apic` and `-icount`, as its installed guest). The script reads each screen from VGA text memory and keeps it as text and PNG, and writes each key with the keyboard it went to.

| System | Keys on the PS/2 keyboard, before the driver was loaded | Keys on the USB keyboard, after | Text-mode Setup | First start of the installed system |
|---|---|---|---|---|
| NT 4.0 SP1 | 45: Enter at "Welcome to Setup", S, 40 Downs and Enter to "Other", Enter with the driver disk in, Enter on its entry | 21 (above) | completed: "This portion of Setup has completed successfully"; the guest restarted on the Enter sent to the USB keyboard | the driver's log on COM1: UHCI found, "SCSI port 2 created, 4 slot(s)", "kbdclass: ConnectMultiplePorts set to 1 (was 0)", "keyboard port 0, pointer port 0", the USB keyboard configured, "pointer class driver connected", "keyboard class driver connected"; Enter on the USB keyboard moved GUI-mode Setup from its first page to "Preparing for Installation". Stopped there |
| NT 3.51, first reading | 49: the same, with C for Custom Setup and Enters at the requests for setup disks 2 and 3 | 11 (above) | completed; restarted on the USB keyboard's Enter | the driver's log on COM1 as NT 4.0's ("SCSI port 1"); GUI-mode Setup at its name dialog; Enter on the USB keyboard changed nothing there (the dialog wants a name) |
| NT 3.51, second reading | 49 | 11 | completed; restarted on the USB keyboard's Enter | the driver's log on COM1 as before; "usb" typed on the USB keyboard appeared in the name box of GUI-mode Setup's first dialog. Stopped there |

On both systems the driver disk's entry appeared in Setup's list of mass storage devices at once after it was chosen, beside "IDE CD-ROM (ATAPI 1.2)/PCI IDE Controller". NT 3.51's Setup asked for the driver disk again while copying ("Please insert the disk labeled RDC USB driver disk - Windows NT 3.1 to 4.0"), answered from the USB keyboard; NT 4.0's did not ask, the disk still being in the drive. In the first start's log on NT 4.0 the driver's opening lines appear twice (to "keyboard class driver connected" each time), both times with "ConnectMultiplePorts set to 1 (was 0)"; why that first start runs the driver's entry twice was not looked into.

## The normal case

A boot-start install, where the keyboard class driver connects to the driver's own port, is read in `docs/testing/rdcu-nt-letter-helper.md` with the same image: its logs hold no line about another port's class driver.

## After the code review

A code review (static reading) found that the lent class device and its port were kept as bare pointers; since then they are referenced while lent (design record 0008, section 5). Read once more with that build (`rdcuusb.sys` of `docs/testing/rdcu-nt-letter-helper.md`, "After the code review": 211,508 bytes, SHA-256 `c9818d3147b1765109da4b3ca0473afbe66d93be7f6c5f89146ad1b03bcc8e1f`), single emulator reading, `lent.py read` as above on NT 4.0 SP1 with its own i8042prt.sys, UHCI: the line typed on the USB keyboard alone arrived, and the log gave "the class driver of i8042prt", "that port's extension is 696 bytes, the connection at offset 24", as before. Read again, once, after dev was merged (the lent connection then on the input queue of record 0006, section 11.10; `rdcuusb.sys` 219,224 bytes, SHA-256 `f3c840d9df4ed13d133ae423b2e9b4689621e46526b59e4d3382a715101c643b`, `wt/nt-helper` at `24a9d4f`): the line arrived, the same two log lines. The multiprocessor case the same review raised is judged in the record (section 5) and not read: no multiprocessor kernel was read.

## Not read

A real machine, where it is the firmware's emulation that ends when the driver takes the controller. Setup of NT 3.1 and NT 3.5. EHCI, OHCI and xHCI in Setup. A machine with no keyboard controller, where there is nothing to lend to. A port driver other than i8042prt. A multiprocessor kernel. GUI-mode Setup beyond the pages named, and so a whole installation; whether the installed system then works as a boot-start install does (its drive letters, its helper) was not read after Setup. The indicators during Setup. The service packs' kernels: only their keyboard drivers were put into the base systems; their kernels' exports were read from the files (design record 0008, section 3). What the driver logs during Setup (it cannot log there).
