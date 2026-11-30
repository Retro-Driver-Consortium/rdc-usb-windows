# RDCUHCD.VXD at rdc-usb-core 20c39e0: Windows 95 OSR2, the PIIX3 UHCI and the ICH9 EHCI with UHCI companions

Code removed: the code this record is about, the Windows 95 host `RDCUHCD.VXD` in `src/vxd`, is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired it, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve Windows 95 on rdc-winwdm. `src/vxd/pfw` and `src/vxd/vsd` are not part of it and stay. The record stays as history; the code is in this repository's history.

What was read after `src/vxd/core.commit` moved from rdc-usb-core `1fbca90` to `20c39e03b8ab28a3c80bdc66772b75a694e6ec6e` (design record 0003, section 20): that repository's records 0036 (the retained transfers on the interim seam), 0038 (the kept transfers of the contract, `src/common/rdcukept.c`) and 0040, sections 2 and 3 (`CONFIGFLAG` kept at 1 at the stop of an EHCI with no companions; the SMBus revision a host may answer); `scripts\build-vxd.ps1` leaving out the core's contract-only `rdcukept.c` (roadmap question 301); and this host's own answer to `RdcUsbAmdSmbusRev` (`src/vxd/rdcusmb.c`, question 300). A smoke reading. **Every guest reading here is an emulator reading**, in QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), TCG; each start was read once (single readings). Nothing here was read on a real machine.

## Answer

- **The image builds, links and runs at the new pin.** 92,945 bytes (22 preload pages), 996 bytes longer than at `1fbca90` (91,949): the cores' `Retained` entries, `UsbXferRetained`, the EHCI core's additions and `rdcusmb.c`. It asks Windows for the same 18 service calls. On Windows 95 OSR2, with QEMU's PIIX3 UHCI and with the ICH9 EHCI and its three UHCI companions, the controllers were found and started, a keyboard and a stick enumerated, the stick test wrote 64 KB at the stick's last blocks and read it back equal in the guest, and the host found those blocks in the image equal to the pattern; the unplugs were seen. 2 starts with devices, 2 passed.
- **Both `System_Exit`s clean**: the controllers stopped, no `USB_ERR_DMAKEPT`, no halt left unproven, nothing fenced; on the ICH9 no `controller gone` line after Windows' four wizards were answered (Next, Finish), as on OSR2 at `18a3075`.
- **The SMBus answer was not reached**: the core asks `RdcUsbAmdSmbusRev` only at the start of a 1002:4396, and no emulator gives one (QEMU's EHCI is 8086:293A); no `SMBus` line in either log. What it computes is read by the host suite `test_vxdsmb` (below), not in a guest. Reading the code for the record, the VxD keeps only USB controllers (class 0C03h) from the core, so the core's own scan would read the same value at this pin (record 0003, section 20; question 300).
- **`CONFIGFLAG` with no companions not reached on this host**: the ICH9 EHCI has companions; `--hc ehci` (QEMU's `usb-ehci` alone) was not read here. The NT driver's reading reached it (`rdcu-nt-pin18-readings.md`).

## What was built and read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/pin18` |
| rdc-usb-core | a detached worktree at `20c39e03b8ab28a3c80bdc66772b75a694e6ec6e`, removed after |
| `RDCUHCD.VXD` | 92,945 bytes, SHA-256 `fc6cac0fb48ad7a68d5e47afedcde739e1f39952866cd50877cb029934ed46d7`, 22 preload pages, by `scripts\build-vxd.ps1`; the INF unchanged, `cae53975b049db89a312299b816bc1f6e60432a99586c33dc35c9a91cdcc3e77` |

The image read is the one the branch's files build: built again after the last edit of a comment and of line endings in `src/vxd`, it is the same to the byte.

### The build and the checks

| Check | Result |
|---|---|
| `scripts\build-vxd.ps1 -CoreDir <the worktree>`, before `rdcukept.c` was left out | stopped at `rdcukept.c`: `rdcukept.h` lines 27 to 66, `RDCU_XFER`, `RDCU_U32`, `RDCU_BOOL` and `RDCU_HOST` not declared (this host's `rdcuhost.h` found first) |
| `scripts\build-vxd.ps1 -CoreDir <the worktree>` | the image linked, every unit compiled with `-wx -we` and no warning |
| `scripts\check-imports.ps1` | `RDCUHCD.VXD` 18 service calls, each in its list (unchanged); 5 binaries within their lists (with `src/nt`'s four) |
| `scripts\check-settings.ps1 -CoreDir <the worktree>\candidate\xhci98` | before the exemption row: `RdcUsbAmdSmbusRev`, read at `src/vxd/rdcuos.c`, written by no installation file and not documented; with the `host-answered` row and `settings-vxd.md`'s note (question 302): 130 settings, passed |
| `tests\test-checks.ps1` | 182 cases, all passed (the settings check's own reader self-tests of the `host-answered` row among them, inside `check-settings.ps1`) |
| `tests\run-host-tests.ps1 -CoreDir <the worktree>\candidate\xhci98` | 29 suites and the amd64 leg of `test_streams_map`, 0 failures; `test_vxdsmb` 29 checks |
| `scripts\check-text.ps1` | every file ASCII with CRLF endings, these records among them (after the three new files were given CRLF endings) |
| `scripts/arrival-vxd/vxdranges.py --self-test`, `check --source-repo <rdc-usb-core's external/WINUSB>` | self-test 0 failures; ranges check 0 failures, `rdcusmb.c` and `rdcusmb.h` listed as written new |

`test_vxdsmb` was also built with gcc against three altered copies of `rdcusmb.c`, each failing: the rule for a device's other functions removed (4 failures), "no function read" answered as 0 (3), the buses scanned from the last (2).

`scripts\build.ps1` as a whole was not run: `src/wdm` pins another commit of the core (`c79c482`), whose `candidate/xhci98` differs from `20c39e0`'s.

## The guests and the machines

`tests/guests/rdcu-vxd/vmvxd.py`, on a fresh qcow2 overlay of the Windows 95 OSR2 image `rdcuhcd-first-image.md` names (`osr2`, SHA-256 `61da28e6123dafedb79430a635afa5fd291c366306f51c5e0552beb2aea74d50`), with `--win95`; the base only read, the overlay deleted after. The install start (i1, `--hc piix3`): Windows' Update Device Driver Wizard for "PCI Universal Serial Bus" answered (Next, "Windows was unable to locate a driver", Finish), `RDVXD.BAT D inst` (the file, 92,945 bytes, `StaticVxD`, the nine settings at their defaults), `regedit /s D:\RDSTK.REG` (`RdcUsbStickTestKB` 64, read back in the next starts' logs), then Start, Shut Down. Start b1 with `--hc piix3`: the keyboard on port 1 and the stick on port 2, both full speed. Start b2 with `--hc ich9`: a full-speed keyboard (`--usb1`) on EHCI port 1, the stick on EHCI port 2 (high speed). In each, after the stick test the stick and the keyboard were unplugged; in b2 Windows' wizard for each of the four controllers was answered Next and Finish; then Start, Shut Down. The same stick image in both starts; `stickcheck` read after each.

## What was read

| Check | OSR2, b1 PIIX3 UHCI | OSR2, b2 ICH9 |
|---|---|---|
| Load | VMM 4.00; 32 devnodes, none left alone; the UHCI "may be taken" (problem 28) | VMM 4.00; 37 devnodes, none left alone; the four controllers "may be taken" (problem 1) |
| Start | UHCI 8086:7020 at 00:03.0, 2 ports, polled; PCI command 0107 before and after | EHCI 8086:293A at 00:1D.7, "6 ports, 3 companion controller(s)"; three UHCI, 2 ports each, polled; PCI command 0107 before and after on all four |
| Keyboard | full speed, UHCI port 1 | full speed, handed to the companion: UHCI port 1 |
| Stick | full speed, UHCI port 2, 64 bytes a packet; 128 blocks at LBA 1,032,064, seed a5, written 228 ms, read 233 ms, equal; host equal | high speed, EHCI port 2, 512 bytes a packet; written 36 ms, read 14 ms, equal; host equal |
| Unplug | stick and keyboard "removed", "gone" | the same |
| After the wizards were answered | no wizard (answered at i1) | nothing logged |
| `System_Exit` | the controllers stopped; no halt left unproven, nothing fenced | the same |
| Figures at `System_Exit` | 4,397 events; longest gap 24 ms; longest work stretch 9,496 us; 0 breaches; heap 5,616, peak 12,832; 47 of 112 DMA pages | 19,766 events; longest gap 25 ms; longest work stretch 10,106 us; 0 breaches; heap 25,264, peak 31,232; 50 of 112 DMA pages |

## To be read at this pin

- Windows 95 first release and OSR2 with the OSR 2.1 USB supplement; Windows 98 SE.
- OHCI (`--hc ohci`), `qemu-xhci` and `nec-usb-xhci`, and a standalone EHCI (`--hc ehci`, where record 0040, section 2 keeps `CONFIGFLAG` at 1 at `System_Exit`) on each.
- A hub with a mouse behind it, and a stick plugged again, as the earlier pins' readings had them.
- The SMBus answer on a real SB600 or SB700 machine with a 1002:4396; a transfer a core retains (record 0036), which no harness configuration reaches.
