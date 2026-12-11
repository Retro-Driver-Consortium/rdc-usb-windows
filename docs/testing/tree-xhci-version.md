# The USB Tree's xHCI version line on Windows XP and 98 SE (task 12.10-R)

Design record [0256](../design/0256-tree-xhci-version.md), section 5; roadmap task 12.10-R. Every reading here is an emulator reading (QEMU), each single. The line read is the `Specification:` entry of a controller's details, as `RDCUTR32.EXE /report` writes it.

## Answer

- **Windows XP (5.1.2600, `winxp-base.qcow2`):** QEMU's `qemu-xhci`, which reports HCIVERSION 0100h, gives `Specification: xHCI 1.00` in the Tree's report, and the report's counter block carries `HciVersions` 16777472 (0x01000100: the register 0100h, the decoded version 0100h) and `HciVersionPolicy` 2162838 (0x00210096: floor 0096h, version read, no override). One reading, passed.
- **The override, `RdcUsbQemuHciVersion` 0x96, did not produce the design's expected text.** With the value set in the controller's driver key (`rdcudev` listed `RdcUsbQemuHciVersion = dword 150 (0x96)` there), at the default log level and with `RdcUsbLogVerbosity` set to 4 (the Tree's own line then reads `4 - read as 2`), and again with it staged, by the package's INF, in the machine-wide key `HKLM\System\CurrentControlSet\Services\RdcUsb` (no readback of that key was saved), the report said `Specification: xHCI 1.00` with the same counters (override not applied, bit 20 of `HciVersionPolicy` clear), and the debug console of the test build said `HCIVERSION=00000100` for the controller's decoded version. The design expects `xHCI 0.96 (set by RdcUsbQemuHciVersion; the controller reports xHCI 1.00)`. So these runs do not show the Tree's override text; they show that the driver of this build, started with the value set, did not take it (as the source reads: the driver's `hcdReadEventRing` latches it and the core's `xhciEffectiveCapDword0` applies it, `src/wdm/rdcu_hcd_ctl.c` and rdc-usb-core's `src/xhci/xhci_init.c`; that is a reading of the source, not a run; why it was not applied here was not investigated, and no driver code was changed). It is the driver's side of the override, not the Tree's: the Tree printed what the driver recorded.

- **Windows 98 SE (4.10.2222 A):** One reading, passed. Job `rel0160-owed-tree-door98-a7` ran `tests/guests/tree/run_tree.py one --mode door` on the second machine in QEMU with the release build of `rdcuxhci.sys`, `rdcuxhci.inf` and `qemu-xhci` with a keyboard, mouse and stick. The job exited 0 in 1749 s. All checks passed, including the controller, root hub and stick. The guest saw the keyboard and stick and wrote and read `G:\RAND1.BIN` and `G:\RAND2.BIN`. The installer returned 3 (`INST_EXIT_RESTART` in `src/installer/rdcu_inst_core.h`), meaning a restart was needed. Its log (`logs/install.txt`) ends with "Done. Please restart Windows now." and `exit 3`. The rig accepts 0 or 3.

  Line 142 of `files/REP1.TXT` reads `Specification: xHCI 1.00`. The report shows driver version 0.1.5.0 running with the same file installed, status 0x19886ACE (started), problem 0 and logging level 1. The counter block shows `HciVersions` 16777472 (0x01000100, register and decoded version both 0100h) and `HciVersionPolicy` 2162838 (0x00210096, floor 0096h, version read, override clear). The version line was read from the report. The Tree's dialog in `screens/tree-snapshot1-1.png` shows that the snapshot was saved.

  The fetched evidence is in `E:/rdc-usb-scratch/rel0160-owed/fetched/rel0160-owed-tree-door98-a7`. The SHA-256 values in `E:/rdc-usb-scratch/guestq/logs/rel0160-owed-tree-door98-a7.log` matched the fetched files:

  | File | SHA-256 |
  |---|---|
  | `files/REP1.TXT` | `8110178aa6f97fd968edf826b677cdd3548721fe86cf9ce42b8f4d8502030624` |
  | `files/TREE.TXT` | `fd6e18c5f03319494944525e10c902e977ff45a3d48328c920c8b945a6fa636b` |
  | `files/TS1.D0` | `7744c697a36ea67549688605a1faab0437c73f8f2654c3646f2f799a2930ec30` |
  | `files/TS1.P0` | `8937776f080f2f025bd78e21a4e89d60cf7c7c72290436a01aff23798cf9c47e` |
  | `files/TS1.T0` | `75cd39aec7c93c397474718a85871d3b1c1fe373891856c51216cbd7a01f6f02` |
  | `files/OUTDISK.TAG` | `53559e4566652cbce53f3cba52704971c385230da0a2f7c8994ec2551ed5ac61` |

  The earlier `rel0160-owed-tree-door98-a2` through `-a6` attempts gave no reading. The installer exited 1 and the report failed to start in `-a2` through `-a4`, the setup desktop failed to become ready in `-a5`, and the rig withheld keyboard input at the second keyboard check in `-a6`, with no report file fetched.

The plain line was read on XP and 98 SE, each in a single emulator reading. Task 12.10-R stays open for the `RdcUsbQemuHciVersion` 0x96 text. The XP driver did not apply the override, and no rig sets the value on 98 SE. Tree readings on Windows 98 first edition, Me and 95 were not made.

## What was run

- **Images**, built at the 0.1.6.0 head `9629f45e6` with rdc-usb-core at `d3d0edf6`: `RDCUTR32.EXE` `7ad25ddf7c7b5da9ec31dfb844c40f4f4f6c60cd5acf56e95d8f459a38c78f4a` (reports itself as 0.1.5.0: `rdcu_version.h` is still 0.1.5.0 on this head), `rdcuxhci.sys` x86 qemu `71492c44551e95064b6c19f852274f37e146f21d746765f0a84d10f8429958a6`, x86 release `30450fcec54d70aa9b9afa066bc2e80b32a307835cabe7ecc73e1d63ff6e8680`, `rdcuxhci.inf` `1c585ae0f94c98b030e0d699166dbb6d051821c7f92e6974a0f1066bf0fbbf90`, `rdcuhlpr.sys` x86 qemu `dd55dd960be197c177c05d8d705eb556e8eb9f680c799eb62d7515b32d679fbc`.
- **XP rig:** `tests/guests/rdcu-nt/run_rdcu.py --guest xp --tree RDCUTR32.EXE` (the repository's rig; its phase 2 sends the Tree's `/report` as `report-boot`), with the qemu flavour's package: the INF installed by `havedisk` through `RDCUDEV.EXE` (`3ab0f5682a04e5ce240bc89841564baa77473de386c2b08002c8bf781a60bb19`), the log level and the debug view set in the medium's INF (`RdcUsbLogDebugView` 1), QEMU 11.1.0 under WHPX on the second machine, `qemu-xhci` with a keyboard, a mouse, a tablet and a stick. The override runs used a copy of the package whose INF carried one more line (`HKR,,RdcUsbQemuHciVersion,0x00010001,0x96`, the staged driver-key INF `5ce5731d6759ce3cc646da73a88ce3e0dfd4b3ce84d51dddd4425021d4f57c20`; the machine-wide run's staged INF `e5ac092de7591f35d121860919db3de48b43c474013c15efabbee616c9a22d88` carried `HKLM,"System\CurrentControlSet\Services\RdcUsb",RdcUsbQemuHciVersion,0x00010001,0x96`).

| Reading | Job | Report SHA-256 | What the report said |
|---|---|---|---|
| plain | `rel0160-owed-xp-tree-100-a1` | `59188f15b8406e6a96a8d4f28a7359d446e8236da06de66df419fc7acdcfb54d` | `Specification: xHCI 1.00`; the rig's checks passed (exit 0) |
| value 0x96, driver key | `rel0160-owed-xp-tree-096-a1` | `39ff86abec5f455dd760c82c921ec378f0fc55261113752eab2f3857aeded76c` | `Specification: xHCI 1.00`; the value present in the driver key |
| value 0x96, driver key, `RdcUsbLogVerbosity` 4 | `rel0160-owed-xp-tree-096v-a1` | `b968aca3b3abdb73b21aef93a3e73e68e8eac96b2bc7a22b0ce5b678328e296e` | `Specification: xHCI 1.00` (the logging line `4 - read as 2`: the driver took level 2) |
| value 0x96, machine key | `rel0160-owed-xp-tree-096m-a1` | `1dbba63f04d902b2f24f6eb117bd8da531edd28ad4b3fb8bb299ad51f23b97b2` | `Specification: xHCI 1.00` |

- **What the door mode did not give.** The Tree's own rig, `tests/guests/tree/run_tree.py one --mode door`, was tried first on XP (jobs `rel0160-owed-tree-doorxp-a1` and `-a3`, `rel0160-owed-tree-x31xp-a1`, `-a2` and `-a3` with the earlier x98reg `--leg-report` option) and stopped in its set-up before the Tree ran: the matrix's desktop gate found no matching XP desktop template (`desktop gate: desktop-xp differs in - pixels, box None`) in four of them, so no keys were sent and no reading was made; `rel0160-owed-tree-x31xp-a1` stopped earlier, at an unrecognized argument (`--leg-report`, which this head's rig does not have). None of the five is a reading of the line.
