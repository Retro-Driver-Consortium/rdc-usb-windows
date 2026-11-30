# rdcuehci.sys, release flavour from the package's folders: Device Manager's disable on Windows ME

What `rdcuehci.sys` in its release flavour does on Windows ME when it is installed from the package's `98-me\` folder as `scripts\make-packages.ps1` makes it, and Windows ME's own Device Manager disables and enables the controller with a stick mounted (roadmap tasks 24.4 and 24.8; issue 0020's other case). Every reading here is an emulator reading, in QEMU under TCG, and it is single. The same flavour from `nt-x86\` on Windows 2000 SP3 is not read yet in a guest (see "Not read").

## Answer

- **Windows ME, `98-ME\`, release flavour: the wizard took `RDCUEHCI.INF` from the package's folder, and two disables and two enables of the controller by Device Manager, each with the stick mounted, stopped nothing.** At the first disable the controller's devnode went to problem 22 and the driver's root hub, the stick and its `USBSTOR` and `SCSI` devnodes stopped (problem 0, the started flag clear); the full-speed keyboard on a companion typed while the controller was disabled, both times. After each enable the stick was written and read (`RDSTICK.BAT` PASS) and the keyboard typed. Issue 0020's stop at a disable with a stick mounted did not appear in these 2 disables; 2 is a count of single readings, not a rate.
- **The rest of the reading: the start with the driver, the stick, the keyboard and mouse, the shut down.** Two starts with the driver reached the desktop with no fault (issue 0021: 0 in 2); the stick was written and read 4 times with the driver's data path (one more run, the first, reported FAIL because its comparison logs could not be created, the copy's result not verified: see step 3), and the 4 files written were equal to the medium's on the host after QEMU had ended; a shut down from Windows ended QEMU at the end of each start.
- **2000 SP3, `nt-x86\`, release flavour: not read yet in a guest.** Its restart and shut down with the driver loaded are the open part of tasks 24.4 and 24.8 on 2000; the base's msgina message (`ehci-base-images.md`, question 235, and its section "The msgina message looked into") stood at most starts of the base on a loaded machine.

| | ME, release, `98-ME\` |
|---|---|
| Install | Add New Hardware wizard, "PCI Universal Serial Bus", Specify a location `D:\98-ME`: "USB 2.0 Enhanced Host Controller (RDC)", `D:\98-ME\RDCUEHCI.INF`; restart question, Yes |
| Starts with the driver | 2, each to the desktop with no fault |
| Full-speed keyboard on a companion | `K515151`, then `D525252` and `D545454` with the controller disabled, `E535353` and `E565656` after the enables |
| Stick through the device layer | 4 script runs PASS (`RAND2.BIN` to `RAND5.BIN`), drive letter E:; all 4 equal on the host |
| Device Manager disable, stick mounted | 2, no stop; the controller problem 22, the root hub and the stick's devnodes stopped |
| Device Manager enable | 2; the stick and keyboard worked after each |
| Shut down | from Windows, QEMU ended, twice |

## What was built

This repository at `964be266` (`dev`, on the branch of this record), on the second build machine: `scripts\build-ehci.ps1 -CoreDir <rdc-usb-core at 46435a5b746504b6a86edb1f8444900bfd0ddb0e>` (the commit `src\wdm\ehci\core.commit` names), `scripts\build-wdm.ps1 -CoreDir <rdc-usb-core at 6e960adf2fb5508bf0f8c4a43bbe308933fe1d9a>` (`src\wdm\core.commit`), `scripts\build-class.ps1` and `scripts\make-packages.ps1 -NoFloppy`, both with `-ClassDir <rdc-usb-class-drivers at 334f1052b558c3ea802310201378b3e73f8e13ed>` (`src\wdm\class.commit`); MSVC 6.0, the Windows 2000 DDK and WDK 7.1 as `docs/build-and-test.md` names them. All four scripts exited 0. `build-ehci.ps1` reported 0 compiler or linker warning lines for both flavours and the INF's line rules held; `make-packages.ps1` made both flavours' folders and said that `tools\rdcuinst` was not made (no installer build was run). No change to any build input. The later change of `src/wdm/ehci` for issue 0029 (the root hub device object at the controller's removal on 2000 and XP) is not in this build.

| File | Bytes | SHA-256 |
|---|---|---|
| `rdcuehci.sys`, release (`out\pkg\release\98-me\` and `nt-x86\`) | 137,741 | `edaa464a2507ccb58bc905c4608aef2c79283ebf2f9a2e6fbf2058f5e99e8613` |
| `rdcuehci.inf` (`out\pkg\release\98-me\` and `nt-x86\`) | 5,071 | `f2652c0ccdbf45513e137493e1f2e54166f74b695c0c17d30ca760ca43054b75` |
| `E0CM.EXE` on the medium (not run in this reading) | 49,152 | `239b1270d92b2ab909d34d9f8cb11fa955ad42d016e11deab82f24d707a0dfe4` |

The `98-me\` folder was copied whole to the guest's medium as `98-ME\` (`rdcuehci.inf`, `rdcuehci.sys`, `rdcuxhci.inf`, `rdcuxhci.sys` and the three class INFs), and the wizard was pointed at it.

## The guest

QEMU 11.1.0, `qemu-system-i386`, TCG, headless, on the main build machine (the second machine's guest limit was reached for more than 20 minutes). Base: xHCI98's `vm/t37me/winme-stock-base.qcow2` (Windows ME 4.90.3000), through a new qcow2 overlay deleted after; no base was written. `tests/guests/rdcu-9x/vm9x.py new` and `start --controller ich9`: `-machine pc -cpu pentium3 -m 256`, standard VGA, `ich9-usb-ehci1` at 00:1d.7 with `ich9-usb-uhci1` to `3` as companions, the medium (`vvfat` over a folder, writes discarded) on IDE 0 slave, COM1 to a file, `isa-debugcon` on port E9h (0 bytes at each start: the release flavour writes no log), `-action reboot=shutdown`. Devices over QMP once the desktop was up: `usb-kbd` and `usb-mouse` at full speed (`usb_version=1`) on root ports 1 and 2, the stick (`usb-storage`, serial `RDSTICK0001`) on port 3. The guest scripts are those of `tests/guests/rdcu-9x/guest`; `RDKBD.BAT` typed with the USB keyboard alone.

1. **First start.** ME installed the companions ("Standard Universal PCI to USB Host Controller") and asked for a restart: Yes, QEMU ended.
2. **Second start: the install.** Add New Hardware wizard for "PCI Universal Serial Bus": Specify the location, Removable Media cleared, Specify a location `D:\98-ME`; it found "USB 2.0 Enhanced Host Controller (RDC)" at `D:\98-ME\RDCUEHCI.INF`, installed it ("Windows has finished installing the new hardware device") and asked for a restart: Yes.
3. **Third start, the first with the driver.** Desktop, no fault. Keyboard and mouse plugged on ports 1 and 2: `RD KBD K515151`. The stick on port 3: ME showed its tray icon. The first `RDSTICK.BAT` run reported FAIL for both checks with every log file missing: the script writes its `fc` output to `C:\RDC`, which `RDSNAP.BAT` makes and which did not yet exist on this overlay; the copy was made (`RAND1.BIN`, 1,048,576 bytes, in the next run's listing of the stick) but its result was not verified (a failure of the script's set-up, not counted as a driver result). `RDSNAP.BAT D stick1`, then `RDSTICK.BAT`: write and read PASS (`RAND2.BIN`). The devnodes (`HKEY_DYN_DATA`, problem and started flag): the EHCI's PCI devnode, `USB\RDCUEHCI_ROOT_HUB\...`, `USB\VID_46F4&PID_0001\RDSTICK0001`, its `USBSTOR` and `SCSI` devnodes, the three companions and their root hubs, the keyboard and mouse and their `HID` children, each problem 0 and started.
4. **Device Manager's disable, the stick mounted.** System Properties, Device Manager, Universal Serial Bus controllers, "USB 2.0 Enhanced Host Controller (RDC)", Properties ("This device is working properly"), "Disable in this hardware profile" ticked, OK: no stop; the tray's stick icon went and Device Manager showed the stick's disk crossed out. `RD KBD D525252` typed with the controller disabled. `RDSNAP.BAT D disabled`: the EHCI's devnode problem 22, not started; the driver's root hub, the stick, its `USBSTOR` and `SCSI` devnodes problem 0, not started; the companions, their root hubs, the keyboard, the mouse and the `HID` children started.
5. **Device Manager's enable.** Properties ("This device is disabled. (Code 22.)"), the box cleared, OK: the tray's stick icon came back. `RD KBD E535353`; `RDSTICK.BAT` PASS (`RAND3.BIN`); QEMU listed the keyboard and mouse at new addresses (4 and 5) and the stick at 0.1.
6. **The second disable and enable, the stick mounted again.** The same steps: no stop at the disable; `RD KBD D545454` with the controller disabled; Device Manager listed the controller, its root hub and the stick crossed out; after the enable `RDSTICK.BAT` PASS (`RAND4.BIN`). The first token typed after this enable (`E555555`) did not arrive on COM1 and the System Properties window was found closed; that the keys went to that window rather than to the Run box is inferred, not shown. A second token, `E565656`, arrived. `RDSNAP.BAT D after`: the controller, root hub, stick, `USBSTOR`, `SCSI`, keyboard, mouse and `HID` devnodes problem 0 and started. Shut down from Windows (`SHExitWindowsEx 1`): QEMU ended; `RAND2.BIN` to `RAND4.BIN` equal to the medium's `RAND.BIN` on the host (`vm9x.py readback`, its output kept with the logs).
7. **Fourth start, the second with the driver** (a cold start): desktop, no fault; the stick plugged at the desktop, `RDSTICK.BAT` PASS (`RAND5.BIN`); shut down from Windows, QEMU ended; `RAND5.BIN` equal on the host.

## What a maintainer may want to see

1. **Issue 0020's other case, Device Manager's own disable with a stick mounted, read for the first time with the release flavour: 0 stops in 2.** The readings of `rdcuehci-dev-readings.md` (qemu flavour, an earlier `dev`) saw a stop at the first Device Manager disable; these do not show what changed, and two single readings do not show that it cannot happen.
2. **The package's `98-me\` folder installs as it is made**, the wizard choosing `RDCUEHCI.INF` among the folder's other INFs.
3. **2000 SP3's restart and shut down with this flavour are still unread**, and wait on a quiet machine for the base's msgina message (`ehci-base-images.md`).

## Not read

- Windows 2000 SP3 from `nt-x86\` with this flavour: install, restart, shut down, Device Manager's disable (not read yet in a guest).
- `E0CM.EXE`'s disable on ME with this build (read with an earlier build in `rdcuehci-release-readings.md`), a move to another port, the stick on `usb-ehci` alone, Windows 98 SE.
- The mouse's motion: a relative move was sent at step 3 and the pointer was not seen in the next screendump; the mouse's devnode and its `HID` child were started (step 3).

Kept, with the run disks deleted: the serial captures, the QEMU command lines, the lists the scripts sent and the screendumps the text above reads, in the guest's work folder.
