# The feature-parity table, read on the systems it covers

Roadmap task 13.3: each row of the feature-parity table (`docs/roadmap.md`, "The feature-parity table") read working on the systems it covers, and recorded here. This record keeps the table's own row names and order. Each reading is written as (system, controller, emulator or real device, single or repeated, PASS/FAIL); its source is a record in `docs/testing/`, or the final guest round, whose job records and logs are still being written. What follows is the readings recorded so far, and the round's later readings are added when they finish; the task is not claimed done on the strength of this record. Leg IDs and evidence for the post-split cases are in [the post-split xHCI record](post-split-xhci.md).

What "working" means is the parity the goal sets, within the three deliberate narrowings of parity ("The goal") and the known limitations xHCI98 3.6.0.0 lists for the same system and hardware. The three narrowings are: no NVMe driver of this project's own for a drive behind Thunderbolt or USB4 (users are pointed to NVMENT); xHCI98's settings are not read or carried across ("New names, no import"); and nothing that rests on msi4nt is carried, save that the message-signalled interrupt on 2000 and XP (interrupt mode 4) returns as xHCI98 has it since question 78. A row a narrowing covers is named where it appears; a gap beyond a narrowing or a known limitation is an open issue in `docs/issues/` or a round candidate, and the summary below lists them.

Final-round readings are emulator readings (QEMU) unless a real device passed through is named. A job the round's own findings list marks a rig fault is not a reading either way and is not listed. A source that is a build or host check only is named "host-only" and does not count as a reading on a system. A pre-round shake reading (an id beginning `osgaps-sk-`) is named a shake reading, not a final-round leg; a final leg that is still queued is not listed as a reading.

## Row by row

### 1. One 32-bit driver for 98 SE, ME, 2000 SP4, XP SP3, Vista SP2 and 7 SP1 (Phase 2)

Covers 98 SE, ME, 2000 SP4, XP SP3, Vista SP2 and 7 SP1, 32-bit. Read working: 98 SE and ME (`qemu-xhci`, emulator, single) in `rdcuxhci-first-reading-9x.md` (its "Answer"); 98 SE with and without NUSB, ME, 2000 SP4, XP SP3, Vista SP2 and 7 SP1, a keyboard, a mouse, a stick and a composite audio device at root ports and behind a full-speed hub (`qemu-xhci`, emulator, single) in `phase2-3-exit-matrix.md` (its "Answer" and "The table"); 2000 SP4, 32-bit (`qemu-xhci`, emulator, single) in `rdcuxhci-first-reading-nt-family.md` (its "Answer": the 32-bit package installed only on 2000). Final round (emulator, QEMU `qemu-xhci`): 98 SE (win-98se-xhci-rig98, PASS), ME (win-me-xhci-rig98, PASS), 2000 SP4 (win-2000sp4-xhci-r, PASS), XP SP3 (win-xpsp3-xhci-r, PASS), Vista x86 (win-vista-x86-xhci-r, PASS) and 7 x86 (win-7x86-xhci-r, PASS), each a matrix leg (install, keyboard, stick). Fully read.

### 2. A 64-bit build for XP x64, Server 2003 x64 and Vista to 10 x64 (Phase 8)

Covers XP x64, Server 2003 x64 and Vista to 10, 64-bit. Read working: XP x64 SP2, Server 2003 Standard x64 and 8 Pro x64, a keyboard, a mouse, a tablet and a stick at SuperSpeed and High Speed (`qemu-xhci`, emulator, single) in `phase8-64bit-xp64-and-8.md` (its "Answer"); 64-bit Vista SP2, 7 SP1, 8.1 and 10 22H2 (`qemu-xhci`, emulator, single) in `rdcuxhci-first-reading-nt-family.md` (its "Answer", the 64-bit package); the test-signed 64-bit package on Vista SP2 x64 and 7 SP1 x64 (`qemu-xhci`, emulator, single) in `phase8-f6-and-test-signing.md` (its "Answer"). Final round (emulator, QEMU `qemu-xhci`): XP x64 (win-xp64-xhci-r, PASS), 7 x64 (win-7x64-xhci-r, PASS), 8.1 x64 (win-81x64-xhci, PASS) and 10 x64 (win-10x64-xhci-r, PASS). Shake readings (emulator, QEMU `qemu-xhci`): Server 2003 x64 (osgaps-sk-rdcu-2003x64-p5: install, keyboard, mouse, tablet, stick at SuperSpeed and High Speed, uninstall, PASS) and 8 x64 (osgaps-sk-rdcu-864-p5, PASS). Fully read.

### 3. Windows 8, 8.1 and 10: the USB drivers when ticked, the Thunderbolt 3 and USB4 support by default (Phase 8, 11)

Covers 8, 8.1 and 10, 32-bit and 64-bit. Read working: the default run leaving Windows' own driver and the tick installing this project's on Windows 10 x86 and x64 (`qemu-xhci`, emulator, single) in `installer-first-installs.md` and `installer-first-installs-more-systems.md` (their "Answer"); the install over Microsoft's `usbxhci` on 8.1 x64 and 10 x64 in `rdcuxhci-first-reading-nt-family.md` (its "Answer"). Final round (emulator, QEMU `qemu-xhci`): 10 x64 (win-10x64-xhci-r, PASS) and 8.1 x64 (win-81x64-xhci, PASS). Shake reading (emulator, QEMU `qemu-xhci`): 8.1 x86 (osgaps-sk-rdcu-81-p5: the device checks PASS, the install step ended exit 3 then bound at the next start). Gaps: offering the USB drivers only when ticked was not read on Windows 8 or 8.1 (named in `untested-release-1.md`, task 8.7); 10 x86 not read in the round (the leg stopped on a black screen, a rig or base fault, not a reading). Partly read.

### 4. xHCI controllers (PCI class 0C0330, register window below 4 GB), with vendors' quirks and xHCI 0.96 controllers (Phase 2, 6)

Covers every parity system. Read working: the xHCI controller itself on 98 SE and ME (`qemu-xhci`, emulator, single) in `rdcuxhci-first-reading-9x.md`; on 2000 SP4 and the 64-bit Vista, 7, 8.1 and 10 in `rdcuxhci-first-reading-nt-family.md`; on XP x64, Server 2003 x64 and 8 x64 in `phase8-64bit-xp64-and-8.md`; and in the final round (the matrix legs of row 1 on 98 SE, ME, 2000, XP, Vista x86 and 7 x86). Final round: the Intel identity model read on XP (qma-id-intel-xp, PASS). A single post-split XP SP3 emulator reading passed the xHCI 0.96 TD Size check against a 1.0 control. The USB 3 PSI fallback case passed in single emulator readings on XP SP3 and 98 SE. Other identity cases remain open (task 6.5). Partly read.

### 5. USB 2.0 and 1.1 devices at their true speed, under Windows' own class drivers (Phase 2)

Covers every parity system. Read working: a keyboard, a mouse, a stick and a composite audio device at root ports and behind a full-speed (USB 1.1) hub on 98 SE (with and without NUSB), ME, 2000, XP, Vista and 7 (`qemu-xhci`, emulator, single) in `phase2-3-exit-matrix.md` (its "Answer"); the stick at High Speed (480) and SuperSpeed (5000), not Full Speed, on 2000 and the 64-bit Vista, 7, 8.1 and 10 in `rdcuxhci-first-reading-nt-family.md` (its "Per system and check"); the stick at High Speed and SuperSpeed on XP x64, Server 2003 x64 and 8 x64 in `phase8-64bit-xp64-and-8.md`; the High-Speed stick's directory entry on 2000 in `w2k-highspeed-stick-directory-loss.md`; the stick at High Speed and SuperSpeed, and a keyboard, a mouse and a tablet, on 8.1 x86 (`qemu-xhci`, emulator, single) in `rdcuxhci-helper-and-32bit-nt.md` (its "Per system and check"). Final round (emulator, QEMU `qemu-xhci`): the matrix legs of row 1 carry a stick and a keyboard on each system; on 98 SE the storage write/read was not applicable and the host read-back of the stick's file failed, so 98 SE is read as start, keyboard and enumeration only. Gaps: USB 2.0 and 1.1 devices at their true speed were not read on Windows 8 x86 or 10 x86, and Full-Speed (USB 1.1) device coverage was not read on 8.1 x86. Partly read.

### 6. Composite devices split into their functions (Phase 2)

Covers every parity system. Read working: a composite audio device listed, split into its function and started, on 98 SE, ME, 2000, XP, Vista and 7 (`qemu-xhci`, emulator, single) in `phase2-3-exit-matrix.md` (its "Answer"; no audio stream was read). Gaps: the split into its functions with each function on its own driver, and a device with a maker's own driver, were not read (`untested-release-1.md`, task 2.5); the split of design record 0060 was not read on 98 SE (task 2.3). Partly read.

### 7. A cancelled transfer's status, and an unplugged device's transfers ended (Phase 2)

Covers every parity system. Read working: a transfer cut by an unplug on 98 SE, ME, XP, Vista and 7 (`qemu-xhci`, emulator, single) in `phase2-3-exit-matrix.md` (its "Answer": on XP, Vista and 7 the copies ended with errors; on 98 SE and ME Windows raised its disk messages); a cancelled IN's and an unplugged IN's status on XP and 7, on this project's controller and Windows' own UHCI driver (`qemu-xhci` and `piix3-usb-uhci`, emulator, single) in `matrix-legs-self-test.md`. Gaps: what Windows reports for a transfer cancelled by an unplug was not read (`untested-release-1.md`, task 2.6); the other systems were not read for the cancelled status. Partly read.

### 8. The driver's log, its levels, and the copy to DebugView (Phase 2)

Covers every parity system. Read working: the log at levels 0 to 4 and its copy to DebugView on 98 SE, 2000 and XP (`qemu-xhci`, emulator) in `driver-log-levels-debugview.md` (its "Per system"); ME's report at levels 1 to 4 (the same record); Vista and 7 read level 2 only (their first start). Gaps: the copy to DebugView was not read on ME, Vista or 7 at any level, and level 0 was not read on ME, Vista or 7 (the same record, its "Not covered"); a log from a start before Windows is up was not read (`untested-release-1.md`, task 2.7). Partly read.

### 9. USB 2.0 hubs, each with its own Device Manager entry and Power tab; the wait for a hub's first report (Phase 3)

Covers every parity system. Read working: a full-speed (USB 1.1) hub with a keyboard, a mouse, a stick and a composite audio device behind it, its entry and pages, on 98 SE, ME, 2000, XP, Vista and 7 (`qemu-xhci`, emulator, single) in `phase2-3-exit-matrix.md`; a high-speed hub model behind `rdcuehci.sys` on ME and 98 SE (local QEMU build, emulator, single) in `ehci-multi-tt.md` and `ehci-split-hs-hub.md`. A single NT 4.0 emulator reading under rdc-winwdm showed the `rdcuxhci.sys` High-Speed hub node and a working stick behind it ([post-split emulator readings](post-split-xhci.md#release-1-reading-tasks), task 3.1). Gaps: the other USB 2.0 hub and child readings through `rdcuxhci.sys`, the hub's Power tab and the wait for a USB 2.0 hub's first report (tasks 3.1, 3.5 and 3.2). Partly read.

### 10. A device keeps its entry when moved, by its serial number (Phase 3)

Covers every parity system. Read working: a stick moved between ports keeping its entry, on 98 SE, ME, 2000, XP, Vista and 7 (`qemu-xhci`, emulator, single) in `phase2-3-exit-matrix.md` (its "Answer" and "The table"). Caveat: `phase8-usbstor-serial.md` read that `usbstor.sys` reports no serial number for the stick on 2000 SP4 and XP SP3 (though it names the devices' instances). Gaps: the move by serial number was not read on XP x64, Server 2003 x64, 8, 8.1 or 10, or their 64-bit systems. Partly read.

### 11. The USB device interface on every device (Phase 3)

Covers every parity system. Read working: the device interface on devices and composite parents, the hub interface on the root hub and hub, on XP and 7 (`qemu-xhci`, emulator, single) in `usb-device-interface-xp-7.md`; the same on 2000 and 7, with the host controller interface, in `usb-interfaces-and-bandwidth-page.md`. Gaps: the other systems were not read. Partly read.

### 12. The controller's Advanced tab and the hubs' Power tab (Phase 3)

Covers every parity system. Read working: the controller's Advanced tab on 2000 and 7 (`qemu-xhci`, emulator, single) in `usb-interfaces-and-bandwidth-page.md`; the Advanced tab on 2000 only in `hub-power-and-advanced-tabs.md`. Gaps: a hub's own Power tab was not opened on either (`untested-release-1.md`, task 3.5); the Advanced tab on the other systems was not read. Partly read.

### 13. SuperSpeed and SuperSpeedPlus devices and hubs, at the trained rate (Phase 4)

Covers every parity system. Read working: a stick at SuperSpeed (5000) and High Speed (480) on one bus port on XP SP3 (`qemu-xhci`, emulator, single) in `power-superspeed-xp.md`; SuperSpeed on the 64-bit systems from XP x64 to 10, and on 2000, in `rdcuxhci-first-reading-nt-family.md` and `phase8-64bit-xp64-and-8.md`. A single NT 4.0 emulator reading showed a working SuperSpeed root stick and separate High-Speed and SuperSpeed hub entries, each with a working stick. Single 5.4 emulator readings on 2000 SP4, XP SP3, Vista SP2 x86 and 7 SP1 x86 confirmed UAS refusal behind a SuperSpeed hub ([post-split emulator readings](post-split-xhci.md#release-1-reading-tasks)). Gaps: 98 SE and ME and 32-bit 10 were not read (task 4.1); SuperSpeedPlus at the trained rate was not read (task 4.3, legs qma-ssp-*); the two-entry USB 3 hub readings on XP SP3, 7 x86, 7 x64 and 10 x64 remain owed (task 4.2). Final round: qma-ssp-gen2x1-xp PASS. Partly read.

### 14. The BOS descriptor of a USB 2.1 device at High or Full Speed (Phase 4)

Covers every parity system. Not read: the `x-bos` model in `qemu-models-xhci.md` was checked with a Linux guest and Windows 10's own drivers only, and `untested-release-1.md` (task 4.4) names it not read on 98 SE, 2000, 7 x86, 10 x86 and XP SP3; the round's qma-bos-xp stopped before running (a rig fault). Not read.

### 15. A device whose SuperSpeed link keeps failing moved to USB 2.0 (Phase 4)

Covers every parity system. Read working: the move to the USB 2.0 port read on XP SP3 in the final round (qma-link-compliance-xp, PASS). Gaps: the same on 98 SE, 2000, 7 x86, 10 x86 and XP SP3 was not read elsewhere (`untested-release-1.md`, task 4.5); the `x-link-fail` model in `qemu-models-xhci.md` was checked with Linux and Windows 10's own drivers only. Partly read.

### 16. UAS with streams at SuperSpeed and without them at USB 2.0 (Phase 5)

Covers the parity systems that take UAS (2000 and later; 8 and later have Windows' own driver). Not read: `untested-release-1.md` (task 5.2) says a UAS drive with streams was not read; `streams-extension.md` is host-only. Not read.

### 17. Bulk-Only on usbstor.sys where UAS is not used or is forced off, with its own Device Manager entry; on 98 SE the storage path of task 11.21 (Phase 5, 11)

Covers every parity system. Read working: Bulk-Only sticks on `usbstor.sys` on 2000 to 10 throughout `rdcuxhci-first-reading-nt-family.md`, `phase8-64bit-xp64-and-8.md` and the matrix records, with their own Device Manager entry; the 98 SE storage path of this project's storage driver read on OHCI in the final round (frigs.cls21p-98se-ohci, PASS; urbk-98se-ohci, the drive path read after a staging fix). On a clean 98 SE emulator base, the storage front end staged, served a stick on xHCI and kept the binding through a same-package update ([NUSB storage matrix](nusb-matrix-98se.md)). On ME, the Bulk-Only stick used ME's own storage driver and appeared in Device Manager as USB Mass Storage Device in single emulator readings on [ICH9 EHCI](rdcuehci-dev-readings.md#windows-me-the-ich9-set) and [xHCI](phase2-3-exit-matrix.md#me). The 98 SE storage box switches remain unread (task 11.21-R). Partly read.

### 18. A UAS-only drive on a controller that cannot stream: the USB 2.0 side, a refusal, or no driver (Phase 5)

Covers 2000 to 10. Single post-split emulator readings passed paired USB 2.0 fallback, unpaired and hub refusal, and the driverless timeout on Windows 2000 SP4 and XP SP3. Vista SP2 x86 and 7 SP1 x86 passed unpaired and hub refusal and the timeout. In the paired attempts on those two systems the drive reached High Speed but the storage driver failed to start. Those paired cases and the remaining 5.4-R cases stay open. Partly read.

### 19. UAS drives under Windows' own UAS driver (Windows 8 and later, or carried back to Windows 7), appearing as disks (Phase 5)

Covers 8 and later, and 7 where carried back. Not read: `untested-release-1.md` (task 5.7) says Windows' own `uaspstor.sys` above this bus driver, and its drives as disks, were not read. Not read.

### 20. A UAS drive kept across a SuperSpeed link drop and recovery (Phase 5)

Covers 2000 and later. A single post-split Windows 2000 SP4 emulator reading passed same-handle I/O and host readback after a timed downstream drop held a read pending. The reset case and the other systems under 5.5-R remain owed. Partly read.

### 21. The stream checks after a cancelled command, and the Intel 7 Series case (Phase 5)

Covers 2000 and later. In a single XP SP3 emulator reading, fault 33 suppressed Set TR Dequeue Pointer for the cancelled stream and the client reset returned the endpoint to service. The other task 5.6-R cases and the Intel 7 Series case remain unread. Partly read.

### 22. A UAS drive's own settings: ATA and SMART requests answered, the faster reset (Phase 5)

Covers 2000 and later. Not read: the UAS driver's own settings are rdc-usb-function-drivers' and were not read here. Not read.

### 23. The largest UAS command, a controller setting (Phase 5)

Covers 2000 and later. Single XP SP3 emulator readings verified the exact 256 KiB and 1024 KiB UAS block-command maxima and passed the data comparison. The transfer-policy IOCTL and stream-open limits remain owed under task 5.8-R. Partly read.

### 24. USB storage on 98 SE (xHCI98 offers NUSB 3.3's storage files) (Phase 11)

Covers 98 SE. Read working: this project's storage driver on 98 SE without NUSB, on OHCI, in the final round (frigs.cls21p-98se-ohci, single QEMU reading, PASS: the stick bound and passed read/write with the staged class-driver payload; urbk-98se-ohci, the drive read and written after a staging fix); the storage path is rdc-usb-function-drivers'. On a clean 98 SE emulator base, the storage front end staged, served a stick on xHCI and kept the binding through a same-package update ([NUSB storage matrix](nusb-matrix-98se.md)). The matrix's storage box switches remain unread (task 11.21-R). On ICH9 EHCI, the single 98 SE emulator reading [k-98se-msc](rdcuehci-vmm-take-over.md#rdinfo-completion-fault-and-six-k-readings) used the function-drivers storage package and recorded one stick letter, successful writes and reads, matching full host read-backs, a passing cold guest read and two clean shutdowns. Partly read.

### 25. Event delivery: the interrupt line, message-signalled interrupts, polling; the x86 helper (Phase 6)

Covers every parity system. Read working: the x86 helper's service and the interrupt chosen on Vista to 8.1 (`qemu-xhci`, emulator, single) in `rdcuxhci-helper-and-32bit-nt.md` (its "Per system and check" and "The interrupt on Vista, 7 and 8.1 x86"); the interrupt-mode and staging values on XP and 7 (`qemu-xhci`, emulator, single) in `matrix-legs-self-test.md` (its "Answer", item 4). Historical evidence for the retired driver, not the current stack: the interrupts on NT 3.1 to 4.0 (UHCI, OHCI, EHCI, xHCI, emulator, single) in `rdcu-nt-class-interrupts-smp.md` (its "Answer"), a record of `rdcuusb.sys`, retired by roadmap question 493; the current WDM stack's interrupt coverage on NT 3.1 to 4.0 has no reading of its own yet. Gaps: the helper's finer timer and its injection cases were not read (`untested-release-1.md`, task 6.2). Partly read.

### 26. The message-signalled interrupt on 2000 and XP (xHCI98's interrupt mode 4, on msi4nt), since question 78 (Phase 6)

Covers 2000 and XP. Read working: on XP SP3 a message connected at each cold start and served every device read (`qemu-xhci`, emulator) in `rdcuxhci-interrupt-mode-4.md` (its "Answer"); on 2000's Standard PC HAL it was refused at every start (the same record). This narrowing no longer covers the bus driver's mode 4 since question 78. Failed: the round's shake readings osgaps-msi-sk-xp-msix and its `-b` (XP SP3, QEMU `qemu-xhci`, emulator) ended exit 2, Code 10, refused at the quiet step 1 (RESOURCES) before msi4nt, a candidate product finding; the final legs msi-xp-msi and msi-xp-msix are queued, not read. Partly read, with that failure open.

### 27. The Intel 7, 8 and 9 series port switchover ... and the interrupt routing repair (Phase 6, 11, 12)

Covers every parity system. On the Intel xHCI model, a single XP SP3 emulator run passed the routing repair with D20IR writes. The saved disabled-routing run showed zero writes and automatic polling. Its original queue verdict was NOT READ and it was rejudged PASS after the polling-report matcher was corrected. The port switchover (task 6.3) and other routing cases (task 6.4) remain open. Partly read.

### 28. The controller quirks taken from Linux, and the fixes for particular controllers (Phase 6)

Covers every parity system. Read working: the identity quirk model read on XP in the final round (qma-id-intel-xp, PASS). A single XP SP3 emulator reading passed the xHCI 0.96 TD Size check. The saved XP SP3 VL805 hub-child run was rejudged PASS after the hub matcher was corrected (original queue verdict NOT READ). Gaps: the quirks by identity on 98 SE, 2000, 7 x86 and 10 x86 were not read (`untested-release-1.md`, task 6.5). Partly read.

### 29. The data path: staging through the driver's memory, two pieces at once, the event ring's size (Phase 6)

Covers every parity system. Read working: staging's images on Windows 98 SE in the executor-move records (`executor-move-completion-staging.md`, `executor-move-transfer-path.md`). Gaps: the sizes used to move a transfer, two pieces of a large transfer at once, and the event ring's size were not read (`untested-release-1.md`, task 6.6); staging was not read on the other systems. Partly read.

### 30. Recovery from transfer, port and controller faults ... (Phase 6)

Covers every parity system. Read working: one injected controller failure recovered from on Windows 7 x64, and a controller that stopped answering closed off on XP SP3 (`untested-release-1.md`, task 6.7); a proven stop, a failed start and a stop not proven on 98 SE, 2000 and 7 x64 (emulator, single) in `executor-move-start-stop.md`. Gaps: retries, finding a device again, a port put on hold, a controller stopped after repeated failures, a device that stops answering, and the command-state check were not read. Partly read.

### 31. A HID device's polling rate from hidusbf, and above 1000 Hz (Phase 6)

Covers every parity system. Not read: `untested-release-1.md` (task 6.8) names it not read. Not read.

### 32. Standby and hibernation, devices kept across a resume, selective suspend (Phase 7)

Covers every parity system. Read working: hibernation on XP SP3, where the keyboard, mouse and stick came back and the devices were listed with the same instance ids (`qemu-xhci`, emulator, single) in `power-superspeed-xp.md`. Gaps: standby and its wake were not entered (XP named the display driver); whether devices on root ports are kept rather than found again, and the setting for it, were not read (task 7.2); selective suspend was read on XP only, where with it on no root port suspended in 240 s (task 7.3). Partly read, mostly not.

### 33. The drivers' settings, per controller and for every controller at once (Phase 2 to 12)

Covers every parity system. Not read in a guest: the settings' names and numbers were read against the INFs and `docs/using/settings.md` on the host (`settings-phase2-reading.md`, `phase2-settings-audit.md`); that settings written only where missing keep a changed value, and the settings dialog, were not read (`untested-release-1.md`, task 11.4). Not read as guest readings.

### 34. The install and update by hand from Device Manager (Phase 8)

Covers every parity system. Not read: `byhand-install-update.md` holds the rig's host self-test (63 checks, 0 failed) and names the readings on 2000, XP, Vista, 7, 8.1 and 10 still to make; `untested-release-1.md` (task 8.2) says it was not read, the 64-bit package and the 98 SE steps not reached. Not read.

### 35. The F6 floppy for Windows 2000 and XP Setup and the Recovery Console (Phase 8)

Covers 2000 and XP (and XP x64). Read working: text-mode Setup with the F6 floppy on 2000 SP4 and XP SP3, a USB keyboard and stick (`qemu-xhci`, emulator, single) in `phase8-f6-and-test-signing.md`; XP SP3 completed text-mode Setup onto a USB disk and entered graphical Setup; installation completion and subsequent starts were not read, in `phase8-f6-install-usb-disk.md`; the Recovery Console on 2000 SP4, XP SP3 and XP x64 SP2, and XP x64 text-mode Setup with the 64-bit floppy (`qemu-xhci`, emulator, repeated) in `phase8-f6-recovery-console.md`. Fully read.

### 36. Integration into install media (nLite, NTLite, DISM) (Phase 8)

Covers every parity system. Windows Setup from media integrated with nLite, NTLite or DISM remains unread. The integrated Setup reading (task 8.4-R) is deferred to a later 0.1.x update. See [Untested in release 1](untested-release-1.md#packages-and-windows-setup). Not read.

### 37. The 64-bit test signature (Phase 8)

Covers the 64-bit systems. Read working: the test-signed 64-bit package on Vista SP2 x64 and 7 SP1 x64 (`qemu-xhci`, emulator, single) in `phase8-f6-and-test-signing.md`; the signing script's every-file and key checks on the build host in `test-signature-every-file-and-key-check.md` and `test-key-password-file.md`. Gaps: Windows 10 x64 and 8.1 x64 were not read, and whether Vista x64 asks before a driver-only package was not read (`untested-release-1.md`, task 8.6). Partly read.

### 38. Thunderbolt 2 and 3, and USB4 under its firmware's connection manager: devices approved (Phase 9)

Covers every parity system. Read working: a Thunderbolt 3 host on its firmware's connection manager, a device approved and its tunnel up, on XP SP3 and 7 SP1 (usb4-emu Alpine Ridge, emulator) in `nvment-connection-manager.md`; what each system shows of the host with Windows' own drivers on the Alpine Ridge, ASM4242 and Alder Lake models in `usb4emu-readings.md`. Gaps: Thunderbolt 2, USB4 controllers run by their firmware, a real controller, and the other systems were not read (`untested-release-1.md`, task 9.2). Partly read.

### 39. USB4 hosts with no firmware connection manager: the driver builds the tunnels (Phase 9)

Covers every parity system. Not read: `untested-release-1.md` (task 9.3) says it was not read. Not read.

### 40. USB3 tunnels, lane bonding, USB4 version 2 and Gen 4 link recovery, the ASM4242 handover, tunnels found at the start (Phase 9)

Covers every parity system. Not read. Not read.

### 41. Tunnelled devices found and removed on plug and unplug, docks and daisy chains among them (Phase 9)

Covers every parity system. Read working: a device behind a tunnel found at the plug and removed at the pull on XP SP3 and 7 SP1 (usb4-emu Alpine Ridge, emulator) in `nvment-connection-manager.md`. Gaps: docks and daisy chains, a device the firmware tunnelled at power-on, and the other systems were not read (`untested-release-1.md`, task 9.4). Partly read.

### 42. The approval setting (Phase 9)

Covers every parity system. Read working: the setting at its default (`RdcUsbCmApprove` 1), where a device was approved, on XP SP3 and 7 SP1 (usb4-emu Alpine Ridge, emulator, single) in `nvment-connection-manager.md` (its "XP SP3 and 7 SP1 x86 under the connection manager"). Gaps: a device left unapproved was not read (`untested-release-1.md`, task 9.6). Partly read.

### 43. Safe removal of tunnelled devices; the safe-removal mark service on 2000 to 10 (Phase 9, 12)

Covers 98 SE, ME and 2000 to 10. Read working: safe removal of a device behind a tunnel on XP SP3 and 7 SP1 (usb4-emu Alpine Ridge, emulator, single), accepted idle on both and refused while in use on XP, in `nvment-connection-manager.md` (its "XP SP3 and 7 SP1 x86 under the connection manager"). Gaps: the mark service was not run as a service, and 2000, ME and 98 SE were not read (`untested-release-1.md`, task 9.7). Partly read.

### 44. The PCI-port filter on 2000 to 7; bridge windows on 2000 and XP; bridges and devices with no interrupt behind a tunnel on 98 SE and ME (Phase 9)

Covers 98 SE, ME and 2000 to 7. Not read: `untested-release-1.md` (task 9.8) says the filter, its tunnel ports and the bridge memory windows were not read. Not read.

### 45. XHCIPFW: bridge windows above 4 GB closed at the start, and on 98 SE and ME the IRQ of the Thunderbolt or USB4 controller freed (Phase 9)

Covers 98 SE, ME (the VxD) and 2000 to 10 (the system driver). Read working: `RDCUPFW.VXD` loaded on Windows 95 OSR2, 98 SE and ME (emulator) in `rdcupfw-win95.md`. Gaps: `RDCUPFW.SYS` was not loaded on any system (`untested-release-1.md`, task 9.9); the IRQ freeing was not read. Partly read.

### 46. Standby and hibernation with tunnelled devices (Phase 9)

Covers every parity system. Read working: standby with a device behind a tunnel on 7 SP1, six legs woken (s1, s3 to s7) (usb4-emu Alpine Ridge, emulator, single each) in `nvment-connection-manager.md` (its "Answer" and "Standby"). Gaps: hibernation and the other systems were not read (`untested-release-1.md`, task 9.10). Partly read.

### 47. NVMe drives behind a tunnel (Stor98, and S98VSD.VXD on 98 SE and ME) (Phase 9)

Covers 98 SE, ME and 2000 to 10, but this is the "No NVMe driver" narrowing: this project ships no NVMe driver of its own, and users are pointed to NVMENT. Historical readings: NVMENT behind the connection manager on XP SP3 and 7 SP1 (usb4-emu Alpine Ridge, emulator, single) in `nvment-connection-manager.md` (its "XP SP3 and 7 SP1 x86 under the connection manager"); NVMENT alone on 98 SE (usb4-emu's gated port, no connection manager, emulator, single) in the same record (its "98 SE, NVMENT with no connection manager"); `RDCUNVSD.VXD` with NVMENT 3.3 on 98 SE (QEMU, emulator, single) in `rdcunvsd-arrival.md` (its "The reading on 98 SE"). Question 2020 superseded the speed-layer work here. NVMENT ships the layer with its own INF. Partly read.

### 48. Thunderbolt networking (USB4 networking here), with its settings (Phase 10)

Covers 98 SE, ME, XP, XP x64, Vista, 7 and 10. Not read: two computers joined by one cable were not connected, and the E1 and E2 readings were not made (`untested-release-1.md`, task 10.1); `usb4-networking-arrival.md` and `usb4-networking-packages.md` are host-only. The round's install legs `final.os-gaps.e1-xp-e` and `final.os-gaps.e1-w7-e` passed (the connection manager and network install), but the networking itself was not read. Not read.

### 49. The Setup wizard: pages, components, settings, help (Phase 11)

Covers every parity system. Read working: the window's Components page on 98 SE, 2000 and 10 (`qemu-xhci`, emulator, single) in `installer-first-installs.md`; the class INF packages' copy and removal in `installer-class-inf-readings.md`. Gaps: the Class drivers page and its help were not read (`untested-release-1.md`, task 11.1); the Thunderbolt parts as components are host-only (`installer-tb-components.md`). Partly read.

### 50. Another manufacturer's driver left in place unless ticked, and given back at the uninstall (Phase 11)

Covers every parity system. Read working: the controller back on Windows' own `USBXHCI` after the uninstall on 10 (`qemu-xhci`, emulator, single) in `installer-first-installs.md`; a controller bound to another manufacturer's driver read in the plan on XP only, not installed over (`untested-release-1.md`, task 11.2). Partly read.

### 51. The update that keeps changed settings, and the uninstall (Phase 11)

Covers every parity system. Read working: installs, updates and uninstalls on 98 SE, 2000, XP, 7 x64 and 10 x86 (`qemu-xhci`, emulator, single but for 2000 and XP, read twice) in `installer-first-installs.md` (its "Answer"); the same on ME, Vista x86, 7 x86, XP x64 and 10 x64 (`qemu-xhci`, emulator, single) in `installer-first-installs-more-systems.md` (its "Answer"). Gaps: the uninstall from Add or Remove Programs, and its check for another keyboard and mouse, were not read; Windows 8 and 8.1 were not read (`untested-release-1.md`, task 11.6). Partly read.

### 52. One Setup run at a time; no newer release replaced unless asked; a same-version package replaced on request; the Tree's settings held while Setup runs (Phase 11, 12)

Covers every parity system. Read working: the run's guard taken and given back on XP SP3 and 98 SE, a second run stopped by it on XP SP3, and the same-version rule on XP SP3 (`qemu-xhci`, emulator, single) in `installer-unattended-reading.md`. Gaps: the no-newer-release rule and the Tree's settings held were read on XP SP3 only; ME, 2000, Vista to 10 and the 64-bit programs were not read (`untested-release-1.md`, task 11.20). Partly read.

### 53. Setup with a device whose driver entry was deleted by hand ... (Phase 11)

Covers 98 SE, ME and 2000 and later. Not read: no reading shows it. Not read.

### 54. On 98 SE and ME: the device install and the silent install (Phase 11)

Covers 98 SE and ME. Read working: the install on 98 SE with and without NUSB and on ME (`qemu-xhci`, emulator, single) in `phase2-3-exit-matrix.md` and `installer-first-installs.md`. Gaps: the silent install was not read (`untested-release-1.md`, task 11.7). Partly read.

### 55. Setup's checks: Secure Boot, memory integrity, Windows 11 (Phase 11)

Covers 8 to 11. Not read: `untested-release-1.md` (task 11.11) names the Secure Boot, memory integrity and Windows 11 checks not read; the round's Secure Boot leg is a rig fault (`rig-faults-me-update-w10-secboot.md`). Not read.

### 56. The class drivers xHCI98's downloads carry from its free pack: audio, MIDI, webcams, serial, network, game pads, floppy drives, printing (Phase 8, 11)

Covers the systems rdc-usb-function-drivers names. Read working: USB Audio 1.0 on 98 SE (`qemu-xhci`, emulator, single) in `uac1-w98se-qemu-audio.md`. Failed (round candidates, real devices passed through): the Roland UM-ONE MIDI device installs but does not start on 2000 (problem 10, three jobs); the Logitech Brio webcam does not start on 98 SE EHCI; the Sound Blaster X4 and the Realtek RTL8157 have no reading yet or no driver staged. The serial, network, game-pad, floppy and printing drivers were not read. Partly read, with failures open.

### 57. libusb-win32, which xHCI98's free pack carries: programs reach a USB device directly (Phase 11)

Covers every parity system (offered). Not read: it is carried by rdc-usb-external-drivers, which does not exist yet; only the page is here. Not read.

### 58. The makers' and other authors' drivers xHCI98's downloads carry from its non-free pack (Phase 11)

Covers every parity system (offered). Not read: carried by rdc-usb-external-drivers, which does not exist yet. Not read.

### 59. The install log (Phase 11)

Covers every parity system. Read working: where the installer writes its log and its fallback on 98 SE, ME, 2000 and XP (`qemu-xhci`, emulator, single) in `install-log-place.md`; the log at a path given to it on Vista, 7 (32-bit and 64-bit), XP x64 and 10 (`untested-release-1.md`, task 11.10). Gaps: 8 and 8.1 were not read. Partly read.

### 60. The console installer's scripted install (Phase 11)

Covers every parity system. The graphical installer's unattended mode installed on Windows XP SP3 and refused before any change on Windows 98 SE when the Windows CD was unavailable. The script installer was read keeping and replacing the installed version and uninstalling on XP SP3. The 98 SE runs covered the missing-CD refusal and the helper's marker. Install and uninstall coverage on Windows ME, 2000, Vista to 10 and for the 64-bit programs remains unread. See [Unattended and script installer readings](installer-unattended-reading.md). The script installer's settings-only readings are in row 61. Partly read.

### 61. The console's device list, eject, setting of a value, and showing what an install would do (Phase 11, 12)

Covers every parity system. In single QEMU xHCI release-candidate readings on XP SP3, Vista and 7, 18 of 18 items passed on each system. The USB Tree's `/devices` listed the stick as stoppable, `/eject "id=<instance id>"` stopped it and its drive disappeared, and `/devices` then showed it stopped. The script installer's `/set` and `/list /set` also passed (the latter showed what the install would do and left the value unchanged). The full list-and-eject case remains unread on 2000, where the run timed out after the device-list dialog step. Eject by instance ID stopped the stick twice on 98 SE and twice in ME's second run. ME's first run cancelled both ejects. The full list-and-eject case remains unread on 98 SE and ME, where only eject by instance ID was read. See [USB Tree guest readings](tree-guest-readings.md), the initial "Answer" and the release-candidate command-line row. The Tree's logging settings were read separately on 98 SE, 2000 and XP (row 65). Release 1 command-line eject uses `/eject "id=<instance id>"`. See [Untested in release 1](untested-release-1.md#the-usb-tree). Partly read.

### 62. The controller names in Device Manager, by manufacturer and product (Phase 11)

Covers every parity system. Read working: the names held to the INFs and `docs/using/controller-names.md` on the host in `controller-names-table.md` (92 checks, 0 failures). Gaps: the name on Vista and later and on 64-bit Windows was not read in a guest, nor on 7 x86 and 7 x64 (`untested-release-1.md`, task 11.5). Not read in a guest.

### 63. The USB Tree: controllers, hubs, devices, tunnels, descriptors, storage modes, PCI configuration (Phase 12)

Covers every parity system. Read working: the window on 98 SE, ME, 2000 SP4 and XP SP3, its tree holding the controller, its hub and the devices (`qemu-xhci`, emulator; 98 SE and XP one run, ME and 2000 two runs) in `tree-guest-readings.md` (its "Answer"). Gaps: the Thunderbolt and USB4 links and tunnels, decoded descriptors and PCI configuration were not read, and Vista and later and a real machine were not read (`untested-release-1.md`, task 12.1). Partly read.

### 64. The USB Tree: safe removal and restarting a controller (Phase 12)

Covers every parity system. QEMU xHCI readings covered controller restarts and refusals in one run each on 98 SE and XP SP3 and two runs each on ME and 2000 SP4. In a single release-candidate emulator reading on XP SP3, Safely Remove from the window stopped the USB stick and the tree showed it stopped. Safe removal from the icon's menu and of a tunnelled device remain unread (task 12.2). The Vista and 7 restart runs ended at confirmation with Cancel. The restart itself and its administrator question remain unread on Vista and later (task 12.3). See [USB Tree guest readings](tree-guest-readings.md). Partly read.

### 65. The USB Tree: settings and logging level (Phase 12)

Covers every parity system. Read working: `/set` and `/setlevel` changing the driver's log on 98 SE, 2000 and XP (`qemu-xhci`, emulator, single) in `driver-log-levels-debugview.md` (its "Answer", item 4). Gaps: the settings window and its search were not read (`untested-release-1.md`, task 12.4); ME, Vista and 7 were not read for the command line (task 12.7). Partly read.

### 66. The report, the snapshot, the quick save, and the firmware tables on 98 SE and ME ... (Phase 12)

Covers every parity system. The report, snapshot and quick save passed in one QEMU xHCI run each on 98 SE and XP SP3 and two runs each on ME and 2000 SP4. The 366 counter names were verified on 2000 SP4 and XP SP3, with the last names seen on 98 SE and ME. Firmware tables were saved on 98 SE, ME and XP SP3, and refused on 2000 (no ACPI). The release-candidate QEMU readings also covered the report, snapshot and firmware tables on Vista and 7. A single candidate repeat on XP SP3 verified 367 of 367 counter names, one more named counter than in the earlier reading. The report's driver-key data and the busy-controller snapshot remain unread as separate checks. The report, snapshot and quick save from the running connection manager also remain unread (task 12.5). See [USB Tree guest readings](tree-guest-readings.md). Partly read.

### 67. The notification-area icon and its notices (Phase 12)

Covers every parity system. Single QEMU xHCI readings on 2000 SP4 and XP SP3 passed 14 of 14 items each, including the green and red icon, the "can run faster" balloon and the Run value being written and removed in [the tray readings](tree-tray-readings.md). On 98 SE with NUSB, a single release-candidate QEMU reading passed 12 items, including the Run value and icon colour changes, with the "can run faster" pop-up captured on screen. The ME run did not finish, and the notice of a port put on hold remains unread (task 12.6). See [USB Tree guest readings](tree-guest-readings.md). Partly read.

### 68. XHCIQUAL, the DOS check of a machine's controller (Phase 13)

Covers DOS (a machine's controller). Not read: `RDCUQUAL.EXE` was not run on a DOS guest or machine; only its import list was read (`rdcuqual-imports.md`, `untested-release-1.md`, task 13.6). Not read.

### 69. The user documents: release notes, settings, controller names (Phase 13)

Covers the documents, not a system. Read as documents against documents (task 13.1); the documents themselves are task 13.2's (roadmap question 30 approves the inventoried wording). There is no guest reading that applies. Not a system reading.

## Summary

Of the 69 rows of the feature-parity table, with the readings recorded so far: 3 rows fully read (every system the row covers has at least one PASS reading), 47 partly read and 19 without a system reading (18 unread rows and the user documents). The round is still running, so these counts hold the readings recorded so far and will move as the round's later legs land.

Fully read: the 32-bit driver (row 1), the 64-bit build (row 2), and the F6 floppy with the Recovery Console (row 35).

Without a system reading: the BOS descriptor (14), UAS with streams (16), UAS under Windows' own driver (19), a UAS drive's own settings (22), a HID device's polling rate (31), the settings as guest readings (33), the by-hand install and update (34), media integration (36), USB4 hosts with no firmware connection manager (39), USB3 tunnels and Gen 4 recovery (40), the PCI-port filter and bridge windows (44), Thunderbolt networking (48), Setup with a deleted driver entry (53), Setup's Secure Boot / memory integrity / Windows 11 checks (55), libusb-win32 (57), the makers' non-free drivers (58), the controller names in a guest (62), XHCIQUAL (68), and the user documents as a system reading (69).

Failures that are open issues or round candidates: the Roland UM-ONE MIDI device installing but not starting on 2000 (problem 10, three jobs, rdc-usb-function-drivers); `rdcuehci.sys` not started on Windows 98 SE within 120 s (three jobs); Windows ME on EHCI writing 1 MB to a stick and the host reading back only 8 KiB (reproduced three times); XP with a real UAS bridge installing but the device not starting (several jobs); Windows 95 OSR2 losing a drive letter on a host unplug (two lanes); the serial FTDI adapter on 95 OSR2 failing its echo checks; the 7 x64 upgrade from xHCI98 not applying the upgrade step; and interrupt mode 4 on XP refused at the quiet step (the round's shake readings osgaps-msi-sk-xp-msix and its `-b`). Each is a round candidate until the owning lane judges it; the ones that map to an existing issue carry that issue's number in `docs/issues/README.md`, and the rest name the lane that owns the reading.
