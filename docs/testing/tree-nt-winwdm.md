# The USB Tree on NT 3.1, 3.5, 3.51 and 4.0 on rdc-winwdm 1.2

Task 19.3-R and the Tree part of task 25.7-R, design record 0065 (and record 0232, question 2150 for NT 3.1 and 3.5). Emulator readings, one start each; no real machine was read. The Tree is the `RDCUTR32.EXE` (NT 3.51 and 4.0) or the early-NT `RDCUTR31.EXE` (NT 3.1 and 3.5) built by lane win14-nt for the 0.1.3.0 Tree sources, with `rdcuehci.sys` and its INF installed by `HOSTCTL /inf` beside rdc-winwdm 1.2's `WDMHOST.SYS` and `HOSTCTL.EXE` from the release zip. The 0.1.4.0 noboot package was not yet available: the final readings on it are listed under "Still to read".

The rig is `tests/guests/winwdm-usbd/run_oldtree.py` with `oldtree.py` (checks), `oldtree.c` (guest runner) and `README.md`. Every run is a single start on one overlay (QEMU TCG, Pentium, 64 MB). Verdicts are the rig's: PASS, FAIL or NOT READ (the evidence is not in the reading).

## What the earlier failed runs were

The first set (jobs `win14nt-tree-nt31-report-r1`, `-nt31-report-ohci-r2`, `-nt35-report-r1`, `-nt35-report-ohci-r2`, `-nt351-r1`, `-nt351-r2`, `-nt40-r1`, `-nt40-r2`, by lane win14-nt) all exited 1. Each failing check was read against the raw evidence (floppy files, `debugcon.log`, screens):

| Check that failed | Cause | Kind |
|---|---|---|
| `ehci host started`, `uhci host started` and the root hub rows NOT READ on NT 3.51 and 4.0 (ICH9 leg); `START.TXT` cut at 2003 bytes, `TREE.TXT` and `LOG.TXT` 0 bytes | the 1.44 MB medium held the host, the driver and the 768 KB Tree, so the host's answers had no room; the runner moved the Tree off the medium only after them | rig fault, fixed: `RUN.CMD` moves the Tree to the overlay first |
| `ehci service and root hub`, `uhci1..3 service and root hub` FAIL | the check counted a controller's id in other controllers' driver-log text and in the PCI diagnostics; the report itself lists all four controllers, each with `rdcuehci`, a root hub and its ports | rig fault, fixed: the check reads only a controller's own id lines |
| `old NT window refusal` FAIL, `gui1 process ended` FAIL on NT 3.1 and 3.5 | the check expected the refusal of record 0065; the maintainers decided (record 0232, question 2150) that the window works there, and the screens show the window on both systems | rig fault (stale expectation), fixed |
| `settings list` FAIL "0 settings" on NT 3.51 and 4.0 | record 0065 section 4: NT before 5.0 has no driver keys, so no controller Settings row is offered | rig expectation fixed; the limit is rdc-winwdm 1.2's with this project's use of it |
| `NT driver key limitation stated` FAIL | the report says `Driver key:    (not reported)` for a device whose node the host never started; the sentence of record 0065 appears only for a node the Tree found | rig expectation widened to either wording |
| `stick listed with removal reason` FAIL (NT 4.0, NT 3.51) | see "A device no hosted driver started" below | NOT READ, not a pass |
| NT 3.5: a Service Control Manager box "At least one service or driver failed during system startup" over the window | present at the logon screen (`02-logon.png`), before the rig starts anything of this project; the base has no network adapter | rig/base noise, not a Tree fault |

## A device no hosted driver started (inherited from rdc-winwdm 1.2's host, and the rig)

In every run the stick and the keyboard have no function driver this rig installs. The host logs `node 9 USB\VID_0627&PID_0001: no hosted driver`, so the child PDO never gets `START_DEVICE`. `rdcuehci`'s door (`src/wdm/ehci/rdcu_ehci_door.c`, `DR_CONN_KEY`) answers a connection's driver key only for a started PDO (`PnpStarted`), so the Tree's `GET_NODE_CONNECTION_DRIVERKEY_NAME` fails, the port's devnode is not found (`p->Dn` is -1), the device shows `Driver key: (not reported)` in the report and `/devices` says "No device to stop." That is what the saved runs show. Whether a device with no driver should be listed with its reason ("no disk on it", record 0065 section 5) by another match (the Tree's port serial number equals the node's instance id in `HOSTCTL tree`) is a design question put to main; it is not changed here. The safe-removal reading therefore needs a hosted disk class driver on the stick: it is read with the 0.1.4.0 package.

## Readings

The reading of the first set above and of the runs `-r4` to `-r7` is superseded by the runs below, made on the fixed rig: the guest runner counts and checks its own writes and ends with `DONE <n>`, `RUN.CMD` deletes the floppy's Tree only after a byte-compared copy on the overlay, the NT 3.1 and 3.5 legs use `RDCUTR31.EXE`, captions are read as UTF-16 and only the Tree's own top-level title `RDC USB Tree <version>` is window evidence, a missing stick fails unless the host's own tree shows the stick's node with no driver, and the report must show each root hub with its subtree and one readable row per root port.

Package (all runs): `WDMHOST.SYS` `f5ebe42be0a83415af8382ca79c4463295a4c3ba81bd89c52cbcfeee9a2c08a6`, `HOSTCTL.EXE` `d190b5cd4ef03a2633f9a84fbfc8cc1fa2b82bc0782ce3a0f0a5aceae910d4d3`, `rdcuehci.sys` `eb7d701b968ef8e65852e2f48e7e7db8773c88b1e538d97e8f21c0c0bc8dcac9`, `rdcuehcw.inf` `6bce86e665f53f878743866c5b8e15f925c4a4332d79dcd13a9ad85f4b7fe003`, `RDCUTR32.EXE` `de9b89865fb3950456c9d6ad2b77dd605c2a26effaeb91a13d1cf32a73e7008c`, `RDCUTR31.EXE` `b575a692d35cdb7d54ff25c9225898261a6718ef6af3bcd76dffc7dc51457928`, guest runner `RDCUTRUN.EXE` `f54824095ff523f60cdfd5cdcf99b20a1baf529625097f7cad7634b0f322a707` (built from `oldtree.c` with MSVC 6.0). Rig files at the read: `oldtree.py` `171268223819454896072567caa1a8223132b1067f8f505233eff651539f6a4d`, `run_oldtree.py` `b14c0ca3e55001dbdd8ad5417a1e1ca16eabc22f8e7f3dcd7de66acc891df6dd`, `oldtree.c` `175f937d4eaa5bc42c69f415173581767b12e1bf71979218ebbb26e17eded5cd`. Bases: `nt31` `9e6ae4c1...`, `nt35` `16f20f64...`, `nt351` `ece7cfbd...`, `nt40` `433b8135...` (full values in `ntwdm-winwdm-older.md`).

| Job | System, leg | Exit | Rig verdict | What it shows |
|---|---|---|---|---|
| `win14-nttree-nt40-ich9-r11` | NT 4.0, ICH9 (EHCI and three UHCI) | 0 | NOT READ | no FAIL; every check PASS except the NOT READ rows named below; four controllers each with `rdcuehci`, root hub, subtree and port rows; the window's own title read and its screen retained |
| `win14-nttree-nt40-ohci-r11` | NT 4.0, OHCI | 0 | NOT READ | as above, one controller |
| `win14-nttree-nt351-ich9-r11` | NT 3.51, ICH9 | 0 | NOT READ | as NT 4.0; the window and the `/tray` start (gui2) screens retained |
| `win14-nttree-nt351-ohci-r11` | NT 3.51, OHCI | 0 | NOT READ | as above, one controller |
| `win14-nttree-nt35-report-ohci-r11` | NT 3.5, OHCI, `RDCUTR31.EXE` | 0 | NOT READ | `/report` exit 0 and the report written; the window's own title read (`old NT window not refused` PASS); screen retained |
| `win14-nttree-nt31-report-ohci-r11` | NT 3.1, OHCI, `RDCUTR31.EXE` | 0 | NOT READ | as NT 3.5; the byte-compared copy (`fc /b`) works on NT 3.1 |

On NT 3.51 the `/tray` start (`gui2`) opens the window where no taskbar exists, and the rig reads its versioned main title like the plain start's: `gui2 window contents` is PASS. Once the guest runner has written `DONE.TXT`, every required row that is missing or malformed is a FAIL; only the rows named below stay NOT READ. They are the ones the rig cannot read, not defects: `NT driver settings rows` (no driver keys on NT before 5.0, record 0065 section 4), `stick listed with removal reason` (the host's own tree shows the stick, `USB\VID_46F4&PID_0001`, with no driver, the Tree lists none; the limit described above), and the four rows of record 0065 section 8 (identical devices, driver log, icon removal, driver veto), which need the noboot package's hosted drivers.

## Step d: a hosted disk class driver on the stick (0.1.4.0 candidate package)

The candidate package is `b48209dd-r5` (the 0.1.4.0 build of lane rc14: `nt3-4\rdcuehci.sys` and `rdcuehcw.inf`, `USBDRV\storage\nt3-4\rdcumsc.sys` and `rdcumscw.inf`, `tools\rdcutree\RDCUTR32.EXE` and `RDCUTR31.EXE`), run with rdc-winwdm 1.2's host (`WDMHOST.SYS`, `HOSTCTL.EXE`, `WINWDM.386` as in the first set) because the NT host is not in the package. The rig's disk mode (`run_oldtree.py ... --mode disk`, README "Disk mode") uses two floppies: the Tree and the runner (the Tree's 774 KB and the hosted drivers do not fit one 1.44 MB medium) and then, after a QMP medium change, the host and driver files with `RUN2.CMD`, which installs `rdcuehci` and then `rdcumsc` (`HOSTCTL install rdcumsc a:\rdcumsc.sys /inf a:\rdcumscw.inf`) before the host starts. All runs are single starts on one overlay (QEMU TCG). The machines keep their devices minimal (OHCI with the keyboard and one or two sticks; the ICH9 set only on NT 4.0), so the SYSTEM hive of NT 3.5 and 3.51 stays small (`HIVE-LIMIT.md` of lane win14-nt: the loader trap came at the next start after a run that hosted three devices; each run here is one start, so that next-start limit is not exercised and nothing here says where it lies).

Package (all runs): `WDMHOST.SYS` `f5ebe42be0a83415af8382ca79c4463295a4c3ba81bd89c52cbcfeee9a2c08a6`, `HOSTCTL.EXE` `d190b5cd4ef03a2633f9a84fbfc8cc1fa2b82bc0782ce3a0f0a5aceae910d4d3`, `rdcuehci.sys` `6e97919da0ec9a34683d5dc3d544facb0755ef37e8e1c038b9f7b3df0b87fd39`, `rdcuehcw.inf` `bbcc6f19c6ded0d59edd9d721e947fefd950ccccf96400fd913900ec4179a3eb`, `rdcumsc.sys` `1753bb844b97557bd43dc7885bd36e4b7d6bf553e03e880020bf8089f034fe90`, `rdcumscw.inf` `c1b7657ad93fd4fe0788d16fefe33bc1fadcd921d8a501eca68eb3aa7883450d`, `RDCUTR32.EXE` `9c423537d5064cfb90268fef90a57a8204c89cd55814374b0ac9cc0e833dd90a`, `RDCUTR31.EXE` `7bc5c8ae9538cf28cf79f2e87613464e2d9d02d2fe6b6517fb7a80cd12cdc21a`, guest runner `RDCUTRUN.EXE` `8234117646a626e8d5a823c0e74ebf4f74bd8880510e5a5f437e5046432e167d` (MSVC 6.0 from `oldtree.c` `b8eea140d4a631a2a499d71499b8f2b0cd3b34dd404e9f609b46a81d3b6a23bc`). Rig files at the read: `oldtree.py` `8f9cfee41e1c53b96fad742dc8ceca7b2993a62ea0847ca7ffe51afe96cb6bd3`, `run_oldtree.py` `ef2c023cb87c83fae30eebd5cbcf5e740f425fae7e573c7d4a4ac8dbf857f0c6`, `run_oldinf.py` `a840a6302655a1fa6130c7eae8245e7ef1dfd0bace60a4bc9d8ea77d763aae9d`. Bases: `nt31` `9e6ae4c1...`, `nt35` `16f20f64...`, `nt351` `ece7cfba...`, `nt40` `433b8135...`.

| Job | System, leg | Exit | Rows (PASS / NOT READ / FAIL) |
|---|---|---|---|
| `win14-nttree-nt40-ohci-d6` | NT 4.0, OHCI, two identical sticks | 0 | 37 / 4 / 0 |
| `win14-nttree-nt40-ich9-d6` | NT 4.0, ICH9 (EHCI and three UHCI), one stick | 0 | 49 / 5 / 0 |
| `win14-nttree-nt351-ohci-d6` | NT 3.51, OHCI, two identical sticks | 0 | 40 / 4 / 0 |
| `win14-nttree-nt35-ohci-d6` | NT 3.5, OHCI, `RDCUTR31.EXE` | 0 | 36 / 5 / 0 |
| `win14-nttree-nt31-ohci-d6` | NT 3.1, OHCI, `RDCUTR31.EXE` | 0 | 36 / 5 / 0 |

What is now read, on every system above:

- The hosted disk class driver: `HOSTCTL install rdcumsc` installs it (`INF settings ... Function 1 for 4`), the host's tree shows the stick's node `started rdcumsc` (before: `no-driver`), and the debug console shows `rdcumsnp: SCSI port 2 created`, the disk rescan, `Harddisk1 Partition0` and `DOS letter E: assigned` (the disk exists to Windows).
- The driver key now matches. The Tree's report gives the stick `Driver key: USB#VID_46F4&PID_0001#<serial>` and `Driver: rdcumsc` (it said `(not reported)` with no hosted driver), so the instance-id match of the first set's open question works for every hosted node. The keyboard, which no hosted driver serves, still reads `(not reported)`; that is the known limit, not a defect.
- Two identical sticks (NT 4.0 and NT 3.51 OHCI legs): the host's tree has two `USB\VID_46F4&PID_0001` nodes with instance ids `...-2` and `...-3`; the Tree's report lists them apart, each with its own `Instance ID: USB\VID_46F4&PID_0001\WDMHOST&<n>` and driver key. `identical devices listed apart` is PASS for the report; the removal list of `/devices` (the other half of record 0065 section 8) is not read, because nothing is offered there (below).
- The driver log: each controller's `Driver log (rdcuehci)` node in the report holds the driver's own lines (the first controller's node) or says the log is shared (the others, on the ICH9 leg). `driver log` is PASS on all five runs.
- The runner's second report, the handle readings (`HANDLES.TXT`: `PhysicalDrive1` and `PhysicalDrive2` do not exist on NT, error 2; the volume `E:` opened on NT 4.0 and NT 3.51, with `F:` on the two-stick legs, and not on NT 3.1 and 3.5, error 2), the windows of `gui1` (and `gui2` on NT 3.51), the exit log and `DONE`/`RUNOK` as before.

What stays NOT READ, with the reason read in the evidence:

- `stick removal`, `/eject`, `driver veto`, `icon removal`: **the Tree does not offer the stick for removal, and says so**: `Safely Remove: not offered - no disk on it` in the report, "No device to stop." from `/devices`. The reason is the rule of record 0065 section 5 (`tr_usb_rule`: a USB device is offered only where a node of its set is of class `DiskDrive` or `Volume`, here read from the host's list). `rdcumsc` is hosted, but the disk it makes is made by the system's own storage stack (`rdcumsnp`: SCSI port, `Harddisk1`, `E:`); that disk is not a node of the host's list, so the Tree sees a device of class `USB` with a function driver and no disk below it. The runner therefore runs none of the refusal and removal steps; the rows say so and nothing is ticked. The `NT stick without hosted disk` reading of the first set (the reason text) now reads with a hosted driver.
- `NT driver settings rows`: unchanged, record 0065 section 4 (no driver keys on NT before 5.0 for Settings).

xHCI98 (read only): its tools take a device's driver key and its disks from Windows 98's own devnodes; there the disk below a USB device is a real devnode the configuration manager lists, so the Tree's rule offers it; xHCI98 has no hosted function driver whose disk lives outside the walk, so it has no counterpart of this gap.

Decision for the maintainers (instance-id matching and removal): the matching by driver key (the first set's open question) needs no change: with a hosted driver the stick's key matches, two identical devices stay apart, and a device with no hosted driver keeps its stated limit. The removal gap is a code change if closed; options are in the lane's report.

## Step e: the removal with `rdcumsc`'s disk node (record 0246)

`rdcumsc.sys` now gives each disk unit a raw node `RDCUMS\NtDisk` below the stick (rdc-usb-function-drivers record 0097). The Tree counts that node as the stick's disk, so it now offers the stick for removal on NT (record 0246). The rig is step d's disk mode with these changes, listed in record 0246, section 3:
- a 40 MB FAT16 stick;
- the refusal read with a file written and held open on the stick;
- the removal with nothing open;
- a replug by the harness;
- the OHCI OUT packet budget on NT 3.x as on NT 4.0.

The package and every hash are in record 0246, section 4.

| Job | System | Exit | Rows (PASS / NOT READ / FAIL) |
|---|---|---|---|
| `nteject-nt40-ohci-e8` | NT 4.0, OHCI | 0 | 48 / 3 / 0 |
| `nteject-nt351-ohci-e10` | NT 3.51, OHCI | 0 | 51 / 3 / 0 |
| `nteject-nt35-ohci-e8` | NT 3.5, OHCI, `RDCUTR31.EXE` | 0 | 48 / 3 / 0 |
| `nteject-nt31-ohci-e8` | NT 3.1, OHCI, `RDCUTR31.EXE` | 0 | 48 / 3 / 0 |
| `nteject-nt40-ohci-e9` | NT 4.0, OHCI, `rdcumsc.sys` `e34be684...` | 0 | 49 / 3 / 0 |


An earlier build of the driver (`rdcumsc.sys` `c1edbce5...`, record 0246, section 4) with the cache flush, every partition of the disk, and the write-protected leg (`--readonly`):

| Job | System | Exit | Rows (PASS / NOT READ / FAIL) |
|---|---|---|---|
| `nteject-nt40-ohci-e11` | NT 4.0, OHCI | 0 | 43 / 3 / 0 |
| `nteject-nt31-ohci-e10` | NT 3.1, OHCI, `RDCUTR31.EXE` | 0 | 43 / 3 / 0 |
| `nteject-nt40-ohci-ro2` | NT 4.0, OHCI, stick write-protected | 0 | 44 / 3 / 0 |

These counts are the judge's (`oldtree.py`) own rows alone, the saved results read again with the final judge; each run's own result, which also has the runner's INF and host rows, gives 49 / 3 / 0 for `e11` and `e10` and 50 / 3 / 0 for `ro2`. The removal now also holds the driver's cache flush line. On the write-protected stick NT 4.0's FAT grants the write-access open of the volume (the write itself is refused, error 19), so the driver's read-only retry is not reached there and is read by the host test only.

With the current build of the driver (`rdcumsc.sys` `b6ac3486...`, record 0246, section 4: the write-protected flush rule narrowed, a disk whose identity cannot be read refuses, the numbered single entry of unpartitioned media), the final judge at run time; counts are each run's own result (the judge's own rows alone: 43 / 3 / 0 for each):

| Job | System | Exit | Rows (PASS / NOT READ / FAIL) |
|---|---|---|---|
| `nteject-nt40-ohci-e12` | NT 4.0, OHCI | 0 | 49 / 3 / 0 |
| `nteject-nt31-ohci-e11-r2` | NT 3.1, OHCI, `RDCUTR31.EXE` | 0 | 49 / 3 / 0 |

Read on all four systems:
- **The offer.** `/devices` and the report offer the stick ("can be stopped here (Action > Safely Remove)").
- **The refusal.** With a file open on the stick (`E:` on NT 4.0 and 3.51, `D:` on NT 3.5 and 3.1), `/eject` is refused: exit 4, "Windows refused: veto 6 did not allow it."
  - The driver's lock is refused 20 times (`c0000022`).
  - The file reads back unchanged, and the stick is offered again.
- **The removal.** With nothing open, `/eject` removes the stick: "Windows has stopped ...".
  - The lock is taken at the first try, the dismount returns 0 and internal request 3 is sent. With `e34be684...` and later the node, still present at its removal, is kept and is let go of at the front end's removal (one more `close 0 volume(s)`).
  - The letter is gone, and the list after it no longer names the stick.
- **The replug.** The harness takes the stick out and puts it back. It gets a letter again, the runner reads the host's nonce from `REPLUG.TAG` there, and the list offers the stick again.

The three NOT READ rows are as in step d (driver settings, identical devices on a one-stick run, icon removal).

Found and fixed in the Tree on the way: `WCM_WH_IOCTL_REMOVE` was `0x00222414`; the host expects `0x0022A414`. Every removal failed before the host was asked.

Rig faults on the way (not product defects):
- The NT 3.51 runs that timed out: the runner waited on a system box for the unformatted stick. The box is now off (`SetErrorMode`).
- The OHCI controller stopped at the first write to the stick on NT 3.1, 3.5 and 3.51 (`ohci: unrecoverable error; controller failed`; jobs `nteject-nt351-ohci-e7`, `-e9`, `nteject-nt35-ohci-e5`, `-e7`, `nteject-nt31-ohci-e5`, `-e7`).
  - Cause: QEMU's guard on the endpoint-descriptor loop for OUT transfers of more than 33 packets. The rig had set the test setting `RdcUsbOhciOutPackets` = 32 (rdc-usb-core record 0009) on NT 4.0 alone.
  - It now sets it on NT 3.x too, and the readings above are with it.

## Still to read (stays open: 19.3-R and the Tree part of 25.7-R are not ticked)

- Icon removal (the tray menu): the rig cannot click it. The stick's removal entry, `/eject`, the refusal and the replug are read in step e.
- The package installed by its Setup rather than by `HOSTCTL /inf` (the host is not in the package for NT 3.1 to 4.0).
- xHCI98 (read only): its tools take a device's driver key from Windows 98's own devnodes (`out/p38-tools/build/xhcisnap`), where every enumerated device has a registry key; it has no hosted, driverless node, so it has no counterpart of the case above and nothing to borrow.
