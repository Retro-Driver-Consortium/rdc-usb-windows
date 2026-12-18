# Readings deferred to later releases

Question 2032 moves Windows 95 (retail and OSR2), Windows NT 3.1, 3.50, 3.51 and 4.0, and the rdc-winwdm work to later releases. Question 2034 moves Windows 98 first edition to release 2, including its NDIS 5 path with rdc-winwdm. Recorded evidence still applies to the configurations it names. Windows 95 and NT 3.1 to 4.0 are brought forward to 0.1.4.0 on rdc-winwdm 1.2; the readings that gate 0.1.4.0 are listed in the later roadmap's release scope, and the others named here for those systems stay in release 2. See the [later roadmap](../roadmap-release-2.md).

## USB boot in release 2

- Question 2036 assigns Setup driver media, installed-system conversion and recovery to release 2. Tasks 11.35-R to 11.39-R hold the package, converter, installer and documentation readings.
- Issue 0055 and task 11.37-R cover the post-conversion USB logon repeats on Windows 2000, Windows XP, Windows XP x64 and Windows Server 2003 x64. See the [native NT conversion record](boot-converter-native-nt.md).
- Older NT disk identity, independent controller observation and conversion refusal are in 11.37-R. The dedicated USB system disk, full conversion and alternate-path restore are in 11.42-R (design record 0106).
- Task 8.3 still owes the XP SP3 F6 install from the batch's floppy (leg `f6diag-xp-f6install-r2`; record 0058, question 1198).
- Task 8.3 still owes the readings that the stick kept a boot driver and the shutdown's write persisted on Windows 2000 SP4 or XP SP2 and SP3, and the install rig's stage-3 smoke after the caret fix was not run (task 8.3; record 0058, section 8; legs `ustor-f6-2000-sp4`, `ustor-rel-2000`, `ustor-f6-xp-sp2`, `ustor-rel-xp`, `ustor-persist-xp`, `ustor-replug-xp`, `f6rig3-smoke-xp-sp3-r3`).
- Installing Windows onto a USB disk behind the controller was tried on Windows XP SP3: text-mode Setup put the system on the disk, and with a floppy carrying the USB storage line, made by hand, the first start reached graphical Setup. Graphical Setup's Installing Devices then sets the USB storage driver's service back so that it does not start with Windows, so the start after graphical Setup is expected to stop again with STOP 0x7B (worked out from the installed system's settings; observed since on Windows 2000 SP4, below). The Recovery Console was tried on Windows 2000 SP4, XP SP3 and XP x64 SP2, and text-mode Setup with the 64-bit floppy on Windows XP x64. The Recovery Console logged onto an installed Windows XP, the floppy the scripts make from the file with the USB storage line, Windows XP x64 onto a USB disk beyond text mode, and a start from the USB disk after graphical Setup were not read (task 8.3). Release 1's F6 readings from the release images ([phase8-f6-release-package.md](phase8-f6-release-package.md)) installed Windows 2000 SP4 and XP SP3 onto a USB disk through graphical Setup: the next start stopped with STOP 0x7B on Windows 2000 and reset on XP; XP x64 was installed onto an internal IDE disk to the desktop.
- Single [emulator readings](phase8-usbstor-serial.md) on Windows 2000 SP4 and XP SP3 found that `usbstor.sys` omitted the stick's serial number from the storage descriptor (task 8.3; record 0058, question 1198; legs `f6diag-sdq-2000` and `f6diag-sdq-xp`).

## Windows 95 and NT 3.1 to 4.0 under rdc-winwdm

- Task 19.1-R, also supplying the outstanding guest evidence for the 19.7 user list (design record 0077, section 3): hosted debugger output capture on Windows 95 and NT 3.1 to 3.51 (NT 4.0 is read: [older-nt4-parity-readings.md](older-nt4-parity-readings.md)); Windows 95 property pages on EHCI and outside the recorded OSR2 xHCI case; Windows 95 bridge-window cases outside the recorded OSR2 run; measured HID report cadence on all five systems, the programmed intervals outside NT 4.0 (NT 4.0's two fast pipes opened with the Full-Speed devices and an eligible seed), and hosted filter attachment on NT 3.1, 3.5 and 3.51; printer transport on Windows 95 first release and NT 3.1, 3.5 and 3.51, spooler jobs on every system but NT 4.0 (one job read there) and printed output, removal or reconnect and Windows 95 sleep during a job, and release package install, update and uninstall; external-driver selection, binding, conflicts and uninstall through the release installer, and the remaining compatible-client cases in record 0077, section 2.3. (Task 25.12, the older-systems test matrix, runs this reading.)
- Task 25.4's Windows 95 controls remain unread: first release, OSR2 and OSR2 with the USB supplement have only their start order recorded in [ntwdm-winwdm-older.md](ntwdm-winwdm-older.md); the direct client did not reach the controls. Orderly and refused removal, unload, removal without query as applicable, shutdown S5/D3 and restart remain owed. (Task 25.4 is dropped by the maintainers.)
- The differences a supplied call cannot fix, on the running Windows 95 and Windows NT 3.1 to 4.0 systems, were not tried (task 14.1).
- The NDIS version reported by Windows 98 first edition, Windows NT 3.1, 3.5 and 3.51, and the other older systems, was not tried (task 14.4).
- The older systems' INFs were not read in a guest: on Windows NT 4.0 an EHCI controller with its UHCI companions and an xHCI controller, on NT 3.51 the ICH9 set, and on Windows 95 OSR2 an EHCI controller and an xHCI controller, with a UHCI controller on the first release (tasks 21.1 and 25.3; design records 0052, section 9.2, and 0057; legs `ntinf-nt40-ich9`, `ntinf-nt40-xhci`, `ntinf-nt351-ich9`, `ntinf-osr2-ich9`, `ntinf-osr2-xhci`, `ntinf-rtm-uhci`).
- The installer's finding of rdc-winwdm was not tried: found after its setup on Windows 95 OSR2 (`win-next27-w4-95found`), missing on Windows NT 3.51 (`win-next27-w2-nt`), and found then disabled on NT 4.0 (`win-next27-w3-nt4found`) (task 25.7; record 0054).
- The USBD exports were not tried where the system has none: on Windows 95 OSR2 the file not found in any folder, the refusal and the names listed (`osr2-none`), the OSR 2.1 supplement's own `USBD.SYS` read from `SYSTEM` (`osr2s-system`), and on Windows NT 4.0 a test device refused with its unresolved import (`nt40-none`) (task 25.3; record 0024, section 12.2).
- The coexistence of this project's UHCI and OHCI drivers with the system's own USB drivers and with NUSB's, and the give-back at an update, were not read in a guest on the systems the test plan names (task 21.2; design record 0061, section 6).
- The boxes per controller type on NT 3.1 to 4.0 and Windows 95 (one box for UHCI, OHCI and EHCI), the give-back at an update with the box unticked, and the uninstall's give-back were not read in a guest (task 21.4; design record 0061, sections 4.3 and 6).
- A system with WINUSB's NT driver and this project's drivers both installed was not run: on NT 3.1 to 4.0 under `WDMHOST.SYS` each controller's start refused with the note or the log line, and taken with WINUSB removed; on 2000 and XP nothing asked (task 25.3; design record 0061; test record coex-winusb-start-check).
- The coexistence of task 18.3 was not read: on Windows 95 with the OSR 2.1 USB supplement the installer's stop before any change, leaving the supplement serving every controller, and on Windows 95 without it and on NT 3.1 to 4.0 a controller another stack serves left with that stack while this project's driver is not installed on it (task 18.3; design record 0061).
- The Windows 95 VxD host's table-full case (33 USB functions with drivers) and the stick test's buffers were not read in a guest (design record 0003; test record review-fixes-set18-vxd).
- The NT letter helper's owed measurement (a USB key's latency, the time to copy 64 MB to and from a stick, and idle processor time, on a quiet host, on NT 4.0 and NT 3.51 with the 1 ms clock on and off), a failed flush and an eject admitted while the shutdown is in the driver were not read (design record 0007; test record rdcu-nt-letter-helper).
- The installer's setting of the keyboard and mouse class drivers' ConnectMultiplePorts on Windows NT 3.1 to 4.0, and a USB keyboard typing after an install from a running system, were not tried (design record 0002, section 8.14).
- The connection manager on Windows NT 3.1 to 4.0 under `WDMHOST.SYS` and on Windows 95 under `WINWDM.386` was not tried: its start, a tunnel built, and on NT 3.51 and 3.1 the check beside WINUSB's NT driver (task 18.5; design record 0066, section 8, readings 18.5-R1 to 18.5-R3).
- A PCI Express device hot plugged behind a Thunderbolt or USB4 tunnel on Windows NT 3.1 to 4.0 is carried by rdc-winwdm's `WDMHOST.SYS` answering the publish requests and serving the tunnel's buses (design record 0066, section 5.6, W1 and W2, merged in rdc-winwdm, its task 4.7, design record 0037), and was not tried; only an OHCI, EHCI or xHCI controller is handed to the host, a UHCI or any other function is left off; only inside the memory window the firmware reserved on a hot plug capable port without a power controller; on a multiprocessor NT system whose HAL does not handle the tunnel's buses it is not carried (task 18.5; reading 18.5-R1).
- The tunnel ports' filter `rdcucmf.inx` in `winwdm` is recorded by the installer's NT step beside `rdcucmw.inf` (design record 0066, section 5.7, step 3b); it is host-tested only and has not been read in a guest.
- On Windows 95 a device hot plugged behind a tunnel rests on Windows 95's own configuration manager and PCI driver placing it, as on Windows 98 SE and ME, and was not tried (task 18.5; reading 18.5-R4). (Task 25.12, the older-systems test matrix, runs this reading.)
- Standalone PCI Express hot plug on NT 3.1 to 4.0 and Windows 95 OSR2 still owes readings of arrival, USB I/O, surprise removal and another insertion at the same location (design record 0066, question 1667).
- The USB Tree on NT 3.1 to 4.0 and Windows 95, its safe removal, settings and report, were not read (task 19.3).
- The settings on NT 3.1 to 4.0 and Windows 95 were not read in a guest: on NT 3.51 and 4.0 with rdc-winwdm's host running, and on Windows 95, `/set` writing a value read by the driver after the restart and the uninstall removing it (task 19.4; design record 0057, section 14).
- Power on the older systems was not read: Windows 95 APM standby and suspend and their resume with `rdcuxhci.sys` and `rdcuehci.sys` under rdc-winwdm, and the shutdown on NT 3.1 to 4.0 and Windows 95 (task 19.6; design record 0067, section 6).
- On Windows 95 under rdc-winwdm, a USB keyboard, a mouse and a stick as a drive on this project's host controller drivers with rdc-usb-class-drivers' HID and storage drivers, installed by the package, were not read (task 16.3).
- A USB serial adapter as a COM port on Windows 95 and NT 3.1 to 4.0 under rdc-winwdm, installed by the package, was not read (task 17.1).
- On NT 3.1 to 4.0 and Windows 95 under rdc-winwdm, a USB keyboard, a mouse and a stick as a drive on each controller type with the class drivers the package installs were not read (task 25.5).
- 18.4-R still covers the Windows 95 OSR2 xHCI hub and stick topology and SuperSpeed UAS on Windows NT 4.0 and Windows 95 OSR2. The NT 4.0 xHCI topology passed, as did the EHCI USB 2.0 hub and child repeat on both systems. Each pass is a single emulator reading under rdc-winwdm. See the [post-split emulator readings](post-split-xhci.md#release-1-reading-tasks). (Task 25.12, the older-systems test matrix, runs this reading.)
- 19.5-R covers the NT 3.1 to 4.0 Setup and first-start readings, the isolated NT 4.0 demand leg and a passing NT 4.0 installed EHCI USB Start=0 control. A single NT 4.0 emulator run with demand-configured services confirmed the provider resource fix ([issue 0053](../issues/0053-nt40-demand-provider-resource-discard.md)). (Task 25.12, the older-systems test matrix, runs this reading.)
- The one x86 installer's start on Windows 95 (first release and OSR2) and Windows NT 3.1, 3.5, 3.51 and 4.0 SP1 was read once each (task 11.15-R; [record](older-systems-front-ends.md)): the console programs print the plan on all six, `SETUP.EXE` starts the window on NT 3.51, NT 4.0 and both Windows 95 releases and the console on NT 3.1 and NT 3.5, the window shows its Welcome page on NT 3.51, NT 4.0 and both Windows 95 releases. Still unread: the Tree on NT 3.5 and NT 3.1, the window's pages after Welcome, the wizard on NT 3.5, the 98-up `SETUP.EXE`'s refusal text on NT 3.1, 3.5 and 3.51, a second reading of each row, and every install and uninstall. (Task 25.12, the older-systems test matrix, runs this reading.)
- The installer's install on Windows NT 3.51 and NT 4.0 was not tried: on NT 3.51 the ICH9 set and a controller on `qemu-xhci` (`ntinst-nt351-ich9`, `ntinst-nt351-xhci`), and on NT 4.0 the install with rdc-winwdm's host running, an OHCI controller, and the stop for an installed WINUSB (`ntinst-nt40-ich9`, `ntinst-nt40-ohci`, `ntinst-nt40-winusb`) (tasks 19.2 and 25.7).
- The installer's readings on Windows 95 were made in part: the full-scope console programs printed the plan under rdc-winwdm and printed the missing-rdc-winwdm refusal without it, on the first release and OSR2 ([record](older-systems-front-ends.md)). Not made: the helper's probe, the install of an xHCI controller through the helper and its uninstall, an EHCI controller with its UHCI companions, an OHCI controller, and OSR2 with the USB supplement (task 19.2; design record 0057, step 6; legs `w95-r1-nowinwdm`, `w95-r2-list`, `w95-r3-xhci-install`, `w95-r4-xhci-uninstall`, `w95-r5-ehci-uhci`, `w95-r6-ohci`, `w95-r7-osr2-xhci`, `w95-r8-osr2-supp`).

- 2.3-R, 2.11, 2.12-R and 13.3: read the retained hosted xHCI cutover and platform answers with release-candidate installation, a keyboard and stick, stop and remove, and refusal of an unsure platform answer. Windows 95 OSR2 storage unplug and replug and IOS registration still need a passing comparison.
- 5.3-R: read transport choice and USB 2.0 fall-back on applicable hosted UAS upper sides.
- 9.9-R and 19.1-R: extend the Windows 95 bridge-window readings beyond the OSR2 emulator readings, including first release and OSR 2.5, the Thunderbolt or USB4 controller's interrupt line (from 0.1.9.0 Windows 95 takes no line pass, design record 0275; no passing reading of the earlier line pass is recorded) and standby. (Task 25.12, the older-systems test matrix, runs this reading.)
- 18.6-R: read xHCI same-boot DOS hand-back and Windows S5 on Windows 95 OSR2, including the host fence, D3 and firmware ownership. See the [hand-back matrix](rdcuxhci-s5-handback.md#native-dos-and-windows-s5-matrix).
- 19.1-R and 19.7: read the Windows 95 optional USB audio and MIDI bindings, WinMM playback and capture, MIDI input and output, and removal. See the [audio and MIDI readings](windows-95-audio-midi.md). (Task 25.12, the older-systems test matrix, runs this reading.)
- 21.2-R: read hosted UHCI and OHCI coexistence and give-back on update (design record 0061).
- 11.35-R through 11.39-R and 11.42-R: read the older NT media, observation and refusal, conversion, USB restart and recovery cases. The [NT conversion observation](older-nt-conversion-observation.md) preserves the two single IDE emulator readings.
- WINUSB's start of a Windows 95 OSR2 disk from usb-storage on `qemu-xhci` was read to its first start only (`winusb9x.py`): the driver took over the boot disk's INT 13h and made its own storage devnode, Windows then restarted, and the restart's own boot from USB failed in SeaBIOS with transfer errors, so the guest's own batch never ran. A second start through the restart and a real machine were not tried.

## Hosted interrupt mode 4 on NT 3.1 to 4.0

Task 25.3-R (folded into task 25.12), design record 0009 section 13.1: msi4nt at e7c28c5b,
with runtime class 4, standard-name qualification and publication enabled,
has no guest readings here. U1 to U8 and U10 remain owed with the same
image: 2000/XP regression, NT 4.0 halmps and hal.dll, NT 3.51 and 3.1
Standard PC, old-host missing-name and arrival refusals, disabled local
APIC, 98 SE/ME class 0 with WDM opt-in off/on, and NT 3.1/3.5/3.51/4.0
publication, disconnect updates and handle counts. U9 is host-only in
msi4nt; U11 is its external legacy publication opt-out and import leg.
The library's existing legacy regressions remain owed separately.
Retain L1, L2, L4 to L7 and P1 to P6 as mapped in record 0009; L3 is
superseded. L5 uses the default test image if hosted; L6 needs affinity
arrival and handle-bit evidence, no private service export. L7 stays
"unread, no system starts" if its APIC systems do not start. P5 retains
prior level-sensitive recovery and P6 privacy and IDT refusals.
The controller's line must be physically private with strategy 1
explicitly selected. The hosted readings are deferred with rdc-winwdm. The native 2000/XP and 98 SE/ME regression cases remain tracked by the shared interrupt work.

The final msi4nt 1.0.0 header and ProductOptions resolver change (record
0009, sections 13.1 and 13.2) still owe the rdcuxhci mode-4 guest rows.
Classic and default msi4nt sample readings do not exercise this project's
xHCI core and do not close those rows.

## Windows 98 first edition

- Phase 20 (tasks 20.1 to 20.3) covers applicable ordinary USB and its limits. Task 25.8 covers Setup (its NTKERN test-driver reading is dropped by the maintainers), and USB keyboard, mouse, disk and serial on the native route (question 2034).
- Task 11.43-R covers the USB system-disk readings (question 2033).
- Task 24.13-R covers the EHCI Setup offer, coexistence, enumeration and USB 2.0 disk I/O (questions 175 and 1831). (Closed with the third-party EHCI binding case dropped by the maintainers.)
- The two recorded NUSB installer refusals (14.3-R) are preserved in the [test record](nusb-98-first-edition.md).

## F6 floppy extensions

- Tasks 8.11-R and 8.12-R cover the release 2 Setup readings for EHCI and class drivers, including UAS, from the F6 floppy (questions 172 and 181). (Tasks 8.11 and 8.11-R, the EHCI option on the F6 floppy, are dropped by the maintainers.)

## Windows 98 SE and ME USB boot handoff

- Task 11.44-R covers the USB system disk from conversion and first start through controller handoff, IOS adoption, disk I/O, shutdown and recovery (question 2035). The [converter observation record](boot-converter-9x.md) records read-only preflight evidence.
