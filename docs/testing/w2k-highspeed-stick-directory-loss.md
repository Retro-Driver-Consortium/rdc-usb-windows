# The High-Speed stick's lost directory entry on Windows 2000

The first reading of `rdcuxhci.sys` on the NT family (`rdcuxhci-first-reading-nt-family.md` on branch `wt/guests-nt`, note 10) and the guest reading of `split-first-moves.md` saw the same thing on Windows 2000 SP4: a file copied to a High-Speed stick compared equal in the guest, but the stick image the host read afterwards held no directory entry for it, while a SuperSpeed stick's file was there. This record finds the cause. Every reading here is an emulator reading, in QEMU; each cell was read three times. Nothing here was read on a real machine. The driver was not changed.

## Answer

**Windows 2000 writes a copied file's directory entry and FAT about 8 to 13 seconds after the copy returns, from its cache; a stick taken out before that loses the entry, whatever the host controller driver and whatever the speed.** The earlier readings took the High-Speed stick out within about a second of the copy, and the SuperSpeed one by a restart, which writes the cache out first. Confidence: high.

- Unplugged at once (as the earlier readings did): the entry was lost in 3 of 3 runs in every configuration: this project's driver at High Speed and at SuperSpeed, xHCI98 3.6.0.0's driver at both, and Windows 2000's own EHCI driver.
- Unplugged 20 s or 120 s after the copy, or after a flush, an eject or a shut down with the stick in: the entry and the whole file were on the image in 3 of 3 runs in every configuration (72 runs).
- On the stick's side of the bus (QEMU's packet capture of the stick), Windows sent no write to the root directory or the FAT until 8.2 to 12.6 s after the copy in every run that waited, at both speeds and under all three drivers; in the immediate unplugs it had sent none.
- This project's driver completed every request it was given: 11,088 URBs in and 11,088 out with `STATUS_SUCCESS` and USBD status 0 over its 36 runs, none outstanding at an unplug, and the controller's counters `transfers submitted` and `transfers completed` equal before each unplug. Every command the device received was answered with a good status, except the same two commands QEMU's disk refuses in every configuration (below).

So the loss is Windows 2000's, not this driver's, and not tied to High Speed. What should change is the earlier readings' procedure (below), not the driver.

## The matrix

Each cell three runs, each run a new start of the same prepared guest and a new stick image. "Kept": the image read back on the host held `RANDS.BIN` in its root directory with the SHA-256 of the file copied; "lost": no entry.

| Driver | Controller, speed | Unplugged at once | After 20 s | After 120 s | Flush, then unplugged | Eject, then unplugged | Shut down with the stick in |
|---|---|---|---|---|---|---|---|
| `rdcuxhci.sys` (test build) | `qemu-xhci`, High Speed | lost 3/3 | kept 3/3 | kept 3/3 | kept 3/3 | kept 3/3 | kept 3/3 |
| `rdcuxhci.sys` (test build) | `qemu-xhci`, SuperSpeed | lost 3/3 | kept 3/3 | kept 3/3 | kept 3/3 | kept 3/3 | kept 3/3 |
| xHCI98 3.6.0.0 `xhci98.sys` | `qemu-xhci`, High Speed | lost 3/3 | kept 3/3 | kept 3/3 | kept 3/3 | kept 3/3 | kept 3/3 |
| xHCI98 3.6.0.0 `xhci98.sys` | `qemu-xhci`, SuperSpeed | lost 3/3 | kept 3/3 | kept 3/3 | kept 3/3 | kept 3/3 | kept 3/3 |
| Windows 2000's `usbehci.sys` | `usb-ehci`, High Speed | lost 3/3 | kept 3/3 | kept 3/3 | kept 3/3 | kept 3/3 | kept 3/3 |

In every run the guest's copy and its byte-for-byte compare (`fc /b`) passed. Two further runs, set aside from the matrix, unplugged this project's driver's stick (High Speed and SuperSpeed, one each) about 10 s after the copy, because the first build of the eject tool did not find `CM_Request_Device_EjectA`, which Windows 2000 exports from `setupapi.dll`, not `cfgmgr32.dll` (the tool was corrected and those two cells run again): both lost the entry; their last data write came at 7.7 and 8.0 s and no directory or FAT write before the unplug at 10.1 and 10.2 s.

## What reached the stick, and when

Times are seconds after the host read the guest's `R MARK copy-start` line on COM1, from the packet capture of the stick (QEMU's `pcap` property of the `usb-storage` device: every CBW, data stage and CSW, with the host's time); the guest's own copy began about 0.1 to 0.5 s before that line was read, so its first write (the boot sector's, below) shows as a small negative time. The stick's FAT16 layout: partition at LBA 63, the two FATs at 64 and 316, the root directory at 568 to 599, data from 600.

**Waited 20 s, this project's driver, High Speed** (`rdcu-hs-u20-1`), the commands that are not file data:

```
-0.41 WRITE(10) lba 63  blocks 1  boot sector  CSW 0
11.54 WRITE(10) lba 568 blocks 8  root dir     CSW 0
11.55 WRITE(10) lba 64  blocks 2  FAT 1        CSW 0
11.55 WRITE(10) lba 316 blocks 2  FAT 2        CSW 0
11.55 WRITE(10) lba 63  blocks 1  boot sector  CSW 0
11.56 WRITE(10) lba 64  blocks 1  FAT 1        CSW 0
11.56 WRITE(10) lba 316 blocks 1  FAT 2        CSW 0
unplugged at 20.2
```

**The same at SuperSpeed** (`rdcu-ss-u20-1`): the same writes, the directory at 11.13 s, unplugged at 20.2. **Unplugged at once** (`rdcu-hs-u0-1`): only the boot sector's write at -0.48 and a PREVENT ALLOW, then the unplug at 0.0; no directory, no FAT. **Eject** (`rdcu-hs-eject-1`, `CM_Request_Device_Eject ... CR 0, veto type 0`): the whole file's data, then FAT 0.26, root directory 0.27, boot sector 0.58, `SYNCHRONIZE CACHE` 0.59 with CSW 0, unplugged at 11.1. **Flush** (`FlushFileBuffers done (error 0)`): the same writes and one `SYNCHRONIZE CACHE` within 0.4 s. **Shut down**: the same at 9.4 to 11.5 s, then two `SYNCHRONIZE CACHE` at the shut down.

Across all runs that waited without a flush (20 s, 120 s, shut down: 45 runs), the 1 MiB of data reached the stick in 16 to 19 writes of up to 128 blocks, a pair about every second (Windows' lazy writer), the last at 6.0 to 10.1 s, and the root directory's write at 8.2 to 12.6 s; the High-Speed and SuperSpeed runs fall in the same range under each driver (this project's: High Speed 8.5 to 12.2 s, SuperSpeed 9.1 to 11.5 s; xHCI98's: 8.4 to 12.5 s and 8.2 to 12.6 s; EHCI: 9.2 to 11.8 s). No `SYNCHRONIZE CACHE` came in the 20 s and 120 s runs; in the shut down runs two came at the shut down. In the immediate unplugs at most three data writes had arrived; the image held a few of the file's clusters (in 3 of the 15 runs none) with their FAT entries free (128 of 128), and no entry.

The difference between High Speed and SuperSpeed is therefore not in what Windows sends or in what the driver does with it: the command streams are the same at both, in content and in time. The earlier readings' difference was in the procedure (next section).

**Commands refused by the device**, the same in every configuration: `MODE SENSE(6)` (four per run) and `READ FORMAT CAPACITIES` (three) at the stick's arrival, CSW status 1; QEMU's disk does not support them, and they are answered so under all three drivers. Every other command had CSW status 0.

## The driver's side

The test build's per-request log was on in every run of this project's driver (`RdcUsbQemuStageFault` bit 3 in the machine-wide key, `docs/using/settings.md`; `rdcuxhci: urb: log on` at each start): every URB IRP sent to a device PDO logged as it arrives and as it is completed (`src/wdm/rdcu_hcd_urb.c`, `HcdQemuUrbIn`, `HcdQemuUrbOut`). Over the 36 runs: 11,088 in, 11,088 out, every one out with NTSTATUS 0 and USBD status 0, none left outstanding; the number per run is about three per SCSI command (CBW, data, CSW) and the control requests. In every run of this driver the counters `transfers submitted` and `transfers completed` stood equal at their last trace before the stick left, and `transfers cancelled` was 0 throughout. At an unplug the surprise removal and the removal then followed (`rdcu-hs-u0-1`):

```
rdcuxhci: urb: in seq/irp/pdo/function+00: 000001C1 81E0C008 81E29850 00000009
rdcuxhci: urb: out seq/irp/ntstatus/usbd+00: 000001C2 81E0C008 00000000 00000000
rdcuxhci: transfers submitted=000000DF
rdcuxhci: transfers completed=000000DF
rdcuxhci: event: port status change on port=00000004
...
rdcuxhci: hcd: device PDO PnP minor=00000017
...
rdcuxhci: hcd: device PDO PnP minor=00000002
```

No transfer was cancelled or failed at an unplug (`transfers cancelled=00000000`), because none was in flight: Windows had not yet sent the directory's write. The driver is not the cause; no function or line of it is implicated.

## What Windows says the stick is

`WSTK info`, in every run, the same under all three drivers and at both speeds: drive type 2 (removable); file system "FAT" (the image is FAT16; FAT32 was not read); media type 11 (removable media); storage descriptor removable media 1, bus type 7 (USB), "QEMU" "QEMU HARDDISK"; `IOCTL_DISK_GET_CACHE_INFORMATION`: read cache 1, write cache 1, not savable; the volume's device characteristics `00000021` (removable media, device is mounted); the USB devnode's capabilities `00000014` (removable, not eject-capable, surprise removal not marked OK); the disk devnode's `00000010`. Windows 2000 has no removal policy property (`CM_DRP_REMOVAL_POLICY` answered CR 53, invalid property) and no "Optimize for quick removal" choice: it treats the stick as a removable disk with a write cache and writes its file system's metadata lazily.

## The host's side

The stick image was a qcow2 file opened by `blockdev-add` with QEMU's default cache mode, plugged with `device_add` (`removable=on`). After each unplug the host deleted the node (`blockdev-del`, which flushes and closes the file) and read the image, and read it again after QEMU had exited; in all 75 runs that unplugged, the two reads agreed on the root directory, the entry and the FAT. In 2 of those 75 the node was still held when the host asked (`Node rstk is in use`), and the first read was made with the file still open; the read after QEMU's exit agreed with it. A shut down run's image was read after QEMU's exit only. The earlier readings (`run_rdcu.py` on branch `wt/guests-nt`) read the image after QEMU's exit, at both speeds, the same way. The host's reading is not the cause: the packet capture shows the device never received the directory's write.

## Why the earlier readings differed by speed

In `tests/guests/rdcu-nt/guest/RLEG.CMD` (branch `wt/guests-nt`, commit `1d8d8d0`) the SuperSpeed stick (phase 2, line 99) was followed by `R RESTART` (line 108), a restart with the stick still in, a few seconds later: a shut down writes the cache out, so the file was kept. The High-Speed stick (phase 3, line 122) was followed at once by `R WANT unplug stick` (line 125); the 20 s pause (`ping -n 21`, line 126) comes after that request, not before it. In the split reading's run the copy's check and the unplug fall in the same second of the host's log (`669 s ... CHECK stick-hs-write PASS`, `669 s ... unplugged stick`). Its image, read again here, holds 40 of `RAND2.BIN`'s 128 clusters, in place from cluster 258, their FAT entries free, and no entry: the earlier note's "the file's data was on the image" was in part.

The E0 baseline of xHCI98 3.6.0.0 (`e0-xhci98-3.6.0.0-baseline.md`) read its Windows 2000 stick at High Speed (`p2=4,p3=0`, 480 Mb/s) and kept every file because it never unplugged soon after a copy (`tests/guests/guest/E0LEG.CMD`): `RAND1.BIN` (line 77) was followed by the audio device's plug and its waits (about 150 s or more) before the unplug (line 99); `RAND2.BIN` by the controller's removal through `DIF_REMOVE`, an orderly removal; `RAND3.BIN` by the switch off.

## What should change

- **The test procedure, not the driver.** A reading that unplugs a stick on Windows 2000 must first let Windows write it out: stop the stick (`CM_Request_Device_Eject`, what "Unplug or Eject Hardware" does; `WSTK eject` here) or flush its volume (`FlushFileBuffers` on `\\.\X:`; `WSTK flush`), or wait at least 20 s after the copy before the unplug (Windows' own write came by 12.6 s in every run here; 20 s left no loss in 15 of 15 runs, 120 s in 15 of 15). In `RLEG.CMD` that is before line 125. The first NT-family record's note 10 and the split record's High-Speed row can then be read again; their result as they stand is this Windows behaviour, not a fault at High Speed.
- **xHCI98's documents** already tell the user to stop the device first: its `README.md` (commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`), "Removing a device safely": "2000: Stop it in "Unplug or Eject Hardware", then unplug." They do not say why, and E0's scripts did not need it.

**What would overturn this:** a run in which this project's driver loses the entry when the stick is taken out 20 s or more after the copy, or after a flush or an eject, while another driver keeps it; or a packet capture in which Windows' directory write reaches the device and the image lacks it. None of the 90 runs showed either. On a real machine the timing of Windows' lazy writer and of the stick's own cache differs; that was not read.

## What was run

| Item | Value |
|---|---|
| This project's driver | `src/wdm` at `5509682` (`dev`), test build (`qemu` flavour, x86) by `scripts/build-wdm.ps1` with the Windows 2000 DDK and MSVC 6.0, against rdc-usb-core at `65226052770f77882480275e2fb57e78aff3662f` (the commit `src/wdm/core.commit` names); `rdcuxhci.sys` SHA-256 `8610983dbefd6502750fee2570328608bf4120d18edaa832a2be1a4608ee26b8`, `rdcuxhci.inf` `c6074ca7870a507adfe65d6632299ff7d2cc81062b2629b573f9ad4e1e479221`; installed as Have Disk does it (`RDCUDEV havedisk`, exit 0) |
| xHCI98 | Its release folder `releases/3.6.0.0` at commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5` (xHCI98 3.6.0.0), `nt-x86/xhci98.sys` SHA-256 `0e53a938f7777c81d7145c6666f0ac2b554f7ec96ae3b657fc96fe088a642b8f`, `INSTALL.BAT` `2883f6a500377cb20829df64edc8a772830741b6d1ea6c7e06eb07698e98d207` (the E0 reading's files); installed by `INSTALL.BAT /console /yes /nopause` (exit 3, as in E0) |
| Windows' own EHCI | `usb.inf`'s EHCI section on QEMU's `usb-ehci` (`PCI\VEN_8086&DEV_24CD`), installed by Windows itself. The image has no `usbd.sys` (its USB 1.1 stack was never installed), the EHCI section does not copy it, and `usbhub20.sys` imports it: a first try stopped at the next start with STOP `0xC000026C`, `usbhub20.sys` "could not be loaded", status `0xC0000034`, read twice. The reading took `usbd.sys` from the image's own `Driver Cache\i386\sp4.cab` (`expand -F:usbd.sys`) before that start; the system then started and served the stick |
| Guest | Windows 2000 Professional SP4, xHCI98's image (SHA-256 `6c77e4f02bcdd251b25f2551646a62a5db8cd6f0b6173b15f29838037ccf32df`), only read, through qcow2 overlays: one prepared overlay per driver (the poller, the install, a first stick plugged once), and one overlay of it per run; `-machine pc,acpi=off -cpu pentium3,-apic -m 512`, Cirrus VGA, IDE, as the earlier readings |
| Controllers | `qemu-xhci,p2=4,p3=4` (the stick at 5000 Mb/s by QEMU's `info usb`) for SuperSpeed, `p2=4,p3=0` (480 Mb/s) for High Speed, as the earlier readings; `usb-ehci` (480 Mb/s) with no xHCI controller for the EHCI cells |
| Stick | `usb-storage`, `removable=on`, serial `RDCUSTICK001`, on root port 4; a new FAT16 qcow2 image per run (QEMU's `vvfat` over a folder holding `TESTDATA.BIN`, 1 MiB of random bytes), the file copied a new 1 MiB of random bytes as `RANDS.BIN` |
| Emulator | QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), TCG; up to nine guests at once |
| Scripts | `tests/guests/w2k-stick/` as committed with this record (`README.md` says what each does): the guest copies the file, compares it and takes the stick out as the cell says; the host plugs and unplugs over QMP, captures the stick's packets, samples its block statistics, reads the image back and decodes the commands |

The eject tool was corrected while the matrix ran (above); every eject cell in the matrix ran with the corrected tool, and only the eject path of the tool changed.

## Not read

- A real machine; another stick model; a FAT32 stick (the image was FAT16 in every run); NTFS.
- How long after the copy Windows 2000 writes the metadata under other loads; the 10 s unplug was read twice and only with this project's driver.
- Windows XP and later on the same procedure: XP's removal policy ("Optimize for quick removal") changes this, and was not read here.
