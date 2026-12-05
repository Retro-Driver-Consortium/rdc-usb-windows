# Windows 98 first edition: Setup, xHCI and EHCI, devices

Emulator readings for roadmap tasks 20.1, 24.13 and 24.13-R (design record
0226). Every reading here is an emulator reading on one guest, single, QEMU
with TCG under `-icount shift=1`; nothing was read on a real machine.

## Setup of the guest

| Item | Value |
|---|---|
| Guest | Windows 98 first edition 4.10.1998 (`VER`: "Windows 98 [Version 4.10.1998]"), installed headless by `tests/guests/ntwdm/win98fe.py`; raw base SHA-256 `72f53be3fe26ecb73097a31f8084fbd4cf230a49a9be5b2c03696a7418ead2b7` |
| Machine | `-machine pc,acpi=off -cpu pentium3 -m 256 -icount shift=1`, a PIIX3 UHCI, an ICH9 EHCI with an ICH9 UHCI companion pair, a `qemu-xhci` with four USB 2.0 ports, the CD of the first edition on IDE 1 |
| Rig | `tests/guests/w98fe` (`fe9x.py`), raw logs kept under the run folders and named in the evidence list below |
| Package | the 0.1.2.0 base package with the installer programs of this branch's 98-up build in place (`SETUP.EXE` SHA-256 `bc24a7ee3afbc1861d3f532eb55a11f1c8ccf6955fc7878b2f5b134f69d94a61`); the driver images are the 0.1.2.0 release images |

## What the first edition did that no 98 SE guest does

1. **The base found no PCI bus.** Its Setup rejected QEMU's ACPI tables
   (`DETLOG.TXT`: "DetectACPIBIOS: ACPI BIOS on this computer is not
   compatible with Microsoft Windows"; "SetVar: PCIBUS=" empty), and the
   "Plug and Play BIOS" device stayed at problem 24. No PCI device, so no USB
   controller, was ever enumerated: the installer's `/list` read "0 present"
   for every controller type.
2. **Without ACPI tables the machine is accepted but is not enough.** Add New
   Hardware's detection (about an hour under `-icount`) found the IDE controller
   only. Choosing "PCI bus" by hand once (System devices, (Standard system
   devices), "PCI bus") made the first edition enumerate every PCI device and
   run its New Hardware wizards; the base the readings use is that base after
   its wizards, SHA-256 of the raw image the readings start from
   `8d4bef774220c5789c28903bd84758995ac13652283e6a8fe589c152c851f9e5` (kept as `w98fe-pci.img` beside the other 98 bases, with its README line). This is
   the emulated machine's firmware, not a finding about the edition on real
   hardware with a Plug and Play BIOS.
3. **Shutdown ends in a fatal exception 0D at `F000:0000B95A`** (the BIOS's
   power-off call) on this machine. A restart works and ends QEMU
   (`-action reboot=shutdown`), so every start of the rig ends with a restart.
4. **From the start after the hardware wizards, writing to COM1 from a DOS
   box reports "Write fault error writing device COM1"** though the port's
   device node is started and `SERIAL.VXD` loads. The rig sends its lines to
   QEMU's debug console (port 0E9h) with `RDE9.COM` instead.
5. **Its Run box takes seconds to open under `-icount`** and the Welcome window
   takes the focus, so the rig types nothing: a Startup file runs the start's job.

## Readings

| Reading | Result |
|---|---|
| Installer gate: `RDCUINST /list` | read on 4.10.1998: prints "Windows 4.10.1998", the package folder `D:\PKG\98-me`, the NUSB classifier "cleanly absent; profile none" and the EHCI line "this Windows has no EHCI driver" (the EHCI and xHCI boxes ticked, the UHCI box not offered) |
| Install: `RDCUINST /yes /usb /ehci` | read: the helper `RDCUDI.EXE` started on 4.10.1998 ("The helper works; it installs each device through Windows' own device installer"), installed the xHCI controller ("installed, restart pending") and the RDC EHCI driver on the EHCI controller ("done, restart needed"), staged `rdcuas`, `rdcumsc` with `rdcumsio` and `rdcuasio`; exit code 3 (restart). While it ran Windows showed **Insert Disk for `usbui.dll`**: the first edition has no `usbui.dll` (its CD holds none, `lgpusbui.dll` only), so `rdcuxhci.inf`'s copy of it cannot be satisfied; Skip File let the install continue (issue 0080) |
| Controllers after the restart | read: `PCI\VEN_1B36&DEV_000D` is "USB 3 Controller (Red Hat QEMU xHCI) (RDC)" and `PCI\VEN_8086&DEV_293A` "USB 2.0 Enhanced Host Controller (RDC)", each with its root hub (`RDCUXHCI_ROOT_HUB`, `RDCUEHCI_ROOT_HUB`), problem 0 and the started status of every working node; `RDCUXHCI.SYS` and `RDCUEHCI.SYS` in `SYSTEM32\DRIVERS`. The PIIX3 UHCI kept the first edition's own driver ("Standard Universal PCI to USB Host Controller"); two of the ICH9 companion UHCI had no driver bound after the guest's wizards |

## Device readings (install, usehs, uninstall, tree and use legs, after the restart)

Legs run through the guest queue (`tests/guests/w98fe/leg.py`), each on its own overlay of the installed system. The queued legs use an ICH9 EHCI with three ICH9 UHCI companions and a `qemu-xhci` with `p2=4,p3=4`; their package is the one named below (`SETUP.EXE` SHA-256 `75aa188923d2df87d0ace180986607498ef44308c3b012cdec058b8344a74175` in the logs), not the earlier package of the first table.

| Reading | Result |
|---|---|
| Install (unattended `/yes /usb /ehci`, the rebuilt installer, the hand-made package below) | read, PASS in 9 minutes: no Insert Disk dialog (the first edition's `rdcuxhci.inf` has no `usbui.dll` copy), installer exit code 3 (restart) |
| High-speed stick on EHCI | read, PASS: stick written and read back identical, EHCI controller and its root hub problem 0 |
| Uninstall | read, PASS: the uninstaller reported removing the RDC controller and hub nodes, the listed driver and INF files, the Tree and the Add/Remove entry, and exited with code 3; the `/list` after the restart showed the EHCI and xHCI controllers at problem 28. One run's shutdown was held by "This program is not responding" for the start's console; the rig now picks End Task as its fallback for a held shutdown |
| Tree: `/devices` | read: the first edition's list shows "QEMU QEMU HARDDISK (F:)" with `USB\VID_46F4&PID_0001\RDSTICK0001` (screenshot of the run). An earlier run's log reached `RD NOTE devices ended` and stopped after `RD LOG-BEGIN tree-devices`; the later runs, with the rig reading the redirected output differently, did not repeat it |
| Tree: `/eject` (safe removal) | read: the confirm "Stop a USB device" names USB mass storage (bulk-only) (RDC), USB disk (RDC) and QEMU QEMU HARDDISK; the result box says "Windows has stopped QEMU QEMU HARDDISK (F:). You can now unplug the device." The rig's scripted click confirmed the stop and the rig sent the Enter for the result box (`RD WANT pskey ret`); one Enter was also sent by hand to the live guest during this run, so this is not counted as a fully unattended reading |
| Bulk-Only stick and QEMU hot-unplug | read, PASS in start `u2` of the use leg: written and read back identical (`BOT.TAG` marker), and after `device_del` `info usb` no longer lists the stick. The same use leg failed its UAS check (below) |
| Keyboard | read, strong, PASS (the keyboard leg, `gq/kbd`, start `k1`): the key goes to the display console (QMP `input-send-event`, device `rdvga`, to which only the USB keyboard is bound), and the guest wrote `RD CHECK kbd PASS a key typed to the guest reached the console`. The same pass was read in start `u2` of the use leg; the first start's pass there is contaminated by hand-sent keys and is not counted |
| Mouse | read, weak: "QEMU USB Mouse" enumerated as `VID_0627&PID_0001` (`PROT_02`); the guest snapshot shows class Unknown with no driver entry for it, and QEMU's `info mice` keeps the PS/2 mouse active, so USB mouse movement was not shown |
| UAS disk | **not read; cause undetermined; not shown to be a driver fault.** Attempts: (1) bridge hot-plugged on the xHCI (`p3=4`) and (2) on the EHCI controller: `info usb` showed it at 12 Mb/s and the guest never enumerated it (`gq/use-u1u2-uas-fail`, `gq/uas-r2-hotplug-ehci-cancelled`); (3) bridge present from boot on the EHCI controller (`gq/uas`, cancelled): the guest enumerated it ("USB Attached SCSI Storage (RDC)") but the Add New Hardware Wizard stayed on its first page for more than 16 minutes with the rig's Enter every 15 seconds (65 identical captures over 16 minutes, last `a1-w074-wizard.png`). Control (`gq/botcold-c1`, cancelled): a Bulk-Only stick present from boot on the same EHCI port stalls on the same first wizard page the same way (21 identical captures over 5 minutes, last `b1-w028-wizard.png`, "USB mass storage (bulk-only) (RDC)"), while a Bulk-Only stick hot-plugged on the EHCI (leg `usehs`) and on the xHCI (use leg) passes. Both cold-attached devices stalled on the first wizard page on EHCI port 4, while a hot-plugged Bulk-Only stick passed on EHCI port 1 and in the xHCI use run; the cause of the cold-attach stall is undetermined and the evidence does not point at the UAS driver or its INF. Without `-icount` the first edition stops with "While initializing device NDIS: Windows protection error" (`gq/botcold-c2`, cancelled), the known reason for shift=1, so the timing test could not be run. For the hot-plugged UAS runs QEMU reported 12 Mb/s, the guest snapshots showed no UAS node and the jobs failed to find `UAS.TAG`. Whether the UAS disk on the first edition is a release 1 requirement is the maintainers' question |
| Class drivers beyond storage | not read |

## The package of these readings

The package used is a hand-made one: the 0.1.2.0 base package with the installer programs of this branch's 98-up build in place and `98-me\fe\rdcuxhci.inf` made by the same removals the package build makes, applied by hand. The final package comes from `scripts/make-packages.ps1` at the 0.1.3.0 batch build. A package check (`tests/test-checks.ps1`, "the first edition INF differs only at the usbui.dll edits") compares what `make-packages.ps1` ships with an independent reference transformation of the 98-me INF, byte for byte, in both package scopes.

## Evidence kept

Raw logs, screens and `host.log` per start, under `E:/rdc-usb-vm/w98fe/s3`,
`s5` and `leg1`, and the queued legs under `E:/rdc-usb-vm/w98fe/gq` (`install`, `usehs`, `uninstall`, `uninstall-job-ok-shutdown-held`, `tree`, `use-u1u2-uas-fail`, `kbd`, `uas`, `uas-r2-hotplug-ehci-cancelled`, `botcold-c1`, `botcold-c2`: NDIS protection error with -icount off); guest run folders, not tracked, kept until the merge.
