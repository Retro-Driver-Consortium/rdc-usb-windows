# RDCUHCD.VXD at rdc-usb-core b3b7c8e (contract 0.2): Windows 95 OSR2 and Windows 98 SE, ICH9 EHCI with UHCI companions and qemu-xhci

Code removed: the code this record is about, the Windows 95 host `RDCUHCD.VXD` in `src/vxd`, is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired it, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve Windows 95 on rdc-winwdm. `src/vxd/pfw` and `src/vxd/vsd` are not part of it and stay. The record stays as history; the code is in this repository's history.

What was read after `src/vxd/core.commit` moved to rdc-usb-core `b3b7c8e5742ee5630655426eaa2346b0a50911c8` and the VxD took up its contract 0.2: `OsPciBusMasterOff`, the fence at `System_Exit` through it, and the log of controllers marked kept or failed (design record 0003, section 16). **Every guest reading here is an emulator reading**, in QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), TCG; each start was read once (single readings). Nothing here was read on a real machine.

## Answer

- **The image links and runs at the new pin.** On Windows 95 OSR2 and Windows 98 SE, with `qemu-xhci` and with the ICH9 EHCI and its three UHCI companions, the controllers were found and started, a keyboard, a hub with a mouse behind it and a stick enumerated, the stick test wrote 64 KB at the stick's last blocks and read it back equal in the guest, and the host found those blocks in the image equal to the pattern; the stick's and the keyboard's unplug were seen. 4 starts with devices, 4 passed.
- **Windows 95 OSR2: both `System_Exit`s clean**: the controllers stopped, no `USB_ERR_DMAKEPT`, no kept or failed controller logged.
- **Windows 98 SE: the fence path read.** Both starts ended with the core's stop not seeing a halt (`xhci: did not halt at the stop (command 00000000, status 00000000)`, `ehci: did not halt at the stop (status 00000000)`), `UsbShutdown` answering `USB_ERR_DMAKEPT`, and the host's fence through `OsPciBusMasterOff`: `bus mastering off: PCI command 0100, now 0100`, then `its halt not proven (USB_ERR_DMAKEPT): bus mastering off`. The cause is the one `rdcuhcd-first-image.md` found: cancelling Windows 98 SE's Add New Hardware wizard for a controller with no driver turns its decoding off (PCI command `0100`: memory, I/O and bus mastering off), so its registers read 0 (memory) or all ones (I/O, `uhci: controller gone (status ffff)`), the devices behind it are seen to go and the interim xHCI core's commands time out. Every device reading above was made before the wizards were cancelled. The image at the old pin (`8988115`) on a fresh Windows 98 SE guest with `qemu-xhci`, its wizard cancelled the same way, logged the same `did not halt at the stop` and `USB_ERR_DMAKEPT` and cleared the bit by its earlier code (`bus mastering cleared, PCI command 0100, now 0100`): the behaviour is not new with this pin.
- **Not read:** a removed EHCI or xHCI (the fence the cores ask, `OsPciBusMasterOff` answering `QhKeep` or `XhciFence`), a fatal controller error, a start that leaves a controller running unhalted (none of these can be made in QEMU), and the Windows 95 first release.

## What was built and read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/vxd-pin3`, the commit before this record |
| rdc-usb-core | a detached worktree at `b3b7c8e5742ee5630655426eaa2346b0a50911c8` |
| `RDCUHCD.VXD` | 83,181 bytes (72,473 at the old pin), SHA-256 `a6de302334396e651e54a68c6cbfdb9b992c3e4aa3be2dda83bbf7d314744947`, 19 preload pages, by `scripts\build-vxd.ps1`, and the same bytes again after the checks; the INF unchanged, `cae53975b049db89a312299b816bc1f6e60432a99586c33dc35c9a91cdcc3e77` |
| The control's image | `RDCUHCD.VXD` at rdc-usb-core `89881157a776eccbed19fb650da6a9d0164028a3`, 72,473 bytes, SHA-256 `ad33c2c741430b08d917754e9d3f9f1f1791aad036b90d5a65c45d5a5161bfec` |

### The build and the checks

| Check | Result |
|---|---|
| `scripts\build-vxd.ps1 -CoreDir <the core worktree>` (Open Watcom 2, NASM, the Windows 98 SE DDK's tables) | the image linked, no warning; `vxdsvc.py` self-test 0 failures, 547 service numbers |
| `scripts\check-imports.ps1`, flavours release and qemu | `RDCUHCD.VXD` 18 service calls, each in its list (unchanged) |
| `scripts\check-text.ps1` | 572 files, ASCII with CRLF endings |
| `scripts\check-settings.ps1` | 128 settings |
| `scripts/arrival-vxd/vxdranges.py --self-test`, `check` | self-test 0 failures; source part 2 files, 74 ranges, 20 edits, 0 failures; `rdcuent.asm` and `fixvxd.py` 0 differences |

`scripts\build.ps1` as a whole was not run against this core: `src/nt` still pins `8988115`, and its build stops on a core whose folders differ from that commit's until its own pin moves. The host tests were not run; no suite reads the files changed in `src/vxd`.

## The guests and the machines

`tests/guests/rdcu-vxd/vmvxd.py`, each guest on a fresh qcow2 overlay of its base image, the base only read: Windows 95 OSR2 (`osr2`, the image `rdcuhcd-xhci.md` names) with `--win95`, and Windows 98 SE (the image `rdcuhcd-first-image.md` names). The install start (i1, `--hc xhci`): Windows' wizard for the controller answered (OSR2: Next, Finish; 98 SE: Escape), `RDVXD.BAT` (the file, 83,181 bytes, `StaticVxD`, the nine settings at their defaults), `regedit /s D:\RDSTK.REG` (`RdcUsbStickTestKB` 64). Start b1 with `--hc xhci`, b2 with `--hc ich9`. Devices: on `qemu-xhci` the keyboard on QEMU port 1, the stick on port 2 (SuperSpeed), a hub on port 3 with a mouse at 3.1; on the ICH9 a full-speed keyboard (`--usb1`) on EHCI port 1, the stick on port 2 (high speed), a hub on port 3 with a full-speed mouse at 3.1. Then the stick and the keyboard unplugged, Windows' wizards answered (OSR2: Next and Finish for each; 98 SE: Escape for each), and Windows shut down (OSR2 from Start, Shut Down; 98 SE `SHExitWindowsEx 1`).

## What was read

| Check | OSR2, b1 `qemu-xhci` | OSR2, b2 ICH9 | 98 SE, b1 `qemu-xhci` | 98 SE, b2 ICH9 |
|---|---|---|---|---|
| Load | VMM 4.00; 32 devnodes, none left alone | VMM 4.00; 37 devnodes, none left alone | VMM 4.0a; 51 devnodes, none left alone | VMM 4.0a; 53 devnodes, none left alone |
| Start | xHCI 1b36:000d, "halted, 224 ms for the firmware before the reset", 8 ports, polled | EHCI 8086:293a, 6 ports, 3 companions; three UHCI, 2 ports each, polled | as OSR2 (221 ms) | as OSR2 |
| Marks after the start | none | none | none | none |
| Keyboard | high speed, xHCI port 5 | full speed, UHCI port 1 | high speed, xHCI port 5 | full speed, UHCI port 1 |
| Stick | super speed, xHCI port 2; 128 blocks at LBA 1,032,064, written 8 ms, read 0 ms, equal; host equal | high speed, EHCI port 2; written 8 ms, read 13 ms, equal; host equal | super speed; written 14 ms, read 0 ms, equal; host equal | high speed; written 49 ms, read 26 ms, equal; host equal |
| Hub and mouse | hub 0409:55aa full speed, xHCI port 7; mouse behind it | hub on UHCI port 1, mouse behind it | as OSR2 | as OSR2 |
| Unplug | stick and keyboard "removed", "gone" | the same | the same | the same |
| After the wizards were answered | nothing logged | nothing logged | hub and mouse "removed"; `xhci: command 10 timed out` (twice) and `command 15 timed out` | `uhci: controller gone (status ffff)` three times; hub and mouse "removed" |
| `System_Exit` | the controllers stopped; no kept line | the same | `did not halt at the stop`; fenced: `bus mastering off: PCI command 0100, now 0100`; `USB_ERR_DMAKEPT` logged | the same, for the EHCI |
| Figures at `System_Exit` | 34,914 events; longest gap 26 ms; 4 breaches; heap peak 32,816; 56 of 112 DMA pages | 35,727 events; 22 ms; 4 breaches; heap peak 32,560; 57 pages | 30,382 events; 544 ms; 0 breaches; heap peak 32,816; 56 pages | 34,093 events; 80 ms; 0 breaches; heap peak 32,560; 57 pages |

The longest gap of 544 ms on 98 SE b1 was not looked into; it falls in the start in which the wizard was cancelled and a Run box opened the wrong window.
