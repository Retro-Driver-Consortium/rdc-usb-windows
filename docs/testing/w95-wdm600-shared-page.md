# Windows 95 under rdc-winwdm's WDM 6.00 option: the shared data page (issue 0088)

Issue [0088](../issues/0088-w95-wdm600-shared-page-fault.md); design record [0025](../design/0025-platform-by-fact.md), section 5, amendment. Every reading here is an emulator reading (QEMU), each single. The first readings are of the fix's first commit; the readings of the branch's head, which cover hosted NT 3.1 to 4.0, Windows 95 first release and OSR2, and `rdcucm.sys` (98 SE and ME have a section of their own), follow them.

## The images

Built from commit `5bb3bb725`, the fix's first commit, with `scripts/build-wdm.ps1` (x86 and amd64, both flavours, 0 compiler or linker warnings for xHCI and the connection manager):

| Image | SHA-256 |
|---|---|
| `rdcuxhci.sys` x86 qemu | `efdcf5af9762f5c95e2ea0673ea578c18f3747850f45931a70e3a114a62c8d94` |
| `rdcuxhci.sys` x86 release | `cd8006cb405f4b5fadef940afef2e48bb34a5f19e5001b406dfa17e1896caec8` |
| `rdcucm.sys` x86 release | `74b681a77658b35b0ae4a00b6243a7b34748eb8e32a5704f379d8f263272b87f` |
| `rdcucm.sys` x86 qemu | `a32fb8a81697a3e249d7eb8648bc185ab0efdf77d901844d255f560ba1e77c16` |
| `rdcuxhci.sys` amd64 release | `b05ecbafc57927dbf70e100150be7285feaef701f0b09732330c4f1a1c70a022` |
| `rdcucm.sys` amd64 release | `0df267e7a32fa62910e162d2c7c861bc57a3d3473313b825f432d0d1c0923ee2` |

The control is the earlier `rdcuxhci.sys` x86 qemu image the Native Wi-Fi rig carries, `73f0191af20d51806b17b4fe0a01b17c293e65fc8d1f67a29dd727f900665ae4`.

## What the images refer to

The x86 images were searched for 32-bit words from 0xFFDF0000 to 0xFFDF0FFF, the kernel's shared data page. The control `rdcuxhci.sys` has two pairs of 0xFFDF026C and 0xFFDF0270 (`NtMajorVersion`, `NtMinorVersion`): the pool type and the qemu flavour's `plat.page` note. Each new `rdcuxhci.sys` and `rdcucm.sys` has one pair, each word the operand of a `push` (opcode 0x68): the two addresses handed to `RdcuCoexPageVersion`, which reads them only on the NT kernel. Every other match is the displacement of a `call` (0xE8) or an unrelated constant. The import check passes: `KeQueryInterruptTime` is a function import of `rdcuxhci.sys` and `KeTickCount` a data import of `rdcucm.sys`, so neither reads the page on x86.

## Windows 95 OSR2 (rdc-winwdm v1.3 work build)

The Native Wi-Fi rig's Windows 95 leg (`leg-w95.ps1 -System w95osr2 -Wifi preflight -Overlay cng`), copied unchanged but for its owner folder, with the branch's qemu `rdcuxhci.sys` in its drop-in folder; `WINWDM.386` `5eb1d4b3aec70229ae320a8800519bed8a04402251599b987afa1d8a4506d762`. The rig writes `[WINWDM] WdmApproximate=` into `SYSTEM.INI`, lays the KMDF pair, restarts, and plugs QEMU's `usb-mt7612u` on `qemu-xhci` once the controller has started; the judge reads the debug console (port 0xE9).

| Run | Image | `WdmApproximate` | What was seen |
|---|---|---|---|
| `cmshared-w95osr2-a2-ctl1` | control | 2 (WDM 6.00) | `WINWDM: KeBugCheckEx 0000001E C0000005 C544B028 00000000 FFDF026C` at the start that loads `rdcuxhci.sys`; the guest stopped (rig exit 3) |
| `cmshared-w95osr2-a2-q2` | branch | 2 (WDM 6.00) | 9 of 9 checks: the xHCI controller started (`START_DEVICE 00000000`), the device configured and its firmware upload carried (`endpoints opened=00000008`), `netr28u.sys` bound, no bug check or fatal exception (exit 0) |
| `cmshared-w95osr2-a1-q2` | branch | 1 (WDM 1.20) | the same 9 of 9 (exit 0) |

## Windows XP and Windows 98 SE

| Run | Rig | What was seen |
|---|---|---|
| `cmshared-smoke-xp-r1` | `tests/guests/rdcu-nt/run_rdcu.py --guest xp`, the branch's x86 qemu package (`rdcuxhci.inf` `44c911e23f86eb4b9371f28e1ec15910a64b9fd90eaddf6ac5eaf06d6c0101df`, `rdcuhlpr.sys` `4ab15188b0cd0bd9621e25fca9f8290f296a3295c83ec23f506f70c238e5c99b`) | installed by Have Disk; after a cold start the controller `problem = 0 (started)` on `rdcuxhci`; the USB keyboard typed its token, the mouse and tablet moved the pointer, the stick's two copies read back with the medium's SHA-256 (`8546960901c9b8a0663482f30c9cb25ec9c2a26557de93751cd442cf9e8fa3ec`); the restart at 480 Mbit/s, the uninstall, the clean-up and their restarts finished (rig exit 0) |
| `cmshared-smoke-r98-r1` | `tests/guests/rig98/run_rig98.py one --guest 98se --controller xhci --flavour qemu` | install PASS (`USB 3 Controller (Red Hat QEMU xHCI) (RDC)`), driver file PASS, started PASS (problem 0), keyboard PASS (`K123456`). The stick has its `Enum\USB\VID_46F4&PID_0001` instance, but the row `stick-enum` fails: it looks for a device line the driver's log no longer writes (`device N: 46f4:0001 ... speed`; the log has `hcd: device enumerated at location=`), so the rig exits 2. 98 SE has no storage class driver of its own, so the stick's write is not required there |

## The later readings: the branch's head, `9629f45e6`

The first readings above did not run hosted NT 3.1 to 4.0 under the 6.00 option, Windows 95 first release, or `rdcucm.sys` on any system under it, and none of them was of the branch's later code (the boot-start guard by the host's registry path, the NT 3.1 to 4.0 fact). The boots below were run on the 0.1.6.0 head, `9629f45e6`, with rdc-usb-core at the commit `src/wdm/core.commit` names (`d3d0edf6`). Every reading is an emulator reading (QEMU), each single. They show systems booting and drivers starting under the option; no log line says which of the two guards (`CurrentVersion` or the host's registry path) told an NT system apart, so those rules stay held by the host suites alone (`test_coex`). 98 SE and ME under the option have their own section below. The images were built in a clean worktree with `scripts/build-wdm.ps1` (`-Target All`, 0 compiler or linker warnings), `scripts/build-tree.ps1`, `scripts/build-vxd.ps1` and `scripts/build-installer.ps1`:

| Image | SHA-256 |
|---|---|
| `rdcuxhci.sys` x86 qemu | `71492c44551e95064b6c19f852274f37e146f21d746765f0a84d10f8429958a6` |
| `rdcuxhci.sys` x86 release | `30450fcec54d70aa9b9afa066bc2e80b32a307835cabe7ecc73e1d63ff6e8680` |
| `rdcucm.sys` x86 qemu | `ad00b14fcb71b97a412580fa9009b1b6e2b0df8ef1d8ccb02d53f7263e532fab` |
| `rdcucm.sys` x86 release | `de18442782973cb7068046efa5dbe8e86886d3032bb097ce7856c51859b44596` |
| `rdcuxhci.inf` (both flavours) | `1c585ae0f94c98b030e0d699166dbb6d051821c7f92e6974a0f1066bf0fbbf90` |
| `RDCUINST.EXE` x86 (0.1.5.0) | `672a5369fb4802a446838bcaaa4406e50ade347696597e0909c7ec3950b80d58` |
| `RDCUTR32.EXE` | `7ad25ddf7c7b5da9ec31dfb844c40f4f4f6c60cd5acf56e95d8f459a38c78f4a` |

The rdc-winwdm side is an unsigned work build of its v1.3 line at commit `89fda3a2`, taken from a build folder, not from a release: `WDMHOST.SYS` `a11ed028ba8256499d58231367348fdd288bd8f13341ab312d9750bf197d1f8b`, `HOSTCTL.EXE` `caafded71aac77037bb1dca9101579d5252cb12739ed36693fcb78127b1bdd0a`, `WINWDM.386` `277fe4de5c4c58ce731c10ed7912a944566a928c793931b631e74d5f3b00b642`, `WKW600T.SYS` (rdc-winwdm's probe that imports the 6.00 table and prints one line per check) `6f5a3567edbfedd9cbd8535adee68956ea52412e8f6fd88dd6333c7d232e2652`, and the 98-family supplement used in the readings below, `WKW120.VXD` `a98442b41140bf20d28189e8a245b39e0cf9c9e9dfe6d24de90ecb49248ed23f`, `WKW120.SYS` `cfa658fd52c37f35767a3ff6c290804406fab0cd5c2943dfd2e718b58ec5e790`, `WKW1209.SYS` `41b215f058e63708be843391a93e1ee0b4a16a00d8d5d629bf906b0ac6e31f99` and its detector images (the `WKD*.SYS` files).

The rigs are scratch drivers over this repository's rigs, kept with the guest queue's results and not tracked: for NT, `tests/guests/winwdm-usbd/run_wwusbd.py`'s machine and keys (`nt600.py`); for Windows 95, its Windows 95 machine (`w95_600.py`); and for 98 SE and ME, the exit matrix of `tests/guests/matrix9x` with the supplement initially staged as in the earlier family rows of `tests/guests/msi/run.py` (`run9x.py`). The logs of the NT and Windows 95 readings, with each file's SHA-256, are the guest queue's `rel0160-owed-*` jobs of the tables below.

### Hosted NT 3.1 to 4.0: a boot start under the 6.00 option

Two starts of one copy-on-write overlay of the installed disk (each system's own copy of the base, SHA-256 in the table). The machine is `ntvm.py`'s for the system with `qemu-xhci` at 00:05.0, `pci-testdev` at 00:07.0 and a `usb-storage` stick (8 MiB, serial `OWED0001`) on the xHCI's root port 1, the debug console on port 0xE9. Start 1 logs on and runs `A:\RUN`: `HOSTCTL install rdcuxhci` with the INF, `HOSTCTL install` of `rdcucm.sys` (from the B: floppy) for the `pci-testdev`'s id `PCI\VEN_1B36&DEV_0005` (`rdcucm.sys` has no Thunderbolt host to drive in this machine: its `DriverEntry` and its `AddDevice` are what runs), `HOSTCTL wdm120 600` (it answered `WdmApproximate is 6.00. Takes effect at the next start.`) and `HOSTCTL boot` (`WDMHOST starts with the kernel (system start)`), then a shut down. Start 2 is a cold start: the host starts with the system, with the option, and starts both drivers with no `HOSTCTL start`; `HOSTCTL tree` and `HOSTCTL log` are written after 30 seconds.

| System | Job | Machine | Base (SHA-256 of the copy read) | Kernel the host read | Result |
|---|---|---|---|---|---|
| NT 3.1 | `rel0160-owed-nt31-600-a4` | second machine | `9e6ae4c18489eeed93120ff27023f2f5b546136f11d3723bf8d2ba38980ba0f6` | 3.10 | passed (11 of 11 checks) |
| NT 3.50 | `rel0160-owed-nt35-600-a4` | second machine | `16f20f6489a3089873d773cfc28a5bb74414a68503171b6d889fbefd197cb7eb` | 3.50 | passed (11 of 11) |
| NT 3.51 | `rel0160-owed-nt351-600-a4` | third machine | `ece7cfbda07969ab9fedfd5c00811a7350cd85123aba67aef100b7fae38414be` | 3.51 | passed (11 of 11) |
| NT 4.0 | `rel0160-owed-nt40-600-a4` | second machine | `433b8135de12e9e717a23c75768c57a5adb09ab1049972fc24070d7cd7196010` | 4.00 | passed (11 of 11) |

On each, start 2's console shows `host: rdcucm DriverEntry -> 0`, `host: rdcuxhci DriverEntry -> 0`, `host: node 0 rdcuxhci start device -> 0`, `host: node 1 rdcucm start device -> 0`, `rdcuxhci: hcd: device enumerated at location=00000001` (the stick), and no bug check or stop in either start's console; `HOSTCTL tree` lists node 0 `started rdcuxhci PCI\VEN_1B36&DEV_000D...`, its root hub `USB\RDCUXHCI_ROOT_HUB` started by the same image, and `USB\VID_46F4&PID_0001 [OWED0001]` behind it (no class driver: enumeration only, as in `rdcuxhci-mode4-winwdm.md`). The debug console of start 2 (`debugcon-p2.log`) has these SHA-256: NT 3.1 `1f6fadcaaa61bd2c...`, NT 3.50 `a6800d0da814e09e...`, NT 3.51 `529968fb386d76aa...`, NT 4.0 `f2d1944a02d2508e...` (the first 16 hex digits of each SHA-256; the whole file is kept with the job's results).

What this does not show by itself: the host logs no line for the level it answers when the level is the option's own, so the console of these runs does not say `6.00`. The option's effect is read separately, in the same two-start form, with rdc-winwdm's probe `WKW600T.SYS` in place of `rdcucm.sys` on the `pci-testdev` (the probe imports every name of the 6.00 table and fails to load where one is missing):

| System | Job | Machine | Result |
|---|---|---|---|
| NT 3.1 | `rel0160-owed-nt31-probe-a1` | third machine | `host: wkw600t DriverEntry -> 0`, `WKW600T: 65 checks, 0 failed`; `rdcuxhci` started as above; passed (11 of 11) |
| NT 3.50 | `rel0160-owed-nt35-probe-a1` | third machine | the same; passed |
| NT 3.51 | `rel0160-owed-nt351-probe-a1` | third machine | the same; passed |
| NT 4.0 | `rel0160-owed-nt40-probe-a1` | third machine | the same; passed |

The probe's `WKW600T.SYS` and the host are the ones in the hash list above; the debug console of start 2 of each is `c7d4ef367f5f5e06...` (NT 3.1), `9ab13baca5c6d6ca...` (NT 3.50), `26e380967cff21bf...` (NT 3.51) and `49e88b9fa3f0f7de...` (NT 4.0). The 6.00 table was therefore in force at the system start in the probe runs; the earlier four runs, with `rdcucm.sys`, used the same option written the same way and the same host, so the option was in force there by inference, not by a logged level.

### Windows 95 first release and OSR2 under the 6.00 option

The set-up start (an MS-DOS 7.1 boot floppy as A:, a data floppy as B:, `rdcucm.sys` on a third disk, QEMU's `vvfat`) copies `WINWDM.386` to `C:\WINDOWS\WINWDM` and registers it as rdc-winwdm's installer registers it, copies `rdcuxhci.sys` and `rdcucm.sys` to `C:\WINDOWS\SYSTEM32\DRIVERS`, appends `[WINWDM]` and `WdmApproximate=2` to `SYSTEM.INI`, and imports a registry file that gives the controller's devnode, the root hub's devnodes (the instance `0` the Native Wi-Fi rig also lists and `BA93C6D8&0`, the one the console shows started) and the `pci-testdev`'s devnode their hosted drivers (`DevLoader` `*WDMKIT`, `NTMPDriver`): `rdcuxhci.sys` for the first three, `rdcucm.sys` for the `pci-testdev`. On the first release the import is made by the disk's own DOS at the first start from the disk, as the Native Wi-Fi rig does it (the release's `REGEDIT` refuses the boot floppy's DOS); on OSR2 by the set-up start. The second start is a cold start under `-icount shift=2` with `qemu-xhci` (USB 2 ports only, `p3=0`) at 00:05.0, `pci-testdev` at 00:07.0 and a `usb-storage` stick (8 MiB, serial `OWED0001`) on its root port 1; it ends 30 seconds after the last of these has happened on the debug console: the controller's devnode and the `pci-testdev`'s devnode each have an outcome (`START_DEVICE`, `not started` or `AddDevice`'s status) and the controller has enumerated the stick. `rdcucm.sys` has no Thunderbolt host in this machine: its `DriverEntry` (where `CmPoolInit` read the page) and its `AddDevice` are what runs.

| System | Job | Machine | Base (SHA-256 of the pinned image; the retained results do not record the copy's hash) | Result |
|---|---|---|---|---|
| Windows 95 first release (RTM) | `rel0160-owed-w95rtm-600-a8` | second machine | `bde84ebf320c6aa289fda5997825e0f5d661740f63b20419cdae5f04639f6712` | passed (9 of 9 checks) |
| Windows 95 OSR2 | `rel0160-owed-w95osr2-600-a8` | second machine | `61da28e6123dafedb79430a635afa5fd291c366306f51c5e0552beb2aea74d50` | passed (9 of 9) |

On each, the debug console shows `WINWDM: stage 2 started`, `Init_Complete`, `rdcucm.sys: DriverEntry returned 00000000` (then `AddDevice c000000d` for the `pci-testdev`: the connection manager declines a device that is not a Thunderbolt host, and `deferred start failed, CONFIGMG problem reporting unavailable`), `rdcuxhci.sys: DriverEntry returned 00000000`, the controller's `START_DEVICE 00000000`, the root hub's `START_DEVICE 00000000`, `rdcuxhci: hcd: device enumerated at location=00000001` (the stick; no class driver on Windows 95 here, so enumeration only), and no bug check, protection error or fatal exception. `run-debugcon.log` SHA-256: RTM `f6c3f3e3b4ec70a1...`, OSR2 `7514f784a72b5e4d...` (the first 16 hex digits of each SHA-256); `setup-serial.log` of the RTM run (it holds the `SYSTEM.INI` text with `WdmApproximate=2`) `2451828c4a57ed07...`.

The control, on the first release: the same run with the earlier `rdcuxhci.sys` x86 qemu image (SHA-256 `73f0191af20d51806b17b4fe0a01b17c293e65fc8d1f67a29dd727f900665ae4`, the one the first readings use as the control) in place of the head's, everything else as above (job `rel0160-owed-w95rtm-600-ctl-a1`, third machine, its `run-debugcon.log` `80696fe4d914360f...`): `WINWDM: KeBugCheckEx 0000001E C0000005 C5317028 00000000 FFDF026C`, the same stop as the OSR2 control above (bug check 1E, access violation, a read of `FFDF026C`; the instruction address is `C5317028` here and `C544B028` there), at the start that loads the driver; the controller was not started and nothing was enumerated. The rig therefore tells the two images apart on the first release as well, and the head's image is the one that runs under the option there.

Runs of this rig before the passing ones did not complete and are not readings of the stick's enumeration: the first release raised its own "New Hardware Found" dialog for the unregistered devnodes (the registry import has to be made by the disk's DOS on that system), the data floppy could not hold both images, QEMU refused a read-only `vvfat` disk, and, on both systems, runs whose registry file had no root-hub devnode started the controller and loaded both drivers but never enumerated the stick (the first of them also with SuperSpeed ports present).


### Windows 98 SE and ME under the 6.00 option

The scratch exit matrix of `tests/guests/matrix9x` (the `im0` leg, wrapped by `run9x.py`) ran on the second machine (box 2). Each reading is a single emulator reading (QEMU). The 439-file supplement is the one listed above. The package's `rdcuxhci.sys` (x86 release), `rdcuxhci.inf` and `rdcucm.sys` (x86 release) have the SHA-256 in the image table above. The rig's `E0CM.EXE` SHA-256 is `e832b28145234f2f4d9c206a88bb2d9358724a08f6c33129b4f43d61b806256b`.

In the `rel0160-owed-9x-98se-600-a4`/`a5` and `rel0160-owed-9x-me-600-a4`/`a5` runs, the rig registered the VxD and the option but copied none of the supplement (read on the 98 SE `a5` and ME `a4` disks: `C:\WINDOWS\SYSTEM\WKW120` was empty, `MSICOPY.TXT` was 0 bytes; ME `a5`'s disk was not kept, its debug console was empty). These four ran on the third machine. The cause of the failed copy is unknown. 98 SE stopped at every start with `Cannot find a device file ... WKW120.VXD`. ME started, and its `a5` pass was a plain ME run. These were not readings under the option.

The rig now checks all 439 file sizes before registering the VxD and option, and reads back the files and registry at every start. Both `a6` runs passed staging (method `whole`, 439 of 439 sizes matched, `StaticVxD` and `WdmApproximate=2` read back at `b1` and `b2`). Both debug consoles show WKW120 loading and registering the 6.00 power handler. The USB keyboard and the stick write and read-back passed at `b2`, and the product USB Tree report finished.

Both runs then stopped in a Windows fatal exception 0E. The last completed step in each row is the rig's CONFIGMG tree, after the product USB Tree report. Both stops were in `b2`.

| Job | Last completed step and stop | Next command | Result |
|---|---|---|---|
| `rel0160-owed-9x-98se-600-a6` | `tree-devices`, then `0028:C00312EE` at about 1204 s | `E0CM disable` (no `cm-disable` result sent) | failed |
| `rel0160-owed-9x-me-600-a6` | `tree-enabled`, then `0028:C0030BA2` at about 973 s | `E0CM remove` (no `cm-remove` result sent) | failed |

The rig did not recognise either blue screen. Both jobs were cancelled by hand after about an hour of screenshots.

The `WdmApproximate=1` runs used the same rig and payload, with blue-screen detection enabled. The `a1` attempts were void: the detector mistook the 98 SE desktop for a blue screen, and the ME run was cancelled with it. Both `a2` readings failed at the same addresses and steps as the 6.00 runs.

| Job | Last completed step and stop | Result |
|---|---|---|
| `rel0160-owed-9x-98se-120-a2` | `tree-devices`, then `0028:C00312EE` at 1212 s | failed |
| `rel0160-owed-9x-me-120-a2` | `tree-enabled`, then `0028:C0030BA2` at 1065 s | failed |

On ME the disable had returned CR 40 and the enable 0 in both supplement runs before the stop, as in the control.

| Job | `host.log` SHA-256 | Blue screen and SHA-256 |
|---|---|---|
| `rel0160-owed-9x-98se-600-a6` | `ad478fb4d3e2d3bd7fe67c46351c2bcf5969390fc54a9b4998315b044e5e5b8a` | `b2-w045` `0a35229e95c7a4cb9b33fbee44794dd0942a30daefb140dff71ae9e1b3c366a7` |
| `rel0160-owed-9x-me-600-a6` | `155769733be59ee06d9c08d05d97345d03473bd72ae06df51622fd587d0b5423` | `b2-w043` `cf3818bef82f76a745da03adb7cd0da4f53425b8c5b92f8220e36885cdd3e418` |
| `rel0160-owed-9x-98se-120-a2` | `a88796c1f1603afcaa3070dcfd707f25e90d0ffed6860911cc20ab1b4ddb5770` | `bsod-b2.png` `95646b6b02d423b68f6fa288c184685c229e46ae08b17e8ad5e032d2c1f3ab60` |
| `rel0160-owed-9x-me-120-a2` | `63eedfeb10684960f48408e8d822784cbcf83bd12ed03d62d18e458e3f4056d6` | `bsod-b2.png` `3691e4fca2dc467dffb0556d7dfabf49ca57e4de75b1451ec64ed22c1f03e3cc` |

Both addresses also occurred in earlier native UHCI removal readings. The bytes at the 98 SE address in an archived dump from that rig match the stock `VWIN32.VXD` (SHA-256 `9391f418ac45a9ecc3b89384812c0c419ea28da0a1564d0e4f1ebaebf2eaaee7`). The ME address is probably in `VWIN32.VXD`. That placement was not verified. The readings do not establish whether WKW120 or the rig's CONFIGMG disable or remove triggered the faults. Root cause investigation is with rdc-winwdm.

The plain controls used the same rig and blue-screen detector, with no supplement or option. Neither control showed a blue screen.

| Job | CONFIGMG results (exit codes) | Where the run stopped | `host.log` SHA-256 |
|---|---|---|---|
| `rel0160-owed-9x-me-ctl-a1` | `cm-disable` 2 (CR 40), `cm-enable` 0, `cm-remove` 0 at 991 s, `cm-rescan` 0 at 1025 s | stopped by hand during the third start | `1a4f982590c8f7fc9cf164eada659112e0444901e428fe004fde93dd84bfb8d2` |
| `rel0160-owed-9x-98se-ctl-a5` | `cm-disable` 0 at 1213 s, `cm-enable` 0 at 1258 s, `cm-remove` 0 at 1412 s, `cm-rescan` 0 at 1448 s | stopped by hand after the rescan | `ff71376c9363514ccff72218e6106f72a7e0e6edeaffb3312f4cdd28045e5e0e` |

The rest of the matrix after the rescan was not read in these controls. The 98 SE `ctl-a1` and `ctl-a3` attempts stalled at `kbd-enable` on a rig desktop-gate fault without a crash. `ctl-a2` did not start (a wrong launcher path). `ctl-a4` did not start because its port was in use.

The separate Windows 98 SE USB Tree reading, `rel0160-owed-tree-door98-a7` (second machine), exited 0. Controller, root hub, service and stick passed, and install exited 3 as expected. `REP1.TXT` (SHA-256 `8110178aa6f97fd968edf826b677cdd3548721fe86cf9ce42b8f4d8502030624`) shows `Specification: xHCI 1.00` for the controller and `0.1.5.0 running` in the driver version line.

No product claim is made for the WKW120 supplement on 98 SE and ME. The default package without it survived disable, remove and rescan on this rig (ME's disable returned CR 40). The level the supplement answers was not read by a probe on the 98 family.

The [later CONFIGMG emulator comparison](platform-answer.md#raised-wdm-levels-on-the-98-family) used the
level-publishing supplement and reproduced both fault addresses.
The combined kit and the function-drivers join fix with the old
rdc-usb-windows part passed disable, enable, remove and rescan on both
guests. The rdc-usb-windows change in `c6b5ba857` with the old
function drivers faulted as the control did. The function-drivers
join fix carries the cure of these two faults in that rig.

## What these readings do not show

- **`rdcucm.sys` doing its own work under the 6.00 option.** On Windows 95 and on NT 3.1 to 4.0 it was read to the end of `DriverEntry` and `AddDevice` on QEMU's `pci-testdev`; there is no Thunderbolt or USB4 host in these machines, so its start on a real host interface, its filter role and its kept child under the 6.00 answer were not read. On 98 SE and ME `rdcucm.sys` was not read at all under the 6.00 option: the cm rig that reads it there (`tests/guests/cmrig`, legs L3 and L4) needs usb4-emu's q35 guests, and neither those guests nor a Windows 95 q35 guest were available to these readings (nor a way to put `WKW120.VXD` into them).
- **The kernel's page on NT 3.1 to 4.0.** The page is not read there (the code tells those systems by `CurrentVersion`, or by the host's registry path where a boot start cannot read it); the readings show the boot start surviving under the option on all four systems, not what the page held. An earlier diagnostic image, started after logon under the host, read 4.0 on NT 4.0 and 0.0 on NT 3.51 (`platform-stage1.md`); NT 3.1 and 3.5 were not read.
- **The level the NT host answers, read from the host's own log.** The host logs no line for the level when it is the option's own; the level in force is shown by the option's write and `HOSTCTL`'s answer, and by `WKW600T.SYS` loading and passing its 65 checks in the separate probe runs' own boot starts (a probe the 6.00 table alone lets load); `rdcuxhci.sys` itself prints no level.
- **A stick served by a class driver on Windows 95, NT 3.1 to 4.0 and the hosted systems.** The stick is enumerated by the controller; no class driver was staged (as in `rdcuxhci-mode4-winwdm.md`).
- **rdc-winwdm 1.2**, which never answers WDM 6.0: its path is the one read before. **A signed or released rdc-winwdm:** the kit is a work build of its v1.3 line.
- **XP and 98 SE on the exit matrix's older rows** (the table "Windows XP and Windows 98 SE" above) were of the first commit's images and are not repeated for the head here.
