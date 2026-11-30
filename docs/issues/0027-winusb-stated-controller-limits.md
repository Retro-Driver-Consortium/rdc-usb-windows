# 0027 - Controller and hardware limits WINUSB's documents state

**State:** open, as facts to check. Each limit below is a statement in WINUSB's or WINUSB 1.4's own documents; none was read on a machine or an emulator by this project, and none is a defect of this repository's code. Nothing is changed. They are inputs to rdc-usb-core's controller quirk work and to the older systems' phases (roadmap tasks 6.5 and 18.6, "With the older systems' phases"), each to be checked before use.

## What the documents state

Sources, as read: WINUSB 1.2 (https://github.com/ages2001/WINUSB, commit `931b07fed072d1234be0c9c70c0760d43a746722`), `MANUAL.md`, "Real hardware notes (Intel / AMD / others)", "Tests" and "Known limitations"; and WINUSB 1.4 (its NT line, as it stood at 1.3; https://github.com/ages2001/USBNT, commit `bf571d257a2d3527edfa154f171f9290072ec799`), `README.md`, "Testing" and "Known limitations". The text of neither is copied here.

Limits of the controller cores and the hosts that run them, which this repository takes (the UHCI, OHCI, EHCI and xHCI cores come through rdc-usb-core; `src/vxd` and `src/nt` host them):

| Limit | Stated by | Bears on |
|---|---|---|
| An AMD-8111 EHCI is broken and is not used; its ports work through its OHCI companion | WINUSB 1.2, "Real hardware notes" | The EHCI core and the choice of controllers to take (tasks 6.5, 18.6) |
| Etron EJ168 and EJ188 and Fresco Logic FL1000 and FL1009 xHCI controllers have broken streams, so UAS disks use Bulk-Only there | WINUSB 1.2, "Real hardware notes" | xHCI streams and UAS (task 6.5; rdc-usb-core) |
| Renesas uPD720201 and uPD720202 cards with no firmware ROM need a firmware loader; its log says so. xHCI98 has no firmware loader (`roadmap.md`, "Learned from WINUSB and WINUSB 1.4") | WINUSB 1.2, "Real hardware notes" | A loader would be an improvement (Phase 22); the firmware is a third party's file and is never tracked |
| On Intel 7 series (Panther Point) xHCI some boards may hang at a restart after Ctrl+Alt+Del, a known chipset erratum; its work-around is to turn the EHCI to xHCI port routing off | WINUSB 1.2, "Known limitations" | The Intel port switchover (design record 0003, section 15.7; question 502; `using/settings.md`) |
| Intel's EHCI and xHCI port switching is untested against an Intel controller: QEMU's xHCI is not one | WINUSB 1.4, "Known limitations" | The same |
| An IRQ is used only when no other PCI device shares it and the ELCR shows it level triggered; on shared lines the controller is polled with its INTx output off, and a line that keeps firing with interrupts that are not the driver's is dropped and polled | WINUSB 1.2, "Real hardware notes" | The hosts' interrupt use (`RdcUsbUseInterrupts`) |
| A BIOS that does not answer the ownership handshake of EHCI or xHCI within a second is overruled; its keyboard emulation in SMM may keep running and disturb a notebook's PS/2 keyboard | WINUSB 1.2, "Known limitations" | The BIOS hand-over (task 18.6) |
| The drivers were verified in QEMU and by code review; the fixes for particular Intel and AMD hardware were written from the Linux drivers and the datasheets, not tried on that hardware | WINUSB 1.2, "Known limitations" | Every WINUSB-derived controller fix: a source for a quirk is not a reading of it |
| WINUSB 1.4's own test record is in QEMU (NT 3.1 SP0, NT 3.51 and NT 4.0 SP6 among its guests), with one real machine named, an Intel i7-3770 system | WINUSB 1.4, "Testing" | The test plan's real machines (`testing/test-plan.md`) |
| Thunderbolt and USB4 in WINUSB 1.2: the NHI, the connection managers and the tunnels were not tried on real hardware, and QEMU does not emulate them; the PCIe hot plug and NVMe path was verified in QEMU; no DisplayPort tunnels, no host-to-host links | WINUSB 1.2, "Known limitations" | Phase 9 and task 18.5 (xHCI98's connection manager is this project's, not WINUSB's) |
| Thunderbolt and USB4 in WINUSB 1.4: tested against a QEMU model only, no real controller; no DisplayPort tunnels, no host-to-host (XDomain) networking, no NVM firmware updates; discrete Thunderbolt 3 controllers the BIOS powers off while nothing is connected are not used; hot plugged controllers and drives are polled | WINUSB 1.4, "Known limitations" | The same |
| When SeaBIOS (QEMU only) uses a USB keyboard or mouse at boot, its USB polling in SMM can stop the machine while Windows 2.x starts and can close the DOS boxes of Windows 95, 98 and ME; real BIOSes hand the controllers over properly (BIOS and OS semaphore, SMIs off) | WINUSB 1.2, "Known limitations" | Emulator readings that boot from SeaBIOS with a USB keyboard or mouse; the BIOS hand-over (task 18.6) |

## Not taken here

The limits WINUSB's documents state for parts this repository does not carry stay with the repository that has the part: the DOS and Windows/386 2.x limits, the DOS mouse and file system limits, and the touchpad, camera, USB audio and I2C limits (rdc-usb-dos and rdc-usb-class-drivers).
