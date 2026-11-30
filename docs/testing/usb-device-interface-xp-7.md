# The USB device interface on every device: roadmap task 3.4 on Windows XP and 7

Design record 0014, section 1.2 (option (a)), read with the exit matrix's rig (`tests/guests/matrix/`, `run_matrix.py all --guests xp,7 --jobs 2`) on Windows XP and Windows 7 SP1 x86 with the current tree: the three USB interface keys each devnode is registered under. Both are emulator readings, in QEMU under TCG, and each is single. Nothing was read on a real machine. Record 0014's own readings are of 2000 and 7 (`usb-interfaces-and-bandwidth-page.md`); this one adds XP and reads 7 again.

## Answer

The rule holds on both systems, as Windows' own stack registers the interfaces:

1. **The device interface** (`GUID_DEVINTERFACE_USB_DEVICE`) names the keyboard, the mouse and the stick (`USB\VID_0627&PID_0001`, `USB\VID_46F4&PID_0001\E0STICK0001`) and the composite parent (`USB\RDCUXHCI_COMPOSITE&VID_46F4&PID_0002`), at each place they were plugged (root port and behind the hub): 7 entries on XP, 9 on 7 (the two further are `VID_14DD&PID_1005` of the base image's own history).
2. **The hub interface** (`GUID_DEVINTERFACE_USB_HUB`) names this driver's root hub (`USB\RDCUXHCI_ROOT_HUB`, two instances: the second after the controller's removal and rescan) and its hub (`USB\RDCUXHCI_HUB&VID_0409&PID_55AA\314159-0000:00:03.0-1`). On 7 the key also holds Windows' own root hubs and a `VID_04B4&PID_6560` hub of the base image's history, which Windows' stack registered under the hub interface alone.
3. **The host controller interface** names the `qemu-xhci` (`PCI\VEN_1B36&DEV_000D`); on 7 also the base image's ICH controllers.
4. **Neither** the root hub nor the hub is under the device interface, and no device is under the hub interface: no devnode of this driver is under both. So "every device" reads as every device the stock stack gives the device interface to, and task 3.4 holds on XP and 7.

Everything else the matrix reads was as the exit matrix's readings: install exit 3 with `INSTALL.LOG` sent; controller and root hub problem 0 after the cold start; keyboard, mouse, stick (write, read, host read-back equal) and composite audio device on root ports and behind the hub; the copy cut by an unplug and the stick after it; disable, enable and remove; the hub's entry; the stick keeping its entry `USB\VID_46F4&PID_0001\E0STICK0001` when moved; the cold start with the hub plugged. On 7 the rescan after the remove left the stick and keyboard unread (`FAIL/FAIL`, keyboard `FAIL`), as the exit matrix's and record 0014's readings of 7 record (not followed here); XP's rescan read `PASS/PASS`.

## What was read

| | |
|---|---|
| Source | branch `wt/ph23b` at `335b5a62` (`dev` at `19f90f99`); rdc-usb-core `6e960adf2fb5508bf0f8c4a43bbe308933fe1d9a` (`src/wdm/core.commit`); rdc-usb-class-drivers `334f1052b558c3ea802310201378b3e73f8e13ed` |
| Package | made by `tests/guests/installer/make_pkg.py`, the release flavour; `nt-x86/rdcuxhci.sys` SHA-256 `fa029cc491f93cf23fba1cf4dd5b625048fe53a685b5d411e2c59bea4882875e`. An earlier run of this reading staged the folder of `scripts/make-packages.ps1` instead, which lacks `tools\rdcuinst\RDCUINST.EXE`; the install step failed with "path not found" and nothing was read; the rig now stops before any guest when `--package` is not `make_pkg.py`'s folder |
| Emulator | QEMU 11.1.0, TCG, the matrix's machines (`phase2-3-exit-matrix.md`, "What was read"), on the second machine, both guests at once |
| Guests | the matrix's base images `winxp-base.qcow2` and `win7-base.qcow2`, read only, each on a fresh overlay |
| Interfaces | `regedit /e` of the three `DeviceClasses` keys after the devices were plugged behind the hub (`logs\iface-hub.txt`, `ifhub-hub.txt`, `ifhc-hub.txt`) |
| Durations | XP 3,053 s; 7 3,581 s; both reached `END`, `RUN-EXIT 0` |
