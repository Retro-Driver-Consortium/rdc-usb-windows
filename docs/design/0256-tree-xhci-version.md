# 0256 - The USB Tree shows each xHCI controller's version

**State.** Proposed (maintainers: "add to the USB Tree tool to display the xhci version of the controller that it supports, for example, 0.96, 1.00, 1.10 etc."). Roadmap task 12.10. Changes the USB Tree alone; no driver changes, and no request or counter is added.

## 1. What is shown

A controller's details gain one line, `Specification:`, after `Location:` (or `Root hub:` where there is no location). The node's own line is unchanged: the tree's labels carry the name, the driver and the PCI ID, and every other attribute of a controller (its door, root ports, root hub, location, driver version) is a line of its details, so the version is one of them. Save Report writes each node's details under its label, so the report carries the line with no change of its own; the snapshot's "controller version" section (task 38.11) is unchanged.

For a controller `rdcuxhci` runs, the line gives the interface version the controller reports in its HCIVERSION register (xHCI 1.2, section 5.3.2: binary-coded decimal, major in bits 15:8, minor in bits 7:0), as `xHCI 0.96`, `xHCI 1.00`, `xHCI 1.10` or `xHCI 1.20`:

| What the driver recorded | The line |
|---|---|
| the register and the decoded version alike | `xHCI 1.00` |
| the test build's `RdcUsbQemuHciVersion` decoded another version | `xHCI 0.96 (set by RdcUsbQemuHciVersion; the controller reports xHCI 1.00)` |
| a decoded version other than the register's with no override recorded | `xHCI 1.00 (the register reads 0110h)` |
| FFFFh decoded (the controller is not decoding; the start refuses it) | `xHCI; version not known (HCIVERSION reads FFFFh: the controller is not decoding)` |
| a register whose digits are not decimal | `xHCI; version not known (HCIVERSION reads 01A0h, not a version number)`, never read as a version; a decoded value so, `01A0h, not a version number` with the register beside it |
| the start ended before it read the register | `xHCI; version not read (the controller's start ended before it)` |
| logging level Off (the query serves no counters there) | `xHCI; version not known while the driver's logging level is Off` |
| a counter block too short (a driver before task 38.11) | `xHCI; version not known (this rdcuxhci.sys does not report it)` |
| the query not answered | `xHCI; version not known (the driver did not answer)` |

The texts are drafts until the maintainers approve them (set 0256 of `scripts/arrival-installer/drafts.json`).

## 2. Where it is read

`rdcuxhci.sys` already records both versions: `hcdVersionCounters` (`src/wdm/rdcu_hcd_ctl.c`) writes the counter block's `HciVersions` (bits 15:0 the register as read, 31:16 the version decoded, after the test build's override) and `HciVersionPolicy` (bit 20 the override applied, bit 21 the versions read; rdc-usb-core's `XhciVersionPairWord` and `XhciVersionPolicyWord`), words 173 and 175 of `XHCIHC_COUNTERS`. The Tree reads them from the counter block of the query's answer (`IOCTL_RDCU_QUERY`, `src/include/rdcu_qry.h`), the answer it already reads once a refresh for a controller's devices and resources (`hcd_query`, kept in the controller's `Xq`), at every logging level from 1; nothing new is asked of the driver. The text is made by `tr_hci_version_text` in `src/tree/rdcu_tr_log.c`, pure C89, under `tests/host/test_trlog.c`, which holds the word numbers to the structure by `offsetof` and to 173 and 175, and the bits to 20 and 21.

## 3. Controllers another driver runs

The Tree has no read of a controller's registers of its own: the capability registers are in the controller's memory window, which only a kernel driver maps, and the Tree's only reads of a controller are the requests its own drivers answer. For an xHCI controller run by another driver (Microsoft's `usbxhci` on Windows 8 and later, xHCI98's `xhci98`, a manufacturer's driver) the line says the version is not known and names the driver where the Tree read one: `xHCI; version not known (USBXHCI does not report it to this tool)`, else `(only rdcuxhci reports it to this tool)`. An xHCI controller is told by PCI class 0C0330 in the device node's hardware or compatible ids. No kernel code is added for this: a read of another driver's controller would need a driver of this project's own to map that controller's registers while another driver runs it. An EHCI, OHCI or UHCI controller has no line.

## 4. Systems and compilers

The line is made the same way on every system the Tree runs on: Windows 98 SE and ME, NT 3.1 to 4.0 and Windows 95 under rdc-winwdm, and Windows 2000 and later; the query is the one these systems already answer. The Tree keeps its compilers (MSVC 6.0 for the 32-bit image, WDK 7.1's amd64 compiler for the 64-bit one).

## 5. Tests

- Host: `test_trlog`'s `test_hci_version`: 0096h, 0100h, 0110h and 0120h; the override (0.96 over 1.00); a difference with no override; FFFFh; a refusal before the settings and before the register was read; a register or a decoded value that is not binary-coded decimal; an override over a register of all ones; a block just long enough, one word short and ending before word 173; a block of 0 bytes and none; no answer; other drivers' controllers.
- Guest (emulator, task 12.10-R): Windows 98 SE and XP on QEMU's `qemu-xhci`, which reports HCIVERSION 0100h: the line `Specification: xHCI 1.00`, and under the test build with `RdcUsbQemuHciVersion` 0x96 `xHCI 0.96 (set by RdcUsbQemuHciVersion; the controller reports xHCI 1.00)`, each read from the Tree's report.
  - The release-build line: `tests/guests/tree`'s door mode (its `/report`), on both systems.
  - The override: no rig runs the Tree's report with a test value set (the door mode above runs the release build), so it is read by hand on each system: the test build installed (XP: `tests/guests/rdcu-nt`'s RDCUDEV update of `rdcuxhci.inf`; 98 SE: `tests/guests/rdcu-9x`'s `vm9x.py`, from the build's output folder), `RdcUsbQemuHciVersion` 0x96 set in the machine-wide key `HKLM\System\CurrentControlSet\Services\RdcUsb` or the controller's driver key (`docs/using/settings.md`), a cold start, then the package's `tools\rdcutree\RDCUTR32.EXE /report C:\HCIVER.TXT`, both versions read from its `Specification:` entry, continuation line included.

Task 12.10-R stays open until the readings of both systems are recorded.
