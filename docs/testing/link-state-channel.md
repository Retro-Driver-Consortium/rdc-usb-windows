# The link-state channel: host suite, arrival, build, and the first guest readings

Design record 0028 (task 9.16): xHCI98's link-state channel carried into `src/wdm/cm` behind `RdcUsbCmLinkState`. What was run for it and what was observed. **Every guest reading is an emulator reading, single**, on usb4-emu's model of a Thunderbolt 3 host by the author of the connection manager this project inherits. Nothing was read on a real machine.

## Host suite, arrival check, build

| What | Run | Observed |
|---|---|---|
| Host suites | `tests\run-host-tests.ps1 -Rebuild` with MSVC 6.0, against rdc-usb-core at `src/wdm/core.commit`: `6e13f166bf989fcb48ff3cdc243f4936be34135a`, and again after `dev`'s merge at `6e960adf2fb5508bf0f8c4a43bbe308933fe1d9a` | Each time 49 suites `OK`, exit 0; `test_cm_nvlink: 552 checks, 0 failures` |
| Arrival check | `python scripts/arrival-wdm/arrival.py check` with xHCI98 at `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`, after `dev`'s merge | `157 files, 668902 code tokens compared, 497 permitted regions in 53 files, 101 line rules; 0 differences`; `--self-test` (before the merge): `0 failures`. The installer's arrival check (`scripts/arrival-installer/arrival.py check`): `0 differences`; `scripts\check-arrival-sha.ps1`: every row's SHA-256 its file's |
| Build | `scripts\build-wdm.ps1`, x86 and amd64, release and qemu, against each of the two core commits, and again after the start's wait and the unload routine's change of design record 0028, section 4 | `rdcucm.sys` x86 release 662,475 bytes and 0 warning lines; x86 qemu 664,395 bytes and 0; amd64 release 713,216 bytes and 0; amd64 qemu 1,186,304 bytes and 2 warning lines (not read further here); the same sizes against both cores. After the change: x86 release 662,507 bytes, x86 qemu 664,459, the amd64 images the same sizes as before, the warning lines as before; the import check passed on them. The host suites were run a third time after it, with the same result (`test_cm_nvlink` unchanged in code) |
| Import check | `scripts\check-imports.ps1` | Before the rows: `rdcucm.sys` x86 and amd64 release import `ExRegisterCallback` and `ExUnregisterCallback`, which the lists did not allow; after them, no failure |
| Names check | `scripts\check-names.ps1`, after `scripts\build-pfw.ps1` | `8 image(s) and 14 INF or .def file(s), no name of xHCI98's parts left; 6 kept string(s) by 1 row(s)` |
| Settings check | `scripts\check-settings.ps1`, after `dev`'s merge | `OK: settings check: 210 settings, each written by its driver's installation file or listed as written by the driver itself, and documented`. Before `docs/using/settings.md` had its row it failed on `RdcUsbCmLinkState` alone, as not documented |

The whole build (`scripts\build.ps1`) was not run for this branch: it is left to the maintainers' batch.

## Guest readings

| Item | Value |
|---|---|
| `rdcucm.sys`, x86 release | 662,475 bytes, SHA-256 `79180c72039709490c42f90edd0948f7af5d112a32b1980ea4b8e095075f6775`, built by `scripts\build-wdm.ps1` from this branch, `src/wdm/cm` as at `dc24521`, against rdc-usb-core `6e13f166bf989fcb48ff3cdc243f4936be34135a` (the image built after `dev`'s merge, against `6e960adf`, differs in its bytes and was not read in a guest; nor was the image with design record 0028, section 4's later change, a start's wait on another start turning the channel on and a failed registration that keeps the unload routine away, which a guest with one controller and a registration that succeeds does not reach: host-only, not visible in these guests); `rdcucm.inf` (as packaged, `DriverVer` stamped) `62c9e3cbb4f4de8823827987bc7a476b8f31ca06446ed4973879c7434cfcb2f7`, `rdcucmf.inf` `1e5a2efc794fb0254c3db9699c4501a90b7f12b475867e3865645fad0b06ec32` |
| Test receiver | `lsrx.sys` of `tests/guests/linkstate`, 4,608 bytes, SHA-256 `e45e4ee915c21e8e8f26fc0d4a045c5cd88a64b737b15b3ef287e4c687559238`, built from `lsrx.c` as at `c5243ab`, before it told `no-table` from `no-object`, checked the table's version and acknowledged by an interlocked exchange. These readings used that earlier receiver; the revised absence reporting and version check were not exercised, and no acknowledgement was due; installed as an automatic kernel service; its lines are on port 0xE9 |
| Install tool | `RDCUDEV.EXE` of `tests/guests/rdcu-nt`, x86, `a6630e2e3f7f6fe946601298348970c79c54550f129e73cfd3558a6fb697b1cc`: `update` of `rdcucm.inf` on `PCI\VEN_8086&DEV_15BF` and of `rdcucmf.inf` on `PCI\VEN_8086&DEV_15C0&CC_0604` |
| Emulator | usb4-emu's `qemu-system-x86_64.exe` SHA-256 `4959a9ab5f0b8bddb327cab6ef5951843d35d3843ae6ac3ff35920ba2a2a4674`, as in `nvment-connection-manager.md` |
| Guest | An overlay of xHCI98's q35 base of XP SP3, `64ada103fcdc03215e38f7a6fb407536a9c92280d20468cda0af0a12ffabd5f0`, read only |
| Host model | Alpine Ridge (`tb3ar`), its firmware connection manager; the device `usb4-device,id=enc0,bus=u4.0,port=1,serial=USB4EMU01,dialect=tb3,drive=nvme0` with QEMU's `nvme` behind it (`1B36:0010`), plugged after the desktop; a pull is `device_del enc0` |
| Drive's driver | None: the drive was left without one (problem 1), since the channel publishes for any NVMe function and NVMENT reads no table. So nothing here reads NVMENT under the channel |

The serial and port 0xE9 logs are kept as files.

### G1: `RdcUsbCmLinkState` at `0`

The INF's value; nothing set machine-wide. The NHI "TB3 Controller (Intel Alpine Ridge) (RDC)" and the four "Thunderbolt PCI Bridge (RDC)" at problem 0. The receiver wrote `start` and `no-object` at its start and `no-object` once a minute through: a plug (the drive listed behind the tunnel bridge), a pull (the drive gone from the tree within 30 s), a second plug (listed again). So every look found no table. The receiver as built for these readings wrote `no-object` both when the object did not open and when it opened and gave no table (it now tells the two apart, `no-table`); that the image makes no object at `0` is read from the code, `CmNvlinkStart` returning before `cmNvTurnOn`, not from this reading.

### G2: `RdcUsbCmLinkState` at `1`

The receiver's lines, as written (its poll count in hex, 100 ms each):

| Step | Lines |
|---|---|
| Start | `table 4C383953 00000004 00000008 00000000`: signature `'S98L'`, version 4, 8 entries, no cookie (NT); every entry `flags 00000000` |
| Plug | `bind 00000000 00000001`; `entry 00000000 bus 00000004 slot 00000000 gen 00000001 flags 00000003 ack 00000000`: `IN_USE | UP`, generation 1 |
| Pull | `entry 00000000 bus 00000004 slot 00000000 gen 00000001 flags 00000001 ack 00000000`: `UP` cleared, no `DOWN_QUIESCED`, so nothing to acknowledge |
| Plug again | `bind 00000000 00000002`; `entry 00000000 ... gen 00000002 flags 00000003`: a new generation |

Then the drive listed behind the tunnel bridge, the NHI and bridges at problem 0, and a shut down asked for by `RDCUDEV off` ended in 13 s.

This is what design record 0028, section 5 predicts for this topology: the table and `UP` entries, and no down statement under the firmware connection manager on 32-bit XP (not a system of the SHPC admission, and the Alpine Ridge model's tunnel bridge is not the SHPC bridge it admits; which of the two withheld it was not read, the connection manager's log not being read). The q35 admission, which includes 32-bit XP, is the driver's own USB4 connection manager's and was not reached here.

**Where the value was set.** Set first in `HKLM\System\CurrentControlSet\Services\RdcUsb`, the key `docs/using/settings.md` names as the connection manager's machine-wide key, it had no effect: the receiver still found no table after a restart. `src/wdm/cm/rdcu_cm_reg.c` line 41 defines `CM_MACHINE_KEY` as `L"USB"`, as xHCI98's `src/cm/cm_reg.c` line 41 does, so the image reads its machine-wide values from `Services\USB`; set there, the restart above published the table. This holds for every value the connection manager reads machine-wide, not only this one, and was the same on `dev`; it is fixed since: `CM_MACHINE_KEY` is now `L"RdcUsb"` (`docs/testing/cm-machine-key.md`), so a value set under `Services\RdcUsb` is read. `docs/using/link-state-channel.md` and `tests/guests/linkstate/README.md` name the driver key.

### Not read

G3 (2000, where the down statement is qualified), 98 SE and ME (interface 3), XP x64, 7 and later; a model whose tunnel bridge the verdict admits (an SHPC tunnel bridge or a q35 port); the acknowledgement and the wait for it; the connection manager's own log; NVMENT or any driver bound to the drive; standby; a real machine.
