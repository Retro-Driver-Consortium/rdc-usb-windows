# A device's name from its product string: task 3.6 on seven systems

Roadmap task 3.6 reads "The device names: the name one of Windows' own INFs gives, else the device's product name." Its first case, a device named by an INF of Windows' own, was read in the exit matrix (`phase2-3-exit-matrix.md`): "USB Human Interface Device", "USB Mass Storage Device", "HID-compliant mouse" and the rest on all seven readings, with no device needing the second case. This record reads the second case: a device no INF names, QEMU's `usb-serial`, plugged into a root port with this project's package installed, on the seven systems of the exit matrix. Every reading is an emulator reading, in QEMU under TCG, and each is single. Nothing was read on a real machine.

## Answer

1. **On all seven systems the device carried its product string as its name.** The device tree (`E0CM.EXE tree`) listed `USB\VID_0403&PID_6001\1-0000:00:03.0-1` under "USB 3 Root Hub (RDC)" as "QEMU USB SERIAL", and its registry key's `DeviceDesc` was `"QEMU USB SERIAL"`, on 98 SE with NUSB, 98 SE without NUSB, ME, 2000, XP, Vista and 7. On ME the Add New Hardware wizard's first page showed "Windows has found the following new hardware: QEMU USB SERIAL" (screen `b2-w001-wizard`, read by eye).
2. **The name is the one `rdcuxhci.sys` answers, from the device's strings.** No driver was installed for the device on any system: the tree gave problem 28 on 98 SE (both images), ME, 2000 and 7 and problem 1 on XP and Vista, and the 98 SE key's `Class` was `"Unknown"`; so no INF supplied the name. `HcdDevicePdoPnp` (`src/wdm/rdcu_hcd_pdo.c`) answers `IRP_MN_QUERY_DEVICE_TEXT` with the PDO's `Text`, and with "USB Device" only when that is empty; `Text` is read from the device by `HcdDeviceReadText` (`src/wdm/rdcu_hcd_enum.c`) at the string index that rdc-usb-core's `XhciFuncTextIndexes` (`src/xhci/xhci_func.c`) picks, which for a device that is not a function of a composite device is the device descriptor's `iProduct` (byte 15) alone. QEMU's own account of the device (`info usb`, in `host.log`) gives its product as "QEMU USB Serial", in other case: that is QEMU's description of the model, not the string descriptor, which was not read on the host.
3. **Task 3.6 is ticked on these emulator readings and the exit matrix's.** With the matrix's readings of the first case, the task's full text is met on the seven systems of Phase 2, on emulator readings (questions 600 and 653).

## What was read

| | |
|---|---|
| Source | `dev` at `a64b6c7`; `src/wdm/core.commit` rdc-usb-core `6e960adf2fb5508bf0f8c4a43bbe308933fe1d9a`, `src/wdm/class.commit` rdc-usb-class-drivers `427c03e71f57afc5d51a094e2e22e9dd9fffec97`, each a detached checkout at that commit |
| Build | `scripts/build-wdm.ps1` (x86, release), `build-installer.ps1`, `build-tree.ps1` and `check-imports.ps1 -Flavour release`, each passing; `rdcuxhci.sys` 515,469 bytes, SHA-256 `c04c7fe58d7b067e1352f32c9d2d01a84c6772ff19bb1115ed53cfebaf0c63ab`, 76 imports within its list; `rdcuxhci.inf` `6b5d0d76b46de04915ce75650a5daa95f47040c722ac83c613ef23ddd8a63734`; `RDCUINST.EXE` `35f64271c5e73c9a83953df439171751ef8aa248810bb1fa25232f5dd73825c7`. The package made by `tests/guests/installer/make_pkg.py`, the release flavour; none of its INFs names `VID_0403` |
| Rig | `tests/guests/names/` (`run_names.py one`, one process per system), over the exit matrix's; `E0CM.EXE` built by `tests/guests/build-e0cm.cmd` |
| Emulator | QEMU 11.1.0, TCG, the matrix's machines (`phase2-3-exit-matrix.md`, "What was read"); `qemu-xhci` with four USB 2.0 root ports; `usb-serial` on root port 1, full speed, a null character device behind it, `always-plugged` |
| Guests | the matrix's base images, read only, each on a fresh overlay: Windows 98 SE (4.10.2222 A) with NUSB 3.3 and without NUSB, ME (4.90.3000), 2000 SP4, XP SP3, Vista SP2 and 7 SP1, all x86 |
| Phases | the install (`RDCUINST.EXE /yes`, exit 3 on all seven); after the cold start the controller "USB 3 Controller (RDC) (Red Hat QEMU xHCI)" problem 0, the device plugged, Windows' wizard walked to its end by the host, then after 120 s the tree and `regedit /e` of the device's `Enum` key |
| Durations | 98 SE 1,205 s; 98 SE without NUSB 665 s; ME 505 s; 2000 547 s; XP 1,017 s; Vista 1,000 s; 7 1,030 s; each reached `END` in three starts (set-up, install, names) |

## Notes

1. **A first attempt without `always-plugged`.** On 2000, with the device on a null character device and that property off, no device appeared under the root hub in the tree 120 s after the plug. The attempt on 98 SE begun the same way had plugged the device and was stopped before its tree was read; the one on XP was stopped during its install. Those folders were not kept. The readings above were all made with the property on, from fresh overlays.
2. **Not read:** a device with no product string (the answer "USB Device"), a composite device's functions named by their interface strings, a device behind a hub, and the 64-bit systems.
