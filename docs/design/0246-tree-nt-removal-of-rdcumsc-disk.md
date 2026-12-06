# 0246 - The USB Tree offers and runs the removal of a USB disk on Windows NT 3.1 to 4.0

**State.** Proposed. It is the Windows side of rdc-usb-function-drivers record 0097 (safe removal of a USB disk on NT 3.1 to 4.0), which carries out the maintainers' decision "Add eject to rdcumsc". Read on NT 4.0, 3.51, 3.5 and 3.1 (section 4).

## 1. Why

On NT 3.1 to 4.0 under rdc-winwdm's `WDMHOST.SYS` the stick's disk is made by the system's storage stack below `rdcumsc.sys`, not by a node of the host's list, so the Tree's rule (record 0065, section 5, `tr_usb_rule`) found no disk and said "not offered - no disk on it" (`docs/testing/tree-nt-winwdm.md`, step d). Record 0097 gives `rdcumsc` a raw child node with the hardware id `RDCUMS\NtDisk` for each disk unit, and makes the host's removal of the stick flush, lock and dismount the unit's volumes, and refuse while a file is open.

## 2. The change in this repository

- `tr_usb_ios_disk` (`src/tree/rdcu_tr_core.c`) takes `RDCUMS\NtDisk` as a disk id beside `RDCUMS\GenDisk` and `RDCUUAS\IosDisk`.
- `usb_facts` (`src/tree/rdcutree.c`) applies that function on Windows 95 and 98 as before and on NT only where the host is present (`tr_wcm_on`): the id exists only under the host, and a real Plug and Play system (2000 and later) has the system's own disk nodes.
- The Tree's list, report and `/eject` then treat the stick as any other with a disk: offered, its removal asked of the host, a refusal reported as the host gives it.
- `RDCUTR32.EXE` is rebuilt for the readings (single-tool build `scripts/build-tree.ps1`); `RDCUTR31.EXE` takes the same source.

## 3. Tests

- Host suite `tests/host/test_tr.c`: `tr_usb_ios_disk` takes the NT id (any letter case) and still refuses the CD ids, a prefix and a cut list (the whole suite: 2,580 checks, 0 failures).
- The Tree's request code: `WCM_WH_IOCTL_REMOVE` is the host's `0x0022A414` (`FILE_WRITE_ACCESS`), and the Tree opens the host's device for writing. The value it had (`0x00222414`) matched no host code, so every removal ended as a failure before the host was asked.
- An account that may not open the host's device for writing gets `CR_ACCESS_DENIED` from the removal, not `CR_FAILURE` (`tr_wcm_open_cr`, `src/tree/rdcu_tr_wcm.c`; `tests/host/test_trwcm.c`), so the Tree's existing answer says that the account may not remove the device and to run it as an administrator, not that the removal failed.
- The NT rig (`tests/guests/winwdm-usbd`, disk mode, record 0065's rig; self-test `run_oldtree.py selftest`, 86 tests):
  - The stick is a 40 MB disk image with one FAT16 partition holding `STICK.TAG`, so that NT 3.1 and 3.5 mount it as well. The 8 MB unformatted image used before was mounted by none of them.
  - The refusal: on the stick's letter (the one of `D:` to `H:` whose root holds `STICK.TAG`) the runner creates a file, writes and flushes it, and holds it open with no sharing: the only handle on the volume. With it open the runner asks the removal. Afterwards it reads the file back through the same handle and looks for the tag (`HOLD.TXT`), then closes and deletes the file.
  - The removal with nothing open follows. The runner then writes `GONE.TXT`: whether the stick's tag can no longer be read from its letter. That reading counts only where the list after the removal ended 0 and names no stick of its make.
  - Then the second report and the replug. The replug runs only after a removal that ended 0 with the volume gone. The runner writes `PHASE.TXT` "unplug". The harness takes the stick out (`device_del stk1`), checks its drive is closed and adds `REPLUG.TAG` with a nonce to the image. It puts the image back on the same port (`stk1r`, OHCI port 2) and records each step in `replug.txt`; a monitor error ends the replug. The runner reads `REPLUG.TAG` from whatever letter the stick gets (`REPLUGF.TXT`) and lists the devices again (`REPLUG.TXT`).
  - Drive probes run with `SetErrorMode(SEM_FAILCRITICALERRORS)`. On NT 3.51 a system box for the unformatted volume had stopped a run until its time ran out.
  - On NT 3.1, 3.5 and 3.51 the rig's OHCI INF carries the OUT packet budget of 32 (rdc-usb-core record 0009), as on NT 4.0.
  - The write-protected stick (`--readonly`): QEMU attaches the stick with `readonly=on`, also when it is put back. The runner's file cannot be created there, so the runner keeps that error (`WPROT` in `HANDLES.TXT`; 19 is the write protection) and holds the stick's own `STICK.TAG` open for reading with no sharing for the refusal, then reads it back. The judge also wants that error, the stick put back write-protected and one stick in the list. The removal's open may be the write-access one or, after one refused (`c00000a2` or `c0000022`), the read-only open of the same partition (record 0097, section 3.2).
  - The judges fail:
    - a finished run that does not offer the stick;
    - a removal that goes through with the file open;
    - a refusal without the file read back unchanged, or not followed by the removal with nothing open;
    - a refusal without the driver's own line `rdcumsnp: eject slot N refused at <letter>: status c0000022` for the stick's letter (any device's refusal ends the Tree with exit 4);
    - a removal without, on that slot and in one attempt after the refusal, the driver's `lock <letter>: tries T status 0` (T 1 to 20), `dismount <letter>: status 0`, `cache flush SRB status 1` (the device's cache written while the volume is locked, before the query answers) and `remove SRB status 1` (row "driver locked and dismounted the stick's volume"); a failed cache flush, an unlock or a refusal ends the attempt;
    - a removal attempt whose volume open is missing, failed, or refused for writing with no read-only open of the same partition after it, or with another open, a close or an unlock before its request 3;
    - on the write-protected stick, a write that the system did not refuse as write-protected, a stick put back writable, or two sticks in the list;
    - a list after the removal that still names the stick;
    - replug rows without the host's record of this stick and the exact nonce, or with more than one stick in the list after it.

## 4. Readings

Emulator readings, QEMU (TCG), OHCI, one 40 MB FAT16 stick, through the guest queue on its two boxes. Package:
- `WDMHOST.SYS` `f5ebe42be0a83415af8382ca79c4463295a4c3ba81bd89c52cbcfeee9a2c08a6`, `HOSTCTL.EXE` `d190b5cd4ef03a2633f9a84fbfc8cc1fa2b82bc0782ce3a0f0a5aceae910d4d3`, `WINWDM.386` `6a5754470a866e3b9711c82b32ac5b918a0efe6ddf6144d76703c6d3655509f1` (rdc-winwdm 1.2);
- `rdcuehci.sys` `6e97919da0ec9a34683d5dc3d544facb0755ef37e8e1c038b9f7b3df0b87fd39`, `rdcuehcw.inf` `bbcc6f19c6ded0d59edd9d721e947fefd950ccccf96400fd913900ec4179a3eb` (the rig adds the OUT packet budget to the INF it puts on the floppy on NT 3.51, 3.5 and 3.1: that floppy INF `861f428ec86932f1317c11cef7f7cee8b14d64cd65a2bf6dac278064f84b5875`; on NT 4.0 the package INF as it is, the budget imported from a `.reg`);
- `rdcumsc.sys` `6863b21f2ed5b3ae60dbe47b44617c4a1052477c554aac8465c767f9b932becb` (rdc-usb-function-drivers record 0097), `rdcumscw.inf` `c1b7657ad93fd4fe0788d16fefe33bc1fadcd921d8a501eca68eb3aa7883450d`;
- `RDCUTR32.EXE` `36f35fd3a365fd117606b88a0a05da9c1681637e0cec1b63b95bb141e173fefa`, `RDCUTR31.EXE` `434a118d17f50ab4a99d54e6bca081b123b0b19fb1363fff0f61f9ef8fc1ae7e`;
- guest runner `RDCUTRUN.EXE` `b801f8c97139ed03020139c9bd5db00b0524bcadf36ac223e0637cd4d1cc85ba`.

Rig files at the read: `oldtree.c` `1b14168d918bded6399c25ac96288fc20746791b6bc03ce274e6fd0f079853c9`, `oldtree.py` `fb814d347aa15438841a29268c8200e49414799cfc2536954132d9e768c9831b`, `run_oldtree.py` `c70d005a1b3fd7162f307e5c474f4044e52d324a5b8c2a3e618f1a7cc271f27b`, `run_oldinf.py` `b187addfc6196200406a1a5bae881ee3e9a9d25371baf740b249d894f849d21e`.

| Job | System | Exit | Rows (PASS / NOT READ / FAIL) |
|---|---|---|---|
| `nteject-nt40-ohci-e8` | NT 4.0 | 0 | 48 / 3 / 0 |
| `nteject-nt351-ohci-e10` | NT 3.51 | 0 | 51 / 3 / 0 |
| `nteject-nt35-ohci-e8` | NT 3.5 (`RDCUTR31.EXE`) | 0 | 48 / 3 / 0 |
| `nteject-nt31-ohci-e8` | NT 3.1 (`RDCUTR31.EXE`) | 0 | 48 / 3 / 0 |

| Row | NT 4.0 | NT 3.51 | NT 3.5 | NT 3.1 |
|---|---|---|---|---|
| The stick offered by `/devices` and the report ("can be stopped here") | read | read | read | read |
| `/eject` while a file is open: refused (exit 4, "veto 6"), the file read back unchanged, the stick still offered | read | read | read | read |
| `/eject` with nothing open: removed, the letter gone, the list and report after it | read | read | read | read |
| The stick plugged in again and read (the host's nonce from `REPLUG.TAG`, the list offering it again) | read | read | read | read |

The driver's lines are the same on all four systems:
- the refusal: the volume opened, the lock refused 20 times (`c0000022`), refused at the stick's letter, the handle closed;
- the removal: the lock taken at the first try, dismount 0, internal request 3 sent, the handle closed, the node removed.

The stick's letter is `E:` on NT 4.0 and 3.51, `D:` on NT 3.5 and 3.1.

With record 0097's changes of its sections 3.1 and 3.2 (rdc-usb-function-drivers: the disk node kept at its removal while its unit is still there, requests to a node let go of answered by the side, a failed volume open other than "nothing mounted" refused, the node's device type `FILE_DEVICE_MASS_STORAGE`, the stop and power answers of a raw device), one reading on NT 4.0 with that driver, the Tree of section 2 with the access-denied answer, and the judges of section 3 that hold the driver's own lines:
- `rdcumsc.sys` `e34be6847e0e68dcea805fa08f81699ee31b00ca05b4477532b8624cf97005cc`, `RDCUTR32.EXE` `babab21468972ee81d200313597a17d2f16b75adc5d5641f2b8cdc50c183a86e`, `RDCUTR31.EXE` `1e958cf7eeb0c3997b0a9d25b12842bc32ae82f6567f1f957886a7d85c7615ff`; the rest of the package and the runner as above.
- `nteject-nt40-ohci-e9`: exit 0, 49 / 3 / 0, judged by `oldtree.py` `83c3365d68019009933cc460ad31f5da285e07199281fda95e744cf62feaf66b`. The driver's lines read again with that change's `oldtree.py` `8f28193f45232f090c20629eb3741b2db1473a2f45c9cb46fb6323e2679c5046` (one removal attempt after the refusal): pass. That driver logs no cache flush in the query, so the later judge (section 3) does not pass its removal row; the readings after it are below.
- The driver's lines are those above, and one more: the disk node, still present at its removal (the unit leaves after it), is kept and is let go of at the front end's removal (`close 0 volume(s)`).


With record 0097's cache flush, every partition of the unit's disk, and the passed-over statuses: `rdcumsc.sys` `c1edbce58c110cf47681be7a154a9c7dc35709cc5cf49b85b3addfde0b30c83b`, `RDCUTR32.EXE` `babab21468972ee81d200313597a17d2f16b75adc5d5641f2b8cdc50c183a86e`, `RDCUTR31.EXE` `1e958cf7eeb0c3997b0a9d25b12842bc32ae82f6567f1f957886a7d85c7615ff`, guest runner `RDCUTRUN.EXE` `0f8bbc58a180223698acf82cafe48bd3cf377fc4b6ecd105411f9425bdccb88d`; the rest of the package as above. Rig files at the read: `oldtree.py` `fc4f810fdcc27b30fe0dd2154a03c65e9b316df614432bbcf25086c4062c7aff`, `run_oldtree.py` `ceaec17d154d9615dd188f6215a4cbeccca476272175fc270b220588a8c7eb30`, `run_oldinf.py` `b187addfc6196200406a1a5bae881ee3e9a9d25371baf740b249d894f849d21e`, `oldtree.c` `b9d0886f12e050b039a8d89e465c28488f4d32d532a21fa26bc5ff0253ddcb92`. Each run's saved result judged again with that `oldtree.py` (`rejudge`):

| Job | System | Exit | Rows (PASS / NOT READ / FAIL) |
|---|---|---|---|
| `nteject-nt40-ohci-e11` | NT 4.0 | 0 | 43 / 3 / 0 |
| `nteject-nt31-ohci-e10` | NT 3.1 (`RDCUTR31.EXE`) | 0 | 43 / 3 / 0 |
| `nteject-nt40-ohci-ro2` | NT 4.0, stick write-protected (`--readonly`) | 0 | 44 / 3 / 0 |

The counts are the judge's (`oldtree.py`) own rows alone: `rejudge` reads only those. Each run's own result also has the runner's INF and host rows and gives 49 / 3 / 0 for `e11` and `e10` and 50 / 3 / 0 for `ro2`, so they are comparable with the rows above only in that form. The removal row holds the driver's cache flush line and one attempt from the volume's open.

On the write-protected stick (`nteject-nt40-ohci-ro2`): NT 4.0's FAT grants the write-access open of the volume although the stick is write-protected. The runner's write is refused (error 19), the lock, the dismount, the cache flush and the removal pass, and the stick comes back write-protected at the replug. The driver's read-only retry (open for reading after a failed open for writing) is not reached on NT 4.0 FAT and is tested by the host test only (record 0097, section 3.2). The judge accepts either a write open or a read-only open. An earlier run on an intermediate driver (`nteject-nt40-ohci-ro1`) failed only the earlier judge's row that required the read-only open.

With record 0097's current build of the driver (the write-protected answer to SYNCHRONIZE CACHE taken only for 27h/00h to 02h on a unit with no WRITE-class command succeeded since the driver's own flush last succeeded; a class disk whose identity cannot be read refuses the removal; the numbered single entry of unpartitioned media): `rdcumsc.sys` `b6ac348642faef0c023a2a1cfe07523fb7f689375cb515392b807c0e4ea245e6`; the rest of the package and the rig files as for `c1edbce5` above, the final `oldtree.py` used at run time. Counts are each run's own result (the judge's own rows alone: 43 / 3 / 0 for each):

| Job | System | Exit | Rows (PASS / NOT READ / FAIL) |
|---|---|---|---|
| `nteject-nt40-ohci-e12` | NT 4.0 | 0 | 49 / 3 / 0 |
| `nteject-nt31-ohci-e11-r2` | NT 3.1 (`RDCUTR31.EXE`) | 0 | 49 / 3 / 0 |

The refusal and the removal read as with `c1edbce5`; NT 3.1 probes its unnumbered extents again. The changed refusals (an unreadable disk identity, a write-protected answer after a write) cannot be made in the rig and are read by rdc-usb-function-drivers' host tests (record 0097, section 4). `nteject-nt31-ohci-e11` ended before the guest started (the rig was given the system name `nt31` instead of `nt31-report`, so no base image was found); `-r2` is its rerun.

Not read for any system: the tray icon's removal menu (the rig cannot click it).

Found and fixed in the Tree on the way: the removal request code (section 3). Every removal failed before the host was asked (the first two runs of each system).

Rig faults on the way (not product defects):
- The NT 3.51 runs that timed out (`nteject-nt351-ohci-e2`, `-e3`, `-e5`): the runner waited on a system box for the unformatted volume.
- The OHCI controller stopping at the first write to the stick on NT 3.1, 3.5 and 3.51 (`nteject-nt351-ohci-e7`, `-e9`, `nteject-nt35-ohci-e5`, `-e7`, `nteject-nt31-ohci-e5`, `-e7`): `rdcuehci: usbnt: ohci: unrecoverable error; controller failed`. It was taken at first for a product defect. It is QEMU's guard on the endpoint-descriptor loop for OUT transfers of more than 33 packets, which the test setting `RdcUsbOhciOutPackets` = 32 avoids (rdc-usb-core record 0009). The rig set it only on NT 4.0 (a `.reg` import, which NT 3.x's REGEDIT cannot do); it now writes it into the floppy's INF on NT 3.x too. The readings above are with that setting.

xHCI98 (read only):
- On Windows 98 the configuration manager asks IOS, which refuses a removal while a file is open; there is no NT 3.1 to 4.0 path to compare with.
- Its tree tool and benchmark turn the system's error boxes off around drive probes (`SetErrorMode(SEM_FAILCRITICALERRORS)`), as the rig now does.
