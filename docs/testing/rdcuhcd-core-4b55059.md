# RDCUHCD.VXD at rdc-usb-core 4b55059: Windows 98 SE, ICH9 EHCI with UHCI companions and qemu-xhci

Code removed: the code this record is about, the Windows 95 host `RDCUHCD.VXD` in `src/vxd`, is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired it, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve Windows 95 on rdc-winwdm. `src/vxd/pfw` and `src/vxd/vsd` are not part of it and stay. The record stays as history; the code is in this repository's history.

What was read after `src/vxd/core.commit` moved from rdc-usb-core `18a3075` to `4b55059551d39151de40154bb4e3de8d003df8b3` (design record 0003, section 18): the base types in `rdcutypes.h` (its record 0026), `rdcustream.h` (its record 0027, included by no file built) and RDCUQUAL (its record 0028, outside the folders built), with no line of `src/vxd` changed but `core.commit`'s. **Every guest reading here is an emulator reading**, in QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), TCG; each start was read once (single readings). Nothing here was read on a real machine.

## Answer

- **The image builds, links and runs at the new pin with no change to the host.** It is as long as at `18a3075` (91,949 bytes, 21 preload pages) and asks Windows for the same 18 service calls. On Windows 98 SE, with `qemu-xhci` and with the ICH9 EHCI and its three UHCI companions, the controllers were found and started, a keyboard, a hub with a mouse behind it and a stick enumerated, the stick test wrote 64 KB at the stick's last blocks and read it back equal in the guest, and the host found those blocks in the image equal to the pattern; the stick's and the keyboard's unplug were seen. 2 starts with devices, 2 passed.
- **As at `18a3075`.** Every line read has the meaning it had in `rdcuhcd-core-18a3075.md`'s 98 SE columns: PCI command 0107 before and after each start; after Windows' Add New Hardware wizard was cancelled, the controllers' decoding off (`xhci: command 10 timed out` twice and `command 15 timed out` on `qemu-xhci`; `uhci: controller gone (status ffff)` three times on the ICH9); at `System_Exit` the stop not seeing a halt, `USB_ERR_DMAKEPT`, and the fence: `bus mastering off: PCI command 0100, now 0100`.
- **Memory**: heap peak 32,976 bytes and 56 of 112 DMA pages on `qemu-xhci`, 37,472 and 60 on the ICH9, the same figures as at `18a3075`.
- **Seen, not looked into:** on the ICH9 the longest gap between events was 547 ms, already so in the figures logged every 1,024 passes before the unplug and before the wizards were cancelled; at `18a3075` it read 105 ms before the cancel and 381 ms at `System_Exit`. On `qemu-xhci` it was 70 ms (81 ms at `18a3075`). One reading each; whether it is the pin, the emulator's load or chance was not looked into.
- **Not read:** Windows 95 OSR2 and the first release (design record 0003, section 18: no source the image is compiled from changed but the moved types), and what section 17's record lists as not read.

## What was built and read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/pin5`, the commit before this record |
| rdc-usb-core | a detached worktree at `4b55059551d39151de40154bb4e3de8d003df8b3`, removed after |
| `RDCUHCD.VXD` | 91,949 bytes, SHA-256 `a5ff04cb68e8fc42807836aa800f142022dd3cc767e5a4ae89edf0447a2d818c`, 21 preload pages, by `scripts\build-vxd.ps1`; built twice, the same bytes each time; the INF unchanged, `cae53975b049db89a312299b816bc1f6e60432a99586c33dc35c9a91cdcc3e77` |

The image at `18a3075`, rebuilt from `dev` for the comparison, is `rdcuhcd-core-18a3075.md`'s (SHA-256 `9c14414469cae9e08b9609963a699de38e75c2594983e679a72b1ced3d7b827d`); the two differ in 278 bytes, beginning in the fixup records, not traced further.

### The build and the checks

| Check | Result |
|---|---|
| `scripts\build.ps1 -CoreDir <the worktree>\candidate\xhci98` (every folder; `src\wdm` at its own pin `7442a89`, whose `candidate/xhci98` is the same at `4b55059`: `git diff --stat 7442a89 4b55059 -- candidate/xhci98` empty) | BUILD PASSED; `src\vxd`: the image linked, every unit compiled with `-wx -we` and no warning; `vxdsvc.py` self-test 0 failures, 547 service numbers |
| `scripts\check-imports.ps1`, flavours release and qemu | `RDCUHCD.VXD` 18 service calls, each in its list (unchanged) |
| `scripts\check-text.ps1` | 611 files, ASCII with CRLF endings |
| `scripts\check-settings.ps1` | 128 settings |
| `scripts/arrival-vxd/vxdranges.py --self-test`, `check` | self-test 0 failures; ranges check 0 failures |

## The guests and the machines

`tests/guests/rdcu-vxd/vmvxd.py`, on a fresh qcow2 overlay of the Windows 98 SE image `rdcuhcd-first-image.md` names, the base only read, the overlay deleted after. The install start (i1, `--hc xhci`): Windows' wizard for the controller answered with Escape, `RDVXD.BAT` (the file, the nine settings at their defaults), `regedit /s` on `RDSTK.REG` (`RdcUsbStickTestKB` 64, read back in the next start's log), `SHExitWindowsEx 1`. Start b1 with `--hc xhci`, b2 with `--hc ich9`. Devices: on `qemu-xhci` the keyboard on QEMU port 1, the stick on port 2 (SuperSpeed), a hub on port 3 with a mouse at 3.1; on the ICH9 a full-speed keyboard (`--usb1`) on EHCI port 1, the stick on port 2 (high speed), a hub on port 3 with a full-speed mouse at 3.1. Then the stick and the keyboard unplugged, Windows' wizards answered with Escape (once on b1, once for each controller on b2), and Windows shut down (`SHExitWindowsEx 1`).

## What was read

| Check | 98 SE, b1 `qemu-xhci` | 98 SE, b2 ICH9 |
|---|---|---|
| Load | VMM 4.0a; 52 devnodes, none left alone | VMM 4.0a; 54 devnodes, none left alone |
| Start | xHCI 1b36:000d, "halted, 224 ms for the firmware before the reset", 8 ports, polled; PCI command 0107 before and after | EHCI 8086:293a, 6 ports, 3 companions; three UHCI, 2 ports each, polled; PCI command 0107 before and after on all four |
| Marks after the start | none | none |
| Keyboard | high speed, xHCI port 5 | full speed, UHCI port 1 |
| Stick | super speed, xHCI port 2; 128 blocks at LBA 1,032,064, written 1 ms, read 13 ms, equal; host equal | high speed, EHCI port 2; written 40 ms, read 24 ms, equal; host equal |
| Hub and mouse | hub 0409:55aa full speed, xHCI port 7; mouse behind it | hub on UHCI port 1, mouse behind it |
| Unplug | stick and keyboard "removed", "gone" | the same |
| After the wizards were answered | hub and mouse "removed"; `xhci: command 10 timed out` (twice) and `command 15 timed out` | `uhci: controller gone (status ffff)` three times; hub and mouse "removed" |
| `System_Exit` | `did not halt at the stop`; fenced: `bus mastering off: PCI command 0100, now 0100`; `USB_ERR_DMAKEPT` logged | the same, for the EHCI at 00:1d.7 |
| Figures at `System_Exit` | 16,593 events; longest gap 70 ms; 0 breaches; heap peak 32,976; 56 of 112 DMA pages | 20,916 events; longest gap 547 ms; 0 breaches; heap peak 37,472; 60 of 112 DMA pages |
