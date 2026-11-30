# RDCUHCD.VXD at rdc-usb-core 1fbca90: Windows 98 SE, OHCI and the ICH9 EHCI with UHCI companions

Code removed: the code this record is about, the Windows 95 host `RDCUHCD.VXD` in `src/vxd`, is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired it, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve Windows 95 on rdc-winwdm. `src/vxd/pfw` and `src/vxd/vsd` are not part of it and stay. The record stays as history; the code is in this repository's history.

What was read after `src/vxd/core.commit` moved from rdc-usb-core `4b55059` to `1fbca9085b74d03bff78d8cff3590734262b19fe` (design record 0003, section 19): the OHCI cancel keeping a part-done TD's toggle and taking back every TD still on the ED's queue (that repository's record 0029), and EHCI `QhAlloc` counting the qTDs it took when one cannot be allocated (its roadmap task 3.4), with no line of `src/vxd` changed but `core.commit`'s. **Every guest reading here is an emulator reading**, in QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), TCG; each start was read once (single readings). Nothing here was read on a real machine.

## Answer

- **The image builds, links and runs at the new pin with no change to the host.** It is as long as at `4b55059` (91,949 bytes, 21 preload pages) and asks Windows for the same 18 service calls. On Windows 98 SE, with QEMU's `pci-ohci` and with the ICH9 EHCI and its three UHCI companions, the controllers were found and started, a keyboard, a hub with a mouse behind it and a stick enumerated, the stick test wrote 64 KB at the stick's last blocks and read it back equal in the guest, and the host found those blocks in the image equal to the pattern; the unplugs were seen. 3 starts with devices, 3 passed.
- **OHCI, where record 0029's change is**: every device unplugged, the hub last, its status pipe open: each "removed" and "gone"; the hub plugged again with the stick behind it and the stick test run again on the new device, equal in the guest and on the host. At `System_Exit` the controller stopped, with no halt left unproven and nothing fenced; the heap back at its figure before any device (2,304 bytes; peak 4,800), 39 of 112 DMA pages, 0 breaches. The OHCI had not been read on Windows 98 SE before; `rdcuhcd-ehci-ohci.md` read it on Windows 95's first release.
- **ICH9, as at `4b55059`**: every line read has the meaning it had in `rdcuhcd-core-4b55059.md`'s ICH9 column: PCI command 0107 before and after each start; after Windows' wizards were cancelled, `uhci: controller gone (status ffff)` three times; at `System_Exit` the EHCI not seen to halt, `USB_ERR_DMAKEPT`, and the fence: `bus mastering off: PCI command 0100, now 0100`. Heap peak 37,472 bytes and 60 of 112 DMA pages, the same figures.
- **The longest gap of 547 ms did not repeat.** Section 18's reading logged 547 ms on the ICH9; the two ICH9 starts here logged 138 ms and 46 ms, each already so in the figures logged every 1,024 passes, before the unplug. The longest work stretch, already at its figure in the first 20 passes (the start), was 59,366 us and 24,488 us, where it was 9,414 us at `4b55059`. Three readings of the same start on the same emulator give 547, 138 and 46 ms; nothing in this pin touches what an EHCI or UHCI start does but an allocation failure that did not happen, so chance and the emulator's load are not told apart by them. Not looked into further.
- **Not read:** Windows 95 OSR2 and the first release; `qemu-xhci` (no file of the interim xHCI core changed); a cancel part-way through a TD of several packets, which is what record 0029 fixes: no client of this image cancels a transfer it has queued (section 19), and the core's own cancels in these readings were of pipes closed at a device's removal, with no bulk transfer moving; an allocation failing in `QhAlloc`.

## What was built and read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/pin6`, `fbd7768` |
| rdc-usb-core | a detached worktree at `1fbca9085b74d03bff78d8cff3590734262b19fe`, removed after |
| `RDCUHCD.VXD` | 91,949 bytes, SHA-256 `823cf49e52a2c70d3521e2d931512a9f2118a87f5dda733dcddf03bec0a2984a`, 21 preload pages, by `scripts\build-vxd.ps1`; the INF unchanged, `cae53975b049db89a312299b816bc1f6e60432a99586c33dc35c9a91cdcc3e77` |

The image at `4b55059` (`rdcuhcd-core-4b55059.md`, SHA-256 `a5ff04cb68e8fc42807836aa800f142022dd3cc767e5a4ae89edf0447a2d818c`) is as long; the two differ in 29,820 bytes, not traced further than the OHCI core's code and what follows it.

### The build and the checks

| Check | Result |
|---|---|
| `scripts\build.ps1 -CoreDir <the worktree>\candidate\xhci98` (every folder; `src\wdm` at its own pin `4d76b86`, whose `candidate/xhci98` is the same at `1fbca90`: `git diff --stat 4d76b86 1fbca90 -- candidate/xhci98` empty) | BUILD PASSED; `src\vxd`: the image linked, every unit compiled with `-wx -we` and no warning |
| `scripts\check-imports.ps1`, flavours release and qemu | `RDCUHCD.VXD` 18 service calls, each in its list (unchanged) |
| `scripts\check-text.ps1` | 614 files, this record among them, ASCII with CRLF endings |
| `scripts\check-settings.ps1` | 128 settings |
| `scripts/arrival-vxd/vxdranges.py --self-test`, `check` | self-test 0 failures; ranges check 0 failures |

## The guests and the machines

`tests/guests/rdcu-vxd/vmvxd.py`, on a fresh qcow2 overlay of the Windows 98 SE image `rdcuhcd-first-image.md` names, the base only read, the overlay deleted after. The install start (i1, `--hc ohci`): Windows' wizard for the controller ("Standard OpenHCI USB Host Controller") answered with Escape, `RDVXD.BAT` (the file, the nine settings at their defaults), `regedit /s` on `RDSTK.REG` (`RdcUsbStickTestKB` 64, `RdcUsbOhciOutPackets` 32, read back in the next starts' logs), `SHExitWindowsEx 1`. Start b1 with `--hc ohci`, b2 and b3 with `--hc ich9`.

- **b1, OHCI**: the keyboard on port 1, the stick on port 2, a hub on port 3 with a mouse at 3.1, each full speed. Then the stick, the keyboard, the mouse and the hub unplugged (the hub by `device_del`), Windows' wizard still up; the hub plugged again on port 3 and the stick at its port 2; then the wizard answered with Escape and Windows shut down.
- **b2 and b3, ICH9**: as `rdcuhcd-core-4b55059.md`'s b2: a full-speed keyboard (`--usb1`) on EHCI port 1, the stick on port 2 (high speed), a hub on port 3 with a full-speed mouse at 3.1; after the figures logged at 1,024 passes the stick and the keyboard unplugged, Windows' wizards answered with Escape, and Windows shut down.

An earlier install start on another overlay was given up: the run command was typed before the desktop had come up and opened programs on it. That overlay was deleted and the install begun again on a new one.

## What was read

| Check | 98 SE, b1 OHCI | 98 SE, b2 ICH9 | 98 SE, b3 ICH9 |
|---|---|---|---|
| Load | VMM 4.0a; 51 devnodes, none left alone | VMM 4.0a; 53 devnodes, none left alone | as b2 |
| Start | OHCI 106b:003f at 00:03.0, "3 ports, revision 10", "OUT transfers in parts of at most 32 packets", polled; PCI command 0107 before and after | EHCI 8086:293a, 6 ports, 3 companions; three UHCI, 2 ports each, polled; PCI command 0107 before and after on all four | as b2 |
| Keyboard | full speed, OHCI port 1 | full speed, UHCI port 1 | as b2 |
| Stick | full speed, OHCI port 2, 64 bytes a packet; 128 blocks at LBA 1,032,064, seed a5, written 420 ms, read 23 ms, equal | high speed, EHCI port 2; written 24 ms, read 54 ms, equal; host equal | written 39 ms, read 23 ms, equal; host equal |
| Hub and mouse | hub 0409:55aa on OHCI port 3, 8 ports; mouse behind it | hub on UHCI port 1, mouse behind it | as b2 |
| Unplug | stick, keyboard, mouse and hub each "removed", "gone" | stick and keyboard "removed", "gone" | as b2 |
| Plugged again | the hub on port 3, the stick at its port 2: seed a6, written 415 ms, read 30 ms, equal; host equal (the a5 test's blocks written over by it, not compared) | none | none |
| After the wizards were answered | hub and stick "removed", "gone" | `uhci: controller gone (status ffff)` three times; hub and mouse "removed" | as b2 |
| `System_Exit` | the controllers stopped; no halt left unproven, nothing fenced | `did not halt at the stop`; fenced: `bus mastering off: PCI command 0100, now 0100`; `USB_ERR_DMAKEPT` logged | as b2 |
| Figures at `System_Exit` | 19,259 events; longest gap 51 ms; longest work stretch 8,563 us; 0 breaches; heap 2,304, peak 4,800; 39 of 112 DMA pages | 18,590 events; longest gap 138 ms; longest work stretch 59,366 us; 0 breaches; heap peak 37,472; 60 of 112 DMA pages | 16,803 events; longest gap 46 ms; longest work stretch 24,488 us; 0 breaches; heap peak 37,472; 60 of 112 DMA pages |
