# The USB Tree names the driver of a controller it does not run: host suites, the build, and readings on XP and 2000

Design record 0044 (roadmap task 12.8): the USB Tree's row and details of a USB controller another driver runs name that driver, as the device-tree walk read it, in place of "Windows". What is recorded here: the host suites and the build at this branch, on the second machine, and emulator readings in QEMU on Windows XP SP3 and 2000 SP4, one run each, so single. Not read yet in a guest: 98 SE and ME. Nothing here reads a controller another manufacturer's driver runs.

## Answer

On XP SP3 and on 2000 SP4 in QEMU, `RDCUTREE /report` named each of the three controllers by its own driver, in its row and in its details' first line, each equal to its Device Manager entry's `Driver:` line, and none as Windows. A controller another manufacturer's driver runs is read by the host suite alone. Task 12.8 is not ticked (question 1010).

## What was run

- **The build**, on the second machine, at `9082e82e` with rdc-usb-core at `6e960adf` and rdc-usb-class-drivers at `334f1052` (the pins of `src/wdm/core.commit` and `class.commit`): `build-wdm.ps1 -Arch x86 -Flavour release`, `build-installer.ps1`, `build-tree.ps1` (both architectures: `RDCUTREE.EXE` 712704 bytes, `RDCUTR64.EXE` 971264 bytes), `build-class.ps1`, the guest package by `tests/guests/installer/make_pkg.py`, and `E0CM.EXE`; each exit 0. The package's `RDCUTREE.EXE`: SHA-256 `aed766490da3f048671eded0aacb182055d43aaab5e8a075a8d30965afef2bbe`; `rdcuxhci.sys` `6b33122b16992f109538e75e415dd92095e24bb69a83a44db70c30cfba184cc1`.
- **The host suites**, `tests/run-host-tests.ps1 -Rebuild` (MSVC 6.0) on the second machine at `9082e82e`: 57 suites, each 0 failures; `test_tr` 2063 checks, 0 failures, among them seven of `tr_ctrl_driver` (this project's controller with and without a driver read, Windows' own `usbehci` and `uhcd`, another manufacturer's driver by a made-up name, none read, no device node).
- **The checks**, on this machine at `3530e154`: the installer and Tree arrival check (`scripts/arrival-installer/arrival.py check`), 115 files, 1282 permitted regions, 0 differences; the arrival manifest check (`scripts/check-arrival-sha.ps1`), 16 manifests, 317 rows, each its file's; the text check, 1129 files; the lists check, 23 ticked tasks; each OK. The logs are kept with the run's.
- **The leg's host self-test**, `python tests/guests/ctlown/selftest.py`: 38 checks, 0 failed, on this machine at `3530e154`; at `9082e82e`, before the profile fix, the second machine's run of its 34 checks gave exit 0.
- **The readings**, `tests/guests/ctlown/run_ctlown.py one --guest xp` and `--guest 2000` on the second machine, the package above in both, the leg at `9082e82e` for XP and at `df403b39` for 2000 (the same guest files; the check's expected 2000 UHCI driver changed). XP: the base `winxp-base.qcow2` (Windows XP Professional SP3, 5.1.2600, by the guest's own report), QEMU 11.1.0 under WHPX (the rig's default for XP, `accel-b2.txt`), with `qemu-xhci`, `piix3-usb-uhci` and `usb-ehci` on the command line of every start; the package above installed by `RDCUINST.EXE /yes` (exit 3, a restart asked), then after the restart `RDCUTREE /report`, exit 0. No USB device was plugged. One run, 731 s. 2000: the base `win2k-clean.qcow2` (Windows 2000 Professional SP4, 5.0.2195, by the guest's own report), QEMU 11.1.0 under TCG (`accel-b2.txt`: 2000 not vetted for WHPX), the same controllers and steps; the install exit 3, `/report` exit 0; one run, 568 s.

## What the report said (XP SP3)

"3 USB host controllers, 0 USB devices." Each controller's row, its details' first line and its `Driver:` line:

| Controller | Row | Details | `Driver:` | Provider |
|---|---|---|---|---|
| `qemu-xhci`, `PCI\VEN_1B36&DEV_000D` | `USB 3 Controller (Red Hat QEMU xHCI) (RDC)  (rdcuxhci) - 1B36:000D` | `USB host controller (rdcuxhci)` | `rdcuxhci` | Retro Driver Consortium |
| `piix3-usb-uhci`, `PCI\VEN_8086&DEV_7020` | `Intel(R) 82371SB PCI to USB Universal Host Controller  (usbuhci) - Intel 8086:7020` | `USB host controller (usbuhci)` | `usbuhci` | Microsoft |
| `usb-ehci`, `PCI\VEN_8086&DEV_24CD` | `Intel(R) 82801DB/DBM USB 2.0 Enhanced Host Controller - 24CD  (usbehci) - Intel 8086:24CD` | `USB host controller (usbehci)` | `usbehci` | Microsoft |

The leg's check (`ol_check.py`): `report`, the three controllers, `none-windows` (0 of 3 called Windows, 0 "driver not read") and `row-details` (3 of 3), each PASS. The report, `REP1.TXT`, SHA-256 `9289f6eeb1e751f976fbbcdfc8931906c3ed987faf7109cc73ad695d89945740`, is kept with the run's logs.

## What the report said (2000 SP4)

"3 USB host controllers, 0 USB devices."

| Controller | Row | Details | `Driver:` | Provider |
|---|---|---|---|---|
| `qemu-xhci` | `USB 3 Controller (Red Hat QEMU xHCI) (RDC)  (rdcuxhci) - 1B36:000D` | `USB host controller (rdcuxhci)` | `rdcuxhci` | Retro Driver Consortium |
| `piix3-usb-uhci` | `Intel 82371SB PCI to USB Universal Host Controller  (uhcd) - Intel 8086:7020` | `USB host controller (uhcd)` | `uhcd` | Microsoft |
| `usb-ehci` | `Intel (r) 82801DB/DBM USB Enhanced Host Controller  (usbehci) - Intel 8086:24CD` | `USB host controller (usbehci)` | `usbehci` | Microsoft |

The leg's check: the same six items, each PASS (3 of 3 agreeing, none Windows). `REP1.TXT`, SHA-256 `bd9180b7fee6f7e9d2071df9ed340b38b676d33ba47624ddf2328cec0eba4c4e`, kept with the run's logs.

## Not read

- **98 SE and ME**: not read yet in a guest. There the UHCI is to be named `uhcd`, from the driver key's `NTMPDriver` (`dn_read`'s 9x branch, which neither reading here takes); the leg's check expects it.
- **A controller another manufacturer's driver runs**: QEMU emulates no controller whose maker's driver the images hold; the host suite alone reads `tr_ctrl_driver` for one.
- **The window and the View menu item** "Other drivers' USB controllers": not read; the report carries the window's rows and details (`write_report`, `tr_report_node`).
- **The 64-bit Tree**, `RDCUTR64.EXE`: built, not run.
