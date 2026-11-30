# The USB interfaces and the controller's Advanced tab: design record 0014 on Windows 2000 and 7

Design record 0014 read with the exit matrix's rig (`tests/guests/matrix/`, `run_matrix.py all --guests 2000,7`): the three USB interface keys each devnode is registered under, and the controller's Advanced tab, on Windows 2000 SP4 and Windows 7 SP1, after each device PDO became the WMI provider of `GUID_USB_WMI_DEVICE_PERF_INFO` on Vista and later. Both are emulator readings, in QEMU under TCG, and each is single. Nothing was read on a real machine; Vista, XP, 98 SE and ME were not read.

## Answer

1. **The interfaces are as Windows' own stack registers them** (record 0014, section 1). On both systems the device interface (`GUID_DEVINTERFACE_USB_DEVICE`) names the keyboard, the mouse, the stick and the composite parent, at each place they were plugged (root port and behind the hub), and neither the root hub nor the hub; the hub interface (`GUID_DEVINTERFACE_USB_HUB`) names this driver's root hub (two instances: the second after the controller's removal and rescan) and its hub (`USB\RDCUXHCI_HUB&VID_0409&PID_55AA`); the host controller interface names the `qemu-xhci` (`PCI\VEN_1B36&DEV_000D`). No devnode of this driver is under both the device and the hub interface. On 7 the keys also hold entries of the base image's own history (Windows' own root hubs, a hub `VID_04B4&PID_6560`, two `VID_14DD&PID_1005` devices, the ICH controllers), which Windows' own stack registered the same way: its hubs under the hub interface alone.
2. **Windows 7's Advanced tab lists the devices.** With the keyboard, the mouse, the stick and the audio device behind the hub, the list read "System reserved 20%", "HID-compliant mouse 1%", "HID Keyboard Device 1%" (screen `props-controller-1`). The exit matrix's reading of the image before this change listed "System reserved" alone. The stick (bulk only) and the audio device (no isochronous pipe open: nothing played) are not listed, as record 0014, section 2.5 expects.
3. **Windows 2000's Advanced tab is as before:** "System reserved 14 %" alone, as record 0014, section 2.2 expects of that page with no isochronous pipe open (its device list holds isochronous devices only; the interrupt pipes are in the reserved figure). The change does not reach 2000: the WMI registration is made on Vista and later only.
4. **Everything else the matrix reads was as the exit matrix's own readings of these two systems**, the device and the PDO now registering with WMI on 7: install exit 3; the controller and root hub problem 0 after the cold start; the keyboard, mouse, stick and composite device on root ports and behind the hub; the copy cut by an unplug; disable, enable and remove; the hub's entry; the stick keeping its entry when moved; the cold start with the hub plugged. On 7 the rescan after the remove left the stick and keyboard unread (`FAIL/FAIL`, keyboard `FAIL`), as the exit matrix's reading of 7 records (the controller waiting for a restart, problem 1, as xHCI98 did); not followed here.

## What was read

| | |
|---|---|
| Source | branch `wt/hubif` at `d7d2082` (`dev` at `81c6fc9` and record 0014's commits); `src/wdm/core.commit` rdc-usb-core `847dadefc34168ed2f8fff823678eeef21145bb9` |
| Build | `scripts/build-wdm.ps1`, `build-installer.ps1`, `build-tree.ps1` and `check-imports.ps1` (release and qemu), each passing; the package made by `tests/guests/installer/make_pkg.py`, the release flavour. `src/nt` did not build here, for a reason of its own: the rdc-usb-class-drivers checkout used is not at `src/nt/class.commit`'s commit; nothing of `src/nt` is in this reading |
| Images | 75 imports on x86 (release), 66 on amd64; `ntoskrnl.exe!IoWMIRegistrationControl` the one new, in both lists |
| Host suites | `tests/run-host-tests.ps1`: 27 suites (28 legs with `test_streams_map`'s amd64 leg), 0 failures, `test_perf` 60 checks among them |
| Arrival check | `scripts/arrival-wdm/arrival.py check`: no difference in `rdcu_hcd_door.c`, `rdcu_hcd_entry.c` or `rdcu_hcd.h`; 11 differences in `rdcu_hcd_urb.c`, all from the base `81c6fc9` (the test build's logging of internal requests, whose regions the development branch records in `bb05671`); self-test 0 failures |
| Emulator | QEMU 11.1.0, TCG, the matrix's machines (`phase2-3-exit-matrix.md`, "What was read"): 2000 `pc,acpi=off`, 512 MB; 7 `qemu64`, two processors, 2048 MB; `qemu-xhci` with four USB 2.0 root ports; QEMU's full-speed `usb-hub` |
| Guests | the matrix's base images of Windows 2000 SP4 and Windows 7 SP1 x86, read only, each on a fresh overlay |
| Interfaces | `regedit /e` of the three `DeviceClasses` keys after the devices were plugged behind the hub (`MLEG.CMD`, `:iface`) |
| Pages | the controller's sheet opened with `devmgr.dll,DeviceProperties_RunDLL`, its tabs walked with `MTAB.VBS`, a screen dump of each, read by eye |
| Durations | 2000: 2,450 s; 7: 3,654 s; both reached `END` |
