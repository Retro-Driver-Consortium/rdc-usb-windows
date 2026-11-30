# 0028 - Limits WINUSB's documents state of its Windows 95 and Windows NT hosts

**State:** open, as facts to check. Each limit is a statement in WINUSB's or WINUSB 1.4's own documents, about the parts of them this repository's `src/vxd` and `src/nt` hosts take; none was read here and none is a defect of this repository's code unless a test record says so. Nothing is changed. The two hosts are to be retired in favour of this project's WDM drivers on rdc-winwdm (roadmap question 493), so these limits bear on what that route must not lose.

## What the documents state

Sources, as read: WINUSB 1.2 (commit `931b07fed072d1234be0c9c70c0760d43a746722`), `MANUAL.md`, "Known limitations" and section 3c; WINUSB 1.4 (its NT line, as it stood at 1.3; commit `bf571d257a2d3527edfa154f171f9290072ec799`), `README.md`, "Known limitations", "Drive letters" and "Testing". The text of neither is copied here.

| Limit | Stated by | Bears on |
|---|---|---|
| Not tested on a multiprocessor NT | WINUSB 1.4, "Known limitations" | `src/nt`; the test plan's multiprocessor NT 4.0 machine (`testing/test-plan.md`) |
| NT 3.1 to 4.0 give drive letters to at most `MaxPartitions` partitions per USB disk slot (8 by default, up to 24 there); here the default is 8 (`RdcUsbStorageMaxPartitions`, `using/settings-nt.md` of the retired NT host) | WINUSB 1.4, "Known limitations" | `src/nt` letters; `rdcumon` |
| NT 3.1 takes an LBA extended partition (type 0F) for a partition of its own and does not see the logical drives in it, so such a container gets no letter | WINUSB 1.4, "Drive letters" | `src/nt` letters |
| The USB slots stay removable disks: a fixed disk's partitions and size would be read once and never again for another medium, NT 3.1 cannot make partition devices later at all, and a fixed USB disk at boot would take drive letters before the internal disks | WINUSB 1.4, "Drive letters" | `src/nt` letters |
| NT 3.x and 4.0 start from a USB disk only through the BIOS (`multi(...)` in `BOOT.INI`), not with `scsi(...)` and `NTBOOTDD.SYS` | WINUSB 1.4, "Known limitations" | The NT driver disk (design record 0012) |
| GPT disks need a separate GPT disk driver for NT (MBRGPTNT, a project of the same author); Windows 2000 and 32-bit XP cannot read GPT | WINUSB 1.4, "Drive letters" | `src/nt` letters; the NT 3.1 to 4.0 disk path |
| NT 3.x File Manager reads its drive list only when it starts; new drive letters appear there after File Manager is reopened | WINUSB 1.4, "Drive letters" | `rdcumon`; NT 3.x drive-letter visibility |
| Multimedia keys are not supported | WINUSB 1.4, "Known limitations" | The keyboard port (`ntinput.c`, `ntkeys.c`) |
| On NT 3.51 under QEMU the guest needs the option `-icount shift=auto,sleep=on`, or its clock stalls during boot; the document calls it an emulator timing issue, not seen on real hardware or on NT 3.1, 3.5 or 4.0 | WINUSB 1.4, "Known limitations" | Every NT 3.51 emulator reading |
| NT 3.5 was read in QEMU for boot, enumeration and hot plug, plus a manual test by the author; the rest of the verified list is NT 3.1 SP0, NT 3.51 and NT 4.0 SP6 | WINUSB 1.4, "Testing" | The test plan's NT 3.5 row |
| A Windows 95, 98 or ME booted from a USB stick cannot reach that disk through the BIOS after shutdown (the "It's now safe" screen, "Restart in MS-DOS mode") | WINUSB 1.2, "Known limitations" | `src/vxd`; Windows 95 |
| The WDM bridge for Windows 98 and ME has no isochronous transfers | WINUSB 1.2, section 3c and "Known limitations" | Not this repository's part (the bridge is not carried); for comparison with the WDM drivers' isochronous support (task 2.5) |
| WINUSB 1.2's Windows 95 to ME VxD reads `SYSTEM.INI` at boot only, and a controller installed while Windows runs gets its `SYSTEM.INI` options at the next boot, because VMM offers no profile service after Windows has started | WINUSB 1.2, section 3b; `src/vxd/platvxd.c` (`profile_ok`) | Why this repository's VxD reads a registry key at `Init_Complete` and no INI file (`using/settings-from-winusb.md`) |

## Not taken here

Limits of WINUSB's Windows 2000 and XP build, its text-mode Setup media beyond NT 3.1 to 4.0, its touchpad, camera, audio and input parts, and its DOS and Windows 1 to 3 parts are for the repositories that have those parts, or are not carried (`roadmap.md`, "Learned from WINUSB and WINUSB 1.4").
