# USB Tree guest readings: initial four-system runs and release-candidate runs

`RDCUTREE.EXE` and `rdcuxhci.sys` (release) built from this branch, installed by `RDCUINST.EXE /yes` and read on Windows 98 SE, ME, 2000 SP4 and XP SP3 in QEMU under TCG (roadmap tasks 12.3 and 12.5). Every reading here is an emulator reading. 98 SE and XP were read in one full run each, ME and 2000 in two; a step read in one of them only is called single. How a run works is in `tests/guests/tree/README.md`.

## Answer

No defect of the Tree's was read, and none of the driver's.

| | 98 SE | ME | 2000 SP4 | XP SP3 |
|---|---|---|---|---|
| `/report` before and after a restart | exit 0; as plugged | exit 0; as plugged | exit 0; as plugged | exit 0; as plugged |
| `/snapshot`, two sets of four files | exit 0 | exit 0 | exit 0 | exit 0 |
| `/probe` | exit 0, the driver answered | the same | the same | the same |
| Counter names, all 366 | the last lines seen (note 2) | the last lines seen (note 2) | 366 of 366 | 366 of 366 |
| `/restart` of an id no device has, and of the PCI-to-ISA bridge | refused, exit 2 each | the same | the same | the same |
| `/restart` cancelled | exit 1, nothing restarted | the same | the same | the same |
| `/restart` with the stick plugged | refused, exit 1 | refused, exit 1 | restarted (below) | restarted (below) |
| `/restart` with a file open on the stick | not applicable | not applicable | exit 3, not restarted (single) | exit 3, not restarted |
| `/restart`, hub, keyboard and mouse in place (2000 and XP: the stick too) | exit 0, twice in the run | exit 0, four times in two runs | exit 0 (run 1); exit 3, restarted (run 2; note 3) | exit 3, restarted (note 3) |
| The window's Action > Restart Controller | "Controller restarted" (single) | "Controller restarted" (single) | "Controller restarted" (single, note 4) | not read (note 4) |
| Keyboard, mouse behind the hub, stick after each restart | worked (the stick after the first and the window's) | the same | worked | worked |
| `/eject` of the stick | exit 0, twice | exit 0, twice in run 2 (note 5) | not asked | not asked |
| Quick save by Ctrl+Alt+F11 | every file saved | every file saved, twice | every file saved, twice | every file saved, "Quick save done" |
| `/acpi` | four tables saved | four tables saved, twice | refused: no way to read them | four tables, from the registry |
| `/acpi` with `RdcUsbAcpiTables` 0 | refused, nothing saved | the same, twice | not asked | not asked |

What held on every system:

- **The report against what was plugged.** The controller `1B36:000D` under `rdcuxhci`; "Root hub - 4 ports (4 USB 2.0, 0 USB 3)"; port 1 "USB Human Interface Device", High Speed (QEMU's keyboard is a high-speed device on `qemu-xhci`); port 2 "USB Hub (RDC)", Full Speed, its eight ports listed, "QEMU USB Mouse", Full Speed, on its port 1 and the others empty; port 3 the stick with its letter, High Speed, "[can be stopped]"; port 4 empty. The same after the restart. QEMU's own list (`info usb`) gives those ports and speeds.
- **The snapshot.** `schema 6, 104-byte header`, release flavour, `ExtensionBytes 117776`, the size of every `.B0`. Its slot table has the four devices at their ports, routes (the mouse at route 00001 below port 2) and speeds. Every counter a snapshot named stands in the core's `XHCIHC_COUNTERS` by that name, and each counted its nonzero words of 366 (70 to 73 of them). The counts of the timers the core's record 0034 appended are among them by name (`TimerLateMax[0]`, `TimerLate[12]` and others). A snapshot after the restart counts from the new start (its `WatchLooks` lower than the first's where the restart came last).
- **The refusals** named the reason: "No xhci98 controller has the instance ID ..."; on 98 SE and ME "Drive G: is on USB 3 Controller (RDC) (Red Hat QEMU xHCI), so the controller is not restarted. Unplug the drive's device, and then restart the controller."; the devices worked after each, the stick written and read.
- **The question** listed the devices that would disconnect, with their ports and kinds, and where the stick was plugged the line on open files.
- **The stick's files.** In every full run each 1 MiB file written to it (one before the first reading, one before the restarts, one after a refusal, one after the restart, one after the window's) compared equal in the guest and, read back on the host, by SHA-256.

## Notes

1. **The restart's answers.** 98 SE and ME: "Windows removed USB 3 Controller (RDC) (Red Hat QEMU xHCI) and looked for it again. It has started again. It is running." 2000 and XP: "Windows accepted the restart request ... It has started again. It is running."
2. **Counter names.** `/snaptest -selftest-counters` prints every word of the block by name. Its output on 2000 and XP, held to the fields of the core's header in order: 366 of 366 as the header, and the two words past the block `counter 366` and `counter 367`. On 98 SE and ME it has no redirected output and shows the end of the text in a box: `TimerLate[31]` 366, `counter 366`, `counter 367`, "368 of 368 nonzero". The other names there were seen where a snapshot's counters were not zero. It is the same program file on the four systems.
3. **A file open on the stick (2000 and XP).** "Windows accepted the restart request for USB 3 Controller (RDC) (Red Hat QEMU xHCI). The tool saw no new start of it. It is running. Windows asks for the computer to be restarted. Windows has marked USB 3 Controller (RDC) (Red Hat QEMU xHCI) to be finished at the next restart of the computer. A program may be using one of its drives: close it and try again, or restart the computer." The file closed, the devices worked; the next `/restart` restarted the controller and said "It has started again. It is running. Windows had marked USB 3 Controller (RDC) (Red Hat QEMU xHCI) to be finished at the next restart of the computer before this request.", exit 3. In 2000's first run, where the question for the open file had opened without the focus and was cancelled, the `/restart` after it ended with exit 0 and "Controller restarted".
4. **The window.** On 2000 it was driven by hand in run 2, after the scripted keys had missed it (the window opened without the focus, started from a program with no window), with the stick, keyboard and mouse in place; after it the four devices were there, the USB mouse was QEMU's active mouse and a line typed with the USB keyboard arrived. On XP and in ME's first run the scripted keys did not select the controller and nothing was asked; the window's tree was the report's on both.
5. **ME's first run:** the host's keys chose Cancel in the two `/eject` questions ("Cancelled", exit 1), and the stick was then unplugged mounted; the restarts after it held as in run 2.
6. **Firmware tables.** 98 SE and ME: `RSDP1.DAT`, `RSDT1.DAT`, `FACP1.DAT` and `DSDT1.DAT`, read by `rdcuxhci.sys`; each one's length and checksum hold and its bytes are in the guest's memory as QEMU dumped it. `TABLES.TXT` lists APIC, HPET and WAET as not saved, by their headers, and this machine has no SSDT. With `RdcUsbAcpiTables` 0 and the controller restarted: "No tables were saved: rdcuxhci.sys did not read them: RdcUsbAcpiTables is 0.", exit 1, the folder empty. XP: `DSDT1.DAT`, `FACP1.DAT`, `FACS1.DAT` and `RSDT1.DAT` from the registry. 2000 runs without ACPI here (`-machine pc,acpi=off`): "No tables were saved: this Windows gives programs no way to read the firmware (ACPI) tables. XP x64, Vista and later do."
7. **Two starts stopped outside the Tree's readings.** Once on ME and once on 98 SE (with NUSB), at the first plug of the stick, the poller's MS-DOS box waited and did not go on (ME: in `CHOICE`, 12 minutes; 98 SE: 55 minutes), while Windows' clock, its Run box and (98 SE) new programs worked. On 98 SE a `/report` run by hand then ended: the Tree listed the four devices as plugged, the driver's `TransfersSubmitted` and `TransfersCompleted` differed by 4, as in the readings that went on, and QEMU's stick had served 3 reads. So no request was seen waiting at the driver on 98 SE; on ME nothing was read. Issue 0016's shape was not established. On ME a `/report` started from Run showed nothing within 60 seconds. Windows logged off and switched off on 98 SE when asked. Four other first plugs (98 SE twice, ME twice) went on. Not diagnosed further. Issues 0016, 0020 and 0021, which concern `rdcuehci.sys`, were not otherwise seen.
8. 98 SE's third start ran ScanDisk ("Windows was not properly shut down"), which the host's Escape keys ended; the readings followed it.

## What was read

This repository at `bec840a` (the test record's own commit changes no build input), built with `scripts\build-wdm.ps1 -Arch x86 -Flavour release`, `scripts\build-tree.ps1` and `scripts\build-installer.ps1` against rdc-usb-core `9940f4ba5f5deb0ffaadf1314b49ee73ba49e3c4`, the commit `src/wdm/core.commit` names, and packed with `tests\guests\installer\make_pkg.py`.

| File | SHA-256 |
|---|---|
| `rdcuxhci.sys` (x86, release) | `8d1effe0ee0e10233cd4aeb174e774c118143fe29a80bc07568daf7d9946656d` |
| `rdcuxhci.inf` | `6b5d0d76b46de04915ce75650a5daa95f47040c722ac83c613ef23ddd8a63734` |
| `RDCUTREE.EXE` | `2144b5ff27800ca02786329579362a0901c73b9c6b9898d60c7759b132adb54f` |
| `RDCUINST.EXE` | `01d967dffc8672fa1dfd322e76e7330a445d47765aa49ce142dd19f4048a9eff` |

QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), each guest the machine of `tests/guests/run_e0.py` for its system, `-device qemu-xhci,p2=4,p3=0`, the disk a qcow2 overlay. The images, only read:

| System | Image (xHCI98's working tree) | SHA-256 |
|---|---|---|
| 98 SE 4.10.2222 A with NUSB 3.3 | `vm/t26/win98-clean.qcow2` | `827f89f593c70f0cc310dd3a73b8c8f5c4ddebfb45c2ed5aed4fb876150d56ee` |
| ME 4.90.3000 | `vm/t37me/winme-stock-base.qcow2` | `4578c938fb42e9732727039984d4c86ac80d044517e2d1b5afd4a5787749b7b2` |
| 2000 Professional 5.0.2195 SP4 | `vm/t26/win2k-clean.qcow2` | `6c77e4f02bcdd251b25f2551646a62a5db8cd6f0b6173b15f29838037ccf32df` |
| XP Professional 5.1.2600 SP3, two processors | `vm/t28pre/winxp-base.qcow2` | `533887683b6f368cfb6fe5a198b305a6d709ec97f5d3e524ccdffbab01ad236d` |

Runs given up and not counted above: one on 2000 (the host took a box already open for the desktop), one on 98 SE (an empty argument passed to the Tree, "Unknown switch"), and the two of note 7.

## Not covered in the initial four-system reading

The connection manager's log and snapshot (`rdcucm.sys` ran on none of these guests), so task 12.5 stays open. The restart's own administrator questions (Run As on 2000 and XP, the elevation on Vista and later), a controller that has stopped or is closed off, Setup running, a drive Windows cannot place and a network adapter on 98 SE and ME: the host suite's alone (`test_trrst`, `tree-answer-suites.md`). The tray icon's restart. Vista and later, and every amd64 system. The Tree restarts controllers only: it has no restart of one device. `File > Save Report`, `Save Snapshot` and `Save Firmware Tables` in the window: the command line's alone. A real machine.

## Release-candidate readings of the Tree on more systems and in the window

Emulator readings in QEMU on the release candidate's packages (the connection manager's `pkg-cm` set), each run through the rigs of `tests/guests` (`tree`, `cmdline`, `ctlown`, `tray`, and the new `treewin`). Single readings unless said. Nothing here ticks a `-R` task: each task's full text is still open, as the last column says.

| Task | System | What ran | What was read | Still open |
|---|---|---|---|---|
| 12.7-R, 11.14-R | XP SP3, Vista, 7 | `cmdline` leg | 18 of 18 items each: `/devices` listed the stick as stoppable, `/eject "id=..."` stopped it (its drive gone), `/devices` after it said stopped, the script installer's `/set`, `/list /set` and its refusals | 2000 (the run did not end: it stopped after `t-devbox`, 9000 s timeout, not read again), 98 SE and ME (initial readings covered eject by instance ID only), the x64 programs, the Thunderbolt and USB4 device cases, and the Tree's own `/set` and `/setlevel` on the candidate (the `cli` scenario of `treewin`, written, not run) |
| 12.8-R | ME | `ctlown` leg | the QEMU xHCI named `(rdcuxhci)` and Windows' own PIIX3 UHCI named `(uhcd)`, row, details and `Driver:` line agreeing, none called Windows | 98 SE: see below; a maker's driver |
| 12.6-R | 98 SE (NUSB base) | `tray` leg | 12 items PASS and the pop-up in the balloon's place kept as a screen ("A USB device can run faster": the stick at Full Speed behind QEMU's full-speed hub): the Run value written, the old value removed, the icon green, red, green again, `/notray` and `/uninstall`. The first judgement of the icon's green failed: the 256-colour display shows 0,168,87, which `tray_check.py` did not accept; it does now and the same run's screens pass | ME (the run did not end: the poller kept answering Windows' wizards, 73 minutes, still running when this was written), the notice of a port on hold |
| 12.5-R | XP SP3 | `tree` rig, run on the candidate | report, snapshot twice, counter names 367 of 367, firmware tables, quick save, restart: as the readings above | the connection manager's |
| 12.2-R | XP SP3 | `treewin`, first run | from the window: the stick selected, Safely Remove asked its question ("Stop QEMU QEMU HARDDISK USB Device (F:)?" listing three devices) and, answered, "Windows has stopped ... You can now unplug the device." and the tree showed it stopped | the icon's menu (its keys reached the desktop; a rig fault), a tunnelled device |
| 12.1-R | XP SP3 | `treewin`, first run | the window's tree: the controller, the log and PCI items, the root hub with four ports, the keyboard, the hub with the mouse, the stick, port 4 empty; the status bar "4 USB devices, 0 Thunderbolt/USB4 devices" | every other system; links and tunnels, descriptors and PCI configuration (the rig's selection steps did not reach them) |
| 12.3-R | Vista, 7 | `tree` rig | install, report, snapshot, probe, firmware tables, refusals, devices after each: as XP. The restart's confirmation was answered Cancel every time ("Cancelled; nothing was restarted", exit 1), also after the rig's key change (Tab, Enter), and again in the limited-token run, so no restart was read on Vista or 7 and the administrator question was never reached | the restart itself and its administrator question |

### Faults found

- **Rig.** The `treewin` first run lost the Tree's focus to Explorer windows that a plugged drive opens, so its scenarios after the first ran against the wrong window (fixed in the rig: the guest closes them and keeps the Tree in front; not read again). Its keyboard path to the notification area landed on the desktop (replaced by pointer clicks, `pointer.py`; not read). The first runs of `ctlown` and `tray` on 98 SE and ME found the package without its `test` folder (staged now). The Vista and 7 restart answer is not understood: Tab then Enter still ends on Cancel; the focus at the box's start there needs a screen reading before the key is chosen.
- **Product.** On 98 SE with NUSB the report listed the xHCI controller only: Windows' own PIIX3 UHCI and its root hub, which the device tree shows, were not in `/report` (`ctlown`, item `VEN_8086&DEV_7020` not in the report). ME, with Windows' own driver, lists both. Not diagnosed; a run on 98 SE without NUSB is queued and deferred.
- **Older systems.** The leg for the Tree on NT 3.1 to 4.0 and Windows 95 (`tests/guests/winwdm-usbd/run_oldtree.py`) is written and its host tests pass; its first runs stopped at once for a missing rig module, which is staged now. No guest has read it, so task 19.3-R is open.

### What was run

The release candidate's `RDCUTR32.EXE` (SHA-256 `8d9cacf6f62d74fd5b6f9e9268cf757a365985fb3e8e5ed6037050531ebcfb37`) and `rdcuxhci.sys` (`bfbf7a92453066983f933753d196542b359ac1ee95532b7e04bde017f5a5a506`) from its `pkg-cm` set, installed by `RDCUINST.EXE /yes`. Bases: `win98-clean.qcow2` (98 SE with NUSB 3.3), `winme-stock-base.qcow2`, `winxp-base.qcow2`, `vista-base.qcow2`, `win7-base.qcow2`, only read. QEMU as the rigs name it.
