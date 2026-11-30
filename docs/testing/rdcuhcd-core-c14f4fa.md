# RDCUHCD.VXD at rdc-usb-core c14f4fa: Windows 95 OSR2, the PIIX3 UHCI and the ICH9 EHCI with UHCI companions

Code removed: the code this record is about, the Windows 95 host `RDCUHCD.VXD` in `src/vxd`, is no longer in the tree. Roadmap question 493 (maintainers: "Retire them. See if WINWDM is capable enough, if not augment it with what we have done.") retired it, and the maintainers decided to take it out for release 1 (roadmap task 25.9) without waiting for rdc-winwdm's readings; this project's WDM drivers serve Windows 95 on rdc-winwdm. `src/vxd/pfw` and `src/vxd/vsd` are not part of it and stay. The record stays as history; the code is in this repository's history.

What was read after `src/vxd/core.commit` moved from rdc-usb-core `48c434c` to `c14f4faaf78e38863a3d98da35ef04cd7e84c828` (design record 0003, section 22), whose folders this host builds are those of `b999a7976dba73186e8437badb025b649081372e`: that repository's record 0042 (suspend and resume with the devices kept, its task 3.29: the controller entries `UsbSuspendController` and `UsbResumeController`, the EHCI core's `Suspend` and `Resume`, its register users counted, its hand-off failing the start at a read of all ones) and record 0045's statements in `usbnt.h`. No line of `src/vxd` changed but `core.commit`, and this host calls neither entry (roadmap question 425). A smoke reading, each start made with the new image and, for the comparison, with the image at `48c434c`, on overlays of the same base. **Every guest reading here is an emulator reading**, in QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), TCG; each start was read once (single readings). Nothing here was read on a real machine.

## Answer

- **The image builds, links and runs at the new pin.** 102,325 bytes (24 preload pages), 4,912 bytes longer than at `48c434c` (97,413, 23 preload pages): `_LTEXT` 4,589 bytes, `CONST` 784 bytes and `CONST2` 32 bytes longer, most of it the EHCI core's suspend and resume and `usbdisc.c`'s two entries, and one more page. It asks Windows for the same 18 service calls. On Windows 95 OSR2, with QEMU's PIIX3 UHCI and with the ICH9 EHCI and its three UHCI companions, the controllers were found and started, a keyboard and a stick enumerated, the stick test wrote 64 KB at the stick's last blocks and read it back equal in the guest, and the host found those blocks in the image equal to the pattern; the unplugs were seen. 2 starts with devices, 2 passed.
- **Both `System_Exit`s clean**: the controllers stopped, no `USB_ERR_DMAKEPT`, no halt left unproven, nothing fenced; on the ICH9 nothing logged after Windows' four wizards were answered, as at `48c434c`.
- **The log of each start is that of the same start of the image at `48c434c`**, line for line, but for the times, the figures and the pool's linear address, one page lower with the image one page longer. The image at `48c434c` read here is the one `rdcuhcd-core-48c434c.md` lists, to the byte, and its figures at `System_Exit` are the ones listed there. On the ICH9 the heap is 16 bytes larger (25,280 bytes, peak 31,248, where `48c434c` has 25,264 and 31,232): the EHCI core's controller state gained the suspend's fields (record 0042, section 4.1), 16 bytes.
- **Record 0042's entries are not called by this host** (question 425): no line of a suspend or a resume in any log. **The hand-off's new failure is not reached**: QEMU's EHCI carries no legacy support capability, and its start logged as before.

## What was built and read

| Part | Identified by |
|---|---|
| rdc-usb-windows | branch `wt/pin20` |
| rdc-usb-core | a detached worktree at `b999a7976dba73186e8437badb025b649081372e`, removed after, for the image read; the image built again against a detached worktree at `c14f4faaf78e38863a3d98da35ef04cd7e84c828`, the same bytes; for the comparison, the branch's base built against a detached worktree at `48c434c357cb2637e116fb0787f859b837ecbf47` |
| `RDCUHCD.VXD` | 102,325 bytes, SHA-256 `ab06b54d79c134d6b188c84cfd05928b7a5982fb4b7a3dc72940d615cf351e78`, 24 preload pages, by `scripts\build-vxd.ps1`; the INF unchanged, `cae53975b049db89a312299b816bc1f6e60432a99586c33dc35c9a91cdcc3e77` |
| `RDCUHCD.VXD` at `48c434c` | 97,413 bytes, SHA-256 `0d296f286bbe628a20b32e57cfda0516350db44317f3c45c4f514da21c996827`, 23 preload pages |

### The build and the checks

| Check | Result |
|---|---|
| `scripts\build-vxd.ps1 -CoreDir <the worktree>` | the image linked, every unit compiled with `-wx -we` and no warning; `rdcukept.c` left out as section 20 has it |
| `scripts\check-imports.ps1` | `RDCUHCD.VXD` 18 service calls, each in its list (unchanged); 5 binaries within their lists (with `src/nt`'s four) |
| `scripts\check-settings.ps1 -CoreDir <the worktree>\candidate\xhci98` | 183 settings, passed |
| `tests\test-checks.ps1` | 184 cases, all passed |
| `tests\run-host-tests.ps1 -CoreDir <the worktree>` | 33 suites and the amd64 leg of `test_streams_map`, 0 failures; `test_vxdsmb` 29 checks |
| `scripts\check-text.ps1` | every file ASCII with CRLF endings (841 files) |
| `scripts/arrival-vxd/vxdranges.py --self-test`, `check --source-repo <rdc-usb-core's external/WINUSB>` | self-test 0 failures; ranges check 0 failures |

The checks were run on the branch after `dev` was merged into it, with `src/nt/class.commit` at rdc-usb-class-drivers `427c03e`; the image built then is the one read, to the byte. `scripts\build.ps1` as a whole was not run: `src/wdm` pins another commit of the core.

## The guests and the machines

`tests/guests/rdcu-vxd/vmvxd.py`, on two fresh qcow2 overlays of the Windows 95 OSR2 image `rdcuhcd-first-image.md` names (`osr2`, SHA-256 `61da28e6123dafedb79430a635afa5fd291c366306f51c5e0552beb2aea74d50`), one for each image, with `--win95`; the base only read, the overlays deleted after. On each, as `rdcuhcd-core-48c434c.md` describes: the install start (i1, `--hc piix3`): Windows' Update Device Driver Wizard for "PCI Universal Serial Bus" answered (Next, "Windows was unable to locate a driver", Finish), `RDVXD.BAT D inst` (the file, `StaticVxD`, the nine settings at their defaults), `regedit /s D:\RDSTK.REG` (`RdcUsbStickTestKB` 64, read in the next starts' logs), then Start, Shut Down. Start b1 with `--hc piix3`: the keyboard on port 1 and the stick on port 2, both full speed. Start b2 with `--hc ich9`: a full-speed keyboard (`--usb1`) on EHCI port 1, the stick on EHCI port 2 (high speed), then Windows' wizard for each of the four controllers answered Next and Finish. In each start, after the stick test the stick and the keyboard were unplugged; then Start, Shut Down. The same stick image in both starts of an overlay; `stickcheck` read after each. The two overlays' starts ran beside each other and beside other guests.

## What was read

| Check | OSR2, b1 PIIX3 UHCI | OSR2, b2 ICH9 |
|---|---|---|
| Load | VMM 4.00; 32 devnodes, none left alone; the UHCI "may be taken" (problem 28) | VMM 4.00; 37 devnodes, none left alone; the four controllers "may be taken" (problem 1) |
| Start | UHCI 8086:7020 at 00:03.0, 2 ports, polled; PCI command 0107 before and after | EHCI 8086:293A at 00:1D.7, "6 ports, 3 companion controller(s)"; three UHCI, 2 ports each, polled; PCI command 0107 before and after on all four |
| Keyboard | full speed, UHCI port 1 | full speed, handed to the companion: UHCI port 1 |
| Stick | full speed, UHCI port 2, 64 bytes a packet; 128 blocks at LBA 1,032,064, seed a5, written 231 ms, read 232 ms, equal; host equal | high speed, EHCI port 2, 512 bytes a packet; written 9 ms, read 40 ms, equal; host equal |
| Unplug | stick and keyboard "removed", "gone" | the same |
| After the wizards were answered | no wizard (answered at i1) | nothing logged |
| `System_Exit` | the controllers stopped; no halt left unproven, nothing fenced | the same |
| Figures at `System_Exit` | 2,568 events; longest gap 23 ms; longest work stretch 9,420 us; 0 breaches; heap 5,616, peak 12,832; 47 of 112 DMA pages | 12,645 events; longest gap 25 ms; longest work stretch 10,108 us; 0 breaches; heap 25,280, peak 31,248; 50 of 112 DMA pages |
| The image at `48c434c`, the same start | the same lines; stick written 228 ms, read 234 ms, equal, host equal; heap 5,616, peak 12,832; 47 DMA pages | the same lines; stick written 6 ms, read 1 ms, equal, host equal; heap 25,264, peak 31,232; 50 DMA pages |

The counts of events differ with how long each start ran before its shutdown.

## To be read at this pin

- Windows 95 first release and OSR2 with the OSR 2.1 USB supplement; Windows 98 SE.
- OHCI (`--hc ohci`), `qemu-xhci` and `nec-usb-xhci`, and a standalone EHCI (`--hc ehci`) on each.
- A hub with a mouse behind it, and a stick plugged again, as the earlier pins' readings had them.
- An EHCI whose hand-off reads all ones (record 0042, section 5.2), and a controller that reads all ones at a poll or a stop (record 0044), which no harness configuration of this host reaches; the SMBus answer of section 20 on a real machine with a 1002:4396.
