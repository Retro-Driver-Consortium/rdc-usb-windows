# The exit matrix of Phases 2 and 3: the package on 98 SE to 7

The exits of Phases 2 and 3 (`roadmap.md`), read once on each 32-bit system of parity: this project's package, built from `dev`, installed by its own installer on Windows 98 SE with NUSB, Windows 98 SE without NUSB, Windows ME, Windows 2000 SP4, Windows XP SP3, Windows Vista SP2 and Windows 7 SP1, each in a QEMU guest on `qemu-xhci`; on root ports a HID keyboard and mouse, a Bulk-Only stick and a composite audio device, a copy to the stick cut by an unplug, and the controller disabled, enabled, removed and found again; behind a hub the same devices, the hub's entry, the property pages, the stick moved to a root port; and a cold start with the hub and its devices plugged. The rig is `tests/guests/matrix/`, one command (`run_matrix.py all`). Every reading here is an emulator reading, in QEMU under TCG, and each is single: each system was read once with the scripts as they stood when its reading started. Nothing was read on a real machine. Windows 8.1 was not read (it is not a system of these exits).

## Answer

1. **The install and the driver's start held on every system.** `RDCUINST.EXE /yes` ended with exit code 3 (done, a restart asked) on all seven readings, and after the cold start the controller ("USB 3 Controller (Red Hat QEMU xHCI) (RDC)") and the root hub ("USB 3 Root Hub (RDC)") were in the tree with problem 0, `rdcuxhci.sys` in place. On ME the start after the install raised a Windows error once (item 6).
2. **Phase 2's exit, on root ports:** the HID keyboard and the Bulk-Only stick worked on every system, and the composite audio device was enumerated, split into its function and started, problem 0, on every system, no audio stream being read (the stick on 98 SE through NUSB 3.3's storage driver, on the image without NUSB through the storage driver that image still carries, item 7); the mouse was the active pointer and moved it on 2000 to 7 (on 98 SE the first motion changed nothing on the screen, the later ones did). Disable, enable, remove and rescan of the controller left the stick, keyboard and mouse working on 98 SE (both images), 2000 and XP; on Vista and 7, as with xHCI98 3.6.0.0 (`e0-xhci98-3.6.0.0-baseline.md`), the rescan installed the controller again and left it waiting for a restart (problem 1, `DN_NEED_RESTART`), and after the next start (phase 3) the controller and every device worked. On 2000 to 7 Windows refused the disable twice, as with xHCI98, and took it with the stick and the HID devices unplugged. ME: the keyboard, the mouse (207 pixels) and the stick worked on root ports, the composite device enumerated and started, and disable, enable, remove and rescan (each CR 0) left the stick, keyboard and mouse working.
3. **The cut copy (task 2.6):** with the stick unplugged two seconds into four copies of 32 MiB, the copies still running on XP, Vista and 7 ended with errors ("The specified network resource or device is no longer available", "The system cannot find the file specified"), the system went on, and the stick plugged again was written and compared. On 2000 the four copies had ended in Windows' cache before the unplug. 98 SE and ME raised one system message after another ("Disk Write Error", "Error Reading Disk in Drive F:"), answered by the host, and took the stick again behind the hub after the next start. What status each Windows' own stack reports for the cancelled requests was not read (no driver trace in the release flavour).
4. **Phase 3's exit, behind QEMU's full-speed hub:** on every system the hub had an entry of its own, "USB Hub (RDC)", under the project-owned id `USB\RDCUXHCI_HUB&VID_0409&PID_55AA`, problem 0, and the keyboard and the stick behind it worked, the composite device behind it enumerated and started; the stick, which has a serial number, kept its entry `USB\VID_46F4&PID_0001\E0STICK0001` when moved from the hub to a root port, on every system; and with the hub and its devices there before Windows started, the keyboard typed and the stick was written on every system. The controller's Advanced tab opened on 2000, Vista and 7 (Windows' own page, its bandwidth list holding only "System reserved"); the root hub's Power tab opened on Vista and 7, listing "USB Hub (RDC) (8 ports)"; the hub's own Power tab is on its sheet (seen on 2000 and XP) but was not opened. QEMU has no USB 2.0 hub: what was read is a full-speed hub.
5. **The USB device interface** (`GUID_DEVINTERFACE_USB_DEVICE`) was registered for the keyboard, the mouse, the stick and the composite device on every system, and for neither the root hub nor the hub (item 8).
6. **ME:** the first start after the install raised Windows' "An error has occurred ... Error: 0E : 0177 : BFF62170" on the blue text screen (answered with Escape by the host); Windows then stood at "New Hardware Found: USB 3 Root Hub (RDC) ... Windows is installing the software for your new hardware" and the poller did not start. The host ended QEMU after 1500 s; at the next start, after ScanDisk, the controller and root hub were problem 0 and the rest of the reading went as the table gives it. The two earlier readings of ME with the same package (section "Readings before these") did not raise it. Single, not read further.
7. **98 SE without NUSB was not read as the exit means it.** The only image of 98 SE without NUSB's host stack (`win98-sweetlow-base.qcow2`) still carries NUSB's storage files: the installer called it "an incomplete or mixed USB storage installation", and its stick ran on that storage driver ("USB Disk"). The exit's case, this project's storage driver where NUSB is absent (task 11.21), has no driver in the package yet.
8. **What is ticked:** roadmap question 150 was put with three options and option (c) taken under the maintainers' standing instruction (maintainers: "If agent raises a question or you need to make a decision, you may take the recommended option and consult [an independent review] with it."), an independent review agreeing, as an acceptance policy, not as the maintainers' own pick: emulator readings tick what QEMU models closely when they meet a task's full text. On these readings that is task 3.3 alone (the stick keeping its entry on another port, read cleanly on all seven); tasks 2.5, 2.6, 3.1, 3.2, 3.4, 3.5 and 3.6 stay begun, each note in `roadmap.md` saying what it waits on, and neither exit is met.

## What was read

| | |
|---|---|
| Source | `dev` at `53b5af0`, built in the worktree of this record's branch (the guest scripts were added beside it; nothing under `src` differs from `53b5af0`) |
| rdc-usb-core | `7442a893bbe0289cacb8e28257b04812c9deb1f8`, the commit `src/wdm/core.commit` names, a detached worktree with no change in it |
| Build | `scripts/build.ps1 -CoreDir` with that core: the checks' self-tests (170 cases passed), the text check and the settings check passed, then the build stopped at `src/vxd`, whose pin (`b3b7c8e`) differs from `src/wdm`'s while the pins are being moved; the steps of the package were then run one by one: `scripts/build-wdm.ps1 -CoreDir`, `scripts/build-installer.ps1 -CoreDir`, `scripts/build-tree.ps1`, and `scripts/check-imports.ps1` for each flavour, each exit 0 |
| Package | `tests/guests/installer/make_pkg.py`, release flavour (the installer takes a driver image only when its build marker says RELEASE): `nt-x86\` and `98-me\` `rdcuxhci.inf` `9e10397fdd16f725003e7543819fd6c6dfe572d993ea8b1d681db46df2a56c10`, `rdcuxhci.sys` (504,284 bytes) `4c4bd3637ae0dab04d3f3612d1a9415af910d69d908dcba7b6c50fd1d67eb9e3`, `nt-x86\rdcuhlpr.sys` `5913729522713db021c1ce8619b7c48d41654d338359e4669c8b2b7363e9bcf7`, `tools\rdcuinst\RDCUINST.EXE` `d1b02053ee8c6cc47591fdb0e641969a1a5408ffe9549984eaead5460686de22`; no 64-bit folder (every system read is 32-bit) |
| Install | `RDCUINST.EXE /yes /nopause /notray /log`, run by the guest's leg from the medium |
| Emulator | QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), TCG |
| Machine | `tests/guests/run_e0.py`'s profile of each system (98 SE and ME: `-machine pc -cpu pentium3 -m 256`; 2000: `pc,acpi=off`, `pentium3,-apic`, 512 MB; XP: `pentium3`, two processors, 1024 MB; Vista and 7: `qemu64`, two processors, 2048 MB), `qemu-xhci` with four USB 2.0 root ports and no SuperSpeed port (`p2=4,p3=0`), `-audiodev none`; on 98 SE the system's CD attached read-only. The hub is QEMU's `usb-hub`, a full-speed (USB 1.1) hub with eight ports: this QEMU has no USB 2.0 hub model |
| Devices | `usb-kbd` (bound to the display), `usb-mouse`, `usb-storage` with the serial number `E0STICK0001` on a FAT16 image holding `TESTDATA.BIN`, `usb-audio` (a composite device: an audio control and a streaming interface), on root ports 1 to 4; behind the hub on port 1 its ports 1.1 to 1.4 |
| Device tool | `E0CM.EXE` built from `tests/guests/guest/e0cm.c` by `tests/guests/build-e0cm.cmd` (MSVC 6.0) |

The matrix was run with `run_matrix.py all` in several invocations of one to three profiles each, as the slots and the rig's fixes allowed, at most three of these guests at once. The guests, each an installed image from xHCI98's `vm` folder, only read; each reading ran on a new qcow2 overlay of it:

| Profile | Image | System as read in the guest | Rig at |
|---|---|---|---|
| `98se` | `t26/win98-clean.qcow2` (NUSB 3.3) | Windows 98 4.10.2222 A | `1063a89`; its cold start `59eec90` (`again`) |
| `98se-sl` | `t26/win98-sweetlow-base.qcow2` (no NUSB; SweetLow's USB 2.0 stack in its place, xHCI98's records) | Windows 98 4.10.2222 A | `1063a89`; its cold start `59eec90` (`again`) |
| `me` | `t37me/winme-stock-base.qcow2` | Windows ME 4.90.3000 | `7e0951e`; its cold start `59eec90` (`again`) |
| `2000` | `t26/win2k-clean.qcow2` | Microsoft Windows 2000 Professional 5.0.2195, Service Pack 4 | `3f6ed79` |
| `xp` | `t28pre/winxp-base.qcow2` | Microsoft Windows XP Professional 5.1.2600, Service Pack 3 | `b3d44b4` |
| `vista` | `t28pre/vista-base.qcow2` | Windows Vista SP2 6.0.6002 (Build 6002 on the desktop) | `353ccc1` |
| `7` | `t28pre/win7-base.qcow2` | Microsoft Windows 7 Professional 6.1.7601, Service Pack 1 | `f0c029e` |

"Rig at" is the commit of `tests/guests/matrix/` when the reading started; the rig changed while the matrix ran (section "Readings before these, and what changed in the rig"). On 2000 to 7 the leg is the same from `b3d44b4` on except the property sheets (XP: walked by the host's keys, which did not reach the sheet; 2000, Vista, 7: walked by `MTAB.VBS` by title).

## The table

How each item is read is in `tests/guests/matrix/README.md` and, for the items E0 also reads, `tests/guests/README.md`, "How each device is read". "Pass" for the stick is the 1 MiB file written and compared in the guest, the stick's own file compared, and the written file read back from the stick image on the host with an equal SHA-256. The tree is `E0CM tree`, the configuration manager's device nodes with their problem codes.

"Pass" for the keyboard is the token typed through the USB keyboard alone arriving on COM1; for the mouse, QEMU's USB mouse the active one and the screen changed where the pointer is. Each cell is the final reading's.

| Item | 98 SE (NUSB 3.3) | 98 SE (no NUSB) | ME | 2000 SP4 | XP SP3 | Vista SP2 | 7 SP1 |
|---|---|---|---|---|---|---|---|
| Install exit | 3 | 3 | 3 | 3 | 3 | 3 | 3 |
| Controller and root hub after the cold start | problem 0, problem 0 | problem 0, problem 0 | problem 0, problem 0 (after the error of answer item 6) | problem 0, problem 0 | problem 0, problem 0 | problem 0, problem 0 | problem 0, problem 0 |
| Keyboard, root port | Pass | Pass | Pass | Pass | Pass | Pass | Pass (second try) |
| Mouse, root port | Active, screen unchanged | Active, screen unchanged | Pass | Pass | Pass | Pass | Pass |
| Stick, root port | Pass | Pass | Pass | Pass | Pass | Pass | Pass |
| Composite audio device (enumerated and started; no stream read) | "USB Composite Device (RDC)", "USB Audio Device", problem 0 | The same | As 98 SE | The same | The same | "USB Composite Device (RDC)", "Audio Device", problem 0 | The same as Vista |
| Cut copy, at the unplug | Running; system messages | Running; system messages | Running; system messages | Ended in the cache | Running; all four ended with errors | Running; two ended with errors | Running; one ended with an error |
| Stick after the cut | Not plugged again (behind the hub after the next start: Pass) | The same | As 98 SE | Pass in the guest; the file not on the image (note 2000) | Pass | Pass | Pass |
| Disable | CR 0 | CR 0 | CR 0 | Refused twice; taken without the stick and HID | The same | The same | The same |
| Enable: stick, keyboard, mouse | Pass, Pass, Pass | Pass, Pass, Pass | Pass, Pass, Pass | Pass, Pass, Pass | Pass, Pass, Pass | Pass, Pass, Pass | Pass, Pass, Pass |
| Remove | CR 0 | CR 0 | CR 0 | Done | Done | Done | Done |
| Rescan: stick, keyboard, mouse | Pass, Pass, Pass | Pass, Pass, Pass | Pass, Pass, Pass | Pass, Pass, Pass | Pass, Pass, Pass | Controller problem 1, restart needed (as xHCI98); not back until the next start | The same as Vista |
| Hub's entry | "USB Hub (RDC)", problem 0 | The same | As 98 SE | The same | The same | The same | The same |
| Behind the hub: keyboard, mouse, stick, audio | Pass, not read (PS/2 mouse active), Pass, problem 0 | The same | Pass, Pass, Pass, problem 0 | Pass, Pass, Pass, problem 0 | The same | The same | The same |
| Stick moved to a root port | Same entry; Pass | The same | As 98 SE | The same | The same | The same | The same |
| Device interface | Keyboard, mouse, stick, composite; not the root hub or hub | The same | As 98 SE | The same | The same | The same | The same |
| Property pages | Not read (no command) | Not read | Not read | Controller: General, Advanced (opened), Driver, Resources; root hub and hub: General, Power, Driver (Power not opened) | Controller: General, Advanced, Driver; root hub and hub: General, Power, Driver (no tab opened) | Controller: Advanced opened; root hub: Power opened; hub's sheet not brought forward | The same as Vista |
| Cold start with the hub plugged: keyboard, stick | Pass, Pass (plugged 10 s after power-on) | The same | Pass, Pass (plugged 10 s after power-on) | Pass, Pass | Pass, Pass | Pass, Pass | Pass, Pass |

## Per system

### 98 SE with NUSB 3.3

- **Set-up and install.** The Add New Hardware wizard for "PCI Universal Serial Bus" walked with Enter to "Windows has not installed a driver for this device", then the install, exit 3. Windows asked for its CD for files (the host typed `E:\WIN98` into the prompts). After the cold start the tree held the controller and "USB 3 Root Hub (RDC)" started, problem 0; `/list` said "Keep (same version)" for both.
- **Root ports.** The keyboard's HID wizard asked for the CD and was walked; the token arrived. The mouse: QEMU showed the USB mouse active, but the first motion changed no pixel (the HID wizard for it had just ended); after the enable, the rescan and the cold start the motion moved the pointer (5,158, 204 and 229 pixels). The stick: NUSB's "USB Mass Storage Device" and "USB Disk", F:, written and read, hash equal. The composite device: "USB Composite Device (RDC)" (`USB\RDCUXHCI_COMPOSITE&VID_46F4&PID_0002`) and "USB Audio Device" (`MI_00`), problem 0.
- **Disable, enable, remove, rescan.** `CM_Disable_DevNode` CR 0, `CM_Enable_DevNode` CR 0 (the stick, F:, written and read, hash equal; the token arrived; the pointer moved), `CM_Query_Remove_SubTree` and `CM_Remove_SubTree` CR 0, `CM_Reenumerate_DevNode` CR 0 (the same three read working).
- **The cut copy.** The copies were running at the unplug; Windows raised "Disk Write Error" and "Error Reading Disk in Drive F:" on the blue text screen one after another, answered with Escape by the host (22 on this image, 21 on the one without NUSB); the phase then ended with the stick unplugged.
- **Hub.** "USB Hub (RDC)" with problem 0; the keyboard behind it typed, the stick behind it written and read (hash equal); the mouse behind it is in the tree ("HID-compliant mouse", problem 0) but QEMU showed the PS/2 mouse active, so its motion was not read; the composite device and its function problem 0. The stick moved to root port 3 kept `USB\VID_46F4&PID_0001\E0STICK0001` and was written and read.
- **Cold start.** With the hub and devices on the command line SeaBIOS (`smm=off`) went on but Windows started no MS-DOS box ("CONAGENT must be run in MS-DOS mode") and the poller did not run (the reading's start `b4`); the guest was shut down from the Start menu's Run and read again (`run_matrix.py again`, start `c1`) with the devices plugged over QMP 10 s after power-on: the tree held the hub, keyboard, mouse and stick with problem 0, the token arrived, the stick written and read, hash equal.

### 98 SE without NUSB

The same as 98 SE with NUSB in every item, with the same counts, on an image whose installer reading called its USB storage "incomplete or mixed": SweetLow's host stack files in NUSB's place and NUSB's storage driver left (`USBSTOR`, "USB Disk"). Its cold start was read the same way (`b4` with no poller, `c1` with the late plug).

### ME

- **Set-up and install.** The Add New Hardware wizard walked (two pages); the install, exit 3, asked for nothing. The next start raised the error of answer item 6 and stood at the root hub's install; the host ended QEMU at its 1500 s limit; the start after it ran ScanDisk ("Improper shutdown detected") and then phase 2, the controller and root hub problem 0.
- **Root ports.** Keyboard with no wizard, the token arrived; the USB mouse active and the pointer moved (207 pixels); the stick E:, ME's own "USB Mass Storage Device" and "USB Disk", written and read, hash equal; "USB Composite Device (RDC)" and "USB Audio Device", problem 0.
- **Disable, enable, remove, rescan.** Each CR 0; after the enable and after the rescan the stick written and read (hash equal), the token arrived, the pointer moved (207 and 229 pixels).
- **The cut copy.** Running at the unplug; 19 system messages answered by the host; the phase ended with the stick unplugged.
- **Hub.** "USB Hub (RDC)", problem 0; the keyboard, the mouse (the USB mouse active, 4,300 pixels), and the stick behind it working, the composite device enumerated and started; the stick moved kept its entry and was written and read.
- **Cold start.** As 98 SE: the start with the devices on the command line ran no poller (`b4`); the guest was shut down from Run and read again with the late plug (`c1`): the tree with the hub and its devices, the token, the stick, hash equal.

### 2000 SP4

- **Install.** Exit 3: "Staged rdcuxhci.inf as oem0.inf", the controller and root hub "rdcuxhci 0.1.0.0, started". After the cold start both problem 0.
- **Root ports.** Token arrived 20 s after the request; the USB mouse active and the pointer moved (620 pixels); the stick E:, written and read, hash equal; "USB Composite Device (RDC)" and "USB Audio Device", problem 0.
- **The cut copy.** The four copies printed "1 file(s) copied." each and had ended when the host unplugged the stick 2 s after they started: Windows 2000 took the 128 MiB into its cache. The stick plugged again was written and compared in the guest (`RAND2.BIN`), but the file was not on the stick image after the run: the disable that followed was refused and the stick unplugged for it about 2 s after the copy, inside the 8 to 13 s in which Windows 2000 writes a copied file's directory entry (`w2k-highspeed-stick-directory-loss.md`).
- **Disable, enable, remove, rescan.** The disable refused twice (`DIF_PROPERTYCHANGE` error `0xE0000231`) and taken with the stick and the HID devices unplugged, as with xHCI98; enable, remove and rescan done, the stick, keyboard and mouse read working after the enable and the rescan.
- **Hub.** "USB Hub (RDC)", problem 0, at `USB\RDCUXHCI_HUB&VID_0409&PID_55AA\314159-0000:00:03.0-1`; keyboard, mouse and stick behind it working, the composite device enumerated and started; the stick moved kept its entry. The controller's sheet: General, Advanced, Driver, Resources; its Advanced tab opened, Windows' bandwidth page listing "System reserved, 14 %" alone, with the keyboard, mouse and audio device behind the hub. The root hub's and the hub's sheets: General, Power, Driver; their tabs did not change (the root hub's sheet stayed open behind the hub's and took the keys).
- **Cold start.** Tree with the hub and its devices, token, stick (E: at once), hash equal.

### XP SP3

- **Install.** Exit 3, as 2000 ("oem0.inf", both started).
- **Root ports.** As 2000; the stick D:.
- **The cut copy.** All four copies ended with errors after the unplug ("The system cannot find the file specified", "The specified network resource or device is no longer available", "The system cannot find the path specified"); the stick plugged again was written and read, hash equal.
- **Disable, enable, remove, rescan.** As 2000, all read working.
- **Hub.** As 2000. The property sheets opened (controller: General, Advanced, Driver; root hub and hub: General, Power, Driver), but the host's Ctrl+Tab and Escape did not reach them (this reading predates `MTAB.VBS`), so no tab other than General was seen.
- **Cold start.** As 2000.

### Vista SP2

- **Install.** Exit 3: "Staged rdcuxhci.inf as oem3.inf", "Installing Universal Serial Bus (USB) Controller ... done, restart needed". After the cold start both problem 0.
- **Root ports.** Token, pointer (288 pixels), stick D: (hash equal); "USB Composite Device (RDC)" and "Audio Device", problem 0.
- **The cut copy.** Two copies reported "1 file(s) copied.", the other two ended with errors; the stick plugged again written and read, hash equal.
- **Disable, enable, remove, rescan.** The disable as 2000; enable read working; after the remove the rescan returned CR 0 and the controller came back as "USB 3 Controller (RDC)" with problem 1 and status `01806500` (`DN_NEED_RESTART`), nothing under it, so the stick and keyboard were not read; this is what xHCI98 3.6.0.0 did on the same image. At the next start (phase 3) the controller was problem 0 and every device worked.
- **Hub.** As 2000. The controller's Advanced tab opened (the bandwidth list "System reserved" alone); the root hub's Power tab opened: "The hub is self-powered", "500 mA per port", attached "USB Hub (RDC) (8 ports)" and "3 port(s) available"; the hub's own sheet stayed behind the root hub's and was not brought forward.
- **Cold start.** Token (85 s after the request), stick, hash equal.

### 7 SP1

As Vista in every item: install exit 3 ("oem2.inf", restart needed); the root ports working (the keyboard's token on the second try); the cut copy running, one copy ended with an error, the stick after it working; the rescan leaving the controller waiting for a restart (problem 1, `01806500`), as xHCI98 did, and everything working at the next start; Windows asked "Do you want to scan and fix QEMU VVFAT (D:)?" for the stick after the unplug; the hub, its devices and the moved stick as 2000; the controller's Advanced tab ("System reserved, 20 %") and the root hub's Power tab opened; the cold start read working.

## What the maintainers may want to see

1. **The Advanced tab's bandwidth list holds only "System reserved"** on 2000, Vista and 7, with a keyboard, a mouse and an audio device attached (behind the hub). Windows' own page lists each bandwidth-consuming device of a controller its stack runs; whether xHCI98 fills it was not read here. Task 3.5 says the page is "answered by the driver"; the page opens and answers, its device list is empty.
2. **The hub has no USB device interface.** `GUID_DEVINTERFACE_USB_DEVICE` was registered for the keyboard, mouse, stick and composite device, and not for "USB Hub (RDC)" or the root hub, on every system. Task 3.4 says "on every device"; whether Windows' own hub driver registers it for a hub, and whether xHCI98 does, was not read here. It was read afterwards: Windows' own stack registers a hub under the hub interface alone, and xHCI98 3.6.0.0 takes the device interface off hubs; design record 0014, section 1.2 and 1.3, and its question 1, decided (a).
3. **ME:** **ME's first start after the install raised an error once** ("0E : 0177 : BFF62170", item 6 of the answer), while it installed the root hub; the root hub's install did not finish in that start. Not seen in the two earlier ME readings of the same package; whether it comes from the driver was not read (the release flavour writes no trace).
4. **Vista and 7 need a restart after a remove and rescan of the controller**, as xHCI98 3.6.0.0 did on the same images; the exit asks that the four actions "leave them working", which on these two systems holds only after the restart.
5. **98 SE without NUSB** cannot be read as the exit means it without an image free of NUSB's storage files and without this project's storage driver (task 11.21).
6. **The hub is full-speed.** QEMU 11.1.0 has no USB 2.0 hub model; the readings of tasks 3.1 and 3.2 and of the exit are of a USB 1.1 hub on a USB 2.0 root port.

## Not read

- **The audio stream.** The composite audio device was read by its device nodes (the composite parent and its audio function started, problem 0); nothing was played or recorded through it, so the isochronous requests of Windows' USB audio driver were not read.

- **The hub's own Power tab**, opened: the hub's sheet showed the tab on 2000 and XP, but no reading opened it (2000's and XP's sheets took no keys; on Vista and 7 the root hub's sheet stayed in front). `MTAB.VBS` now brings the newest sheet forward by its process; it was not used by these readings.
- **The status a cancelled transfer returns**, per Windows (task 2.6's first half): the release flavour writes no trace; what was read is that the copies ended with errors and the system and the stick went on.
- **Device Manager's own window.** The disable, enable, remove and rescan are `E0CM.EXE`'s class-installer and configuration manager calls, as in E0 (`tests/guests/README.md`); on 98 SE and ME the disable does not set the hardware profile's disabled flag that Device Manager sets.
- **Property sheets on 98 SE and ME**: these systems have no command that opens one device's sheet.
- **A device's name from its product string** (task 3.6's second case): every device read has an INF of Windows' own or this package's that names it ("USB Human Interface Device", "USB Mass Storage Device", "HID-compliant mouse", "USB Composite Device (RDC)", "USB Hub (RDC)").
- **64-bit Windows**, and Windows 8.1, which are not systems of these exits.
- **A second reading** of any system with the final scripts.

## Readings before these, and what changed in the rig

The 98 SE and ME leg of every reading here exported the registry key `HKLM\Software\Microsoft\Windows\CurrentVersion` whole to a file inside the guest (`C:\E0\CURVER.REG`) and sent three named lines of it (version, sub-version, product name) to COM1. That key also holds the product key. The file stayed only in the guests' overlays, which are deleted; a search of everything kept from the readings (logs, `result.json`, the hosts' records) found neither the value's name nor a string shaped like a product key. The leg now reads the four named values alone (`guest/M9VER.VBS`, `e6f2e7e`).

The matrix was first run as a trial on 2000, 98 SE and ME while the rig was being written; those readings and the ones a fault of the rig stopped are not in the table. What each showed and what it changed:

- **Trial, 2000** (rig at `f5f1996`): every item as in the table but two: the single 32 MiB copy had ended in the cache within 5 s and the stick was not unplugged (the cut copy then made four copies and the unplug unconditional, `7c1c1ee`), and no property sheet opened (`for /f` with the tool's path quoted split the instance id at its ampersand, `b3d44b4`).
- **Trial, ME** (rig at `7c1c1ee`): install exit 3; on root ports the keyboard, mouse (249 pixels) and stick working; disable, enable, remove and rescan each CR 0, with the stick written and read and the token arriving after the enable and after the rescan. Then the medium's `E0LEG.BAT` was replaced while the guest ran, briefly by a file with LF line endings, and the next start's leg did not run; the reading was stopped.
- **Trial, 98 SE** (rig at `f5f1996`): install exit 3, keyboard and stick working; the cut copy raised "Disk Write Error" and "Error Reading Disk" one after another, which held the machine until a key (the host now answers them, `388c781`); stopped.
- **First final reading of ME** (rig at `388c781`): install, keyboard, stick; the cut copy raised 31 system messages and ME then restarted, so its disable, enable, remove and rescan were not read (the cut copy now comes last on 98 SE and ME, `3f6ed79`); behind the hub the keyboard and stick and the moved stick working; the cold start stopped in SeaBIOS five times of five (system management mode, before the display; `1063a89`, then `59eec90`).
- **First final reading of 98 SE without NUSB** (rig at `388c781`): install, keyboard, stick working; after the cut copy the poller's box ended and the phase never switched off; QEMU ended by the host, the next start found its registry and `msmouse.vxd` damaged. Set aside; read again from a new overlay (`353ccc1`, `1063a89`).
- **Second final reading of ME** (rig at `1063a89`): the shut down typed at the end of the set-up start did not arrive and the reading stopped there (it is now typed again when the guest stays on, `7e0951e`); the reading in the table is the third.
- **98 SE begun with the rig at `828be5a`** was stopped in its first phases to take `1063a89`; the reading in the table started from a new overlay.

Rig changes after a final reading had started: the property sheets (`f0c029e`, `828be5a`), the 98 SE and ME cut copy's place (`3f6ed79`, `353ccc1`), the cold start on 98 SE and ME (`1063a89`, `59eec90`), the set-up's shut down retried (`7e0951e`); none touches what 2000 to 7 read on root ports or behind the hub.

## How long a reading takes

Under TCG, with up to three of these guests and other agents' guests on the same host: 98 SE about 45 minutes, 2000 41 minutes, XP 51 minutes, Vista and 7 62 minutes each, ME 64 minutes (25 of them the host's wait at the start that raised the error), from the overlay to the record, a start that waits for a restart included; the cold start read again on 98 SE and ME about 4 minutes.
