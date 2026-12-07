# Printer monitor removal at uninstall: Windows 98 first edition, SE and Me

Design record [0250](../design/0250-uninstall-removes-printer-monitor.md), issue [0087](../issues/0087-w98me-uninstall-leaves-printer-monitor.md). Guest readings in QEMU, each a single emulator reading, run by `RDCUINST.EXE /console` in a prepared guest: the monitor is placed (key `USB Printer Port (RDC)` under `Control\Print\Monitors` and `rdcuprmn.dll` in the Windows SYSTEM folder), `/list` is read, the uninstall is run, the guest restarted when the spooler holds the DLL, the uninstall run again, and the guest cold-started. Every leg below passed with no FAIL line.

Package: the `98-me` package of the kit read, in which `rdcuprmn.dll` has SHA-256 `8b464205fd08646f60f6d9dc1b736838a992fda7d82e9506ec109369772ae6bb` (the fourth entry of the shipped-monitor table in `rdcu_inst_core.c`). Kit zips: `rdcu-qemu.zip` `de90930c04caf2c8716361c85246424eff3daaeadac21144ab69a5c8a9ce0b1c`, `rdcu-release.zip` `cb5ac029cc6a3583a2f7b9d57af261025ef995f9b80e654e879ffd0137aebb0f`; the legs ran the extracted release zip. `RDCUINST.EXE` in every leg: `f859925008c60cdeef2e300b50bc570f35611d73f48cfc4dc4e690317375407f`.

## Owned monitor, receipt present

| Leg | Guest (base image SHA-256) | Result |
|---|---|---|
| prnmon-fe-1 | 98 first edition, `w98fe-base.img` `72f53be3fe26ecb73097a31f8084fbd4cf230a49a9be5b2c03696a7418ead2b7` | PASS, 15 checks |
| prnmon-se-2 | 98 SE, `w98se-nonusb.qcow2` `4fe54dfbb5df04cf8f3968e4a68a8279a503840b9df7f5c424ef1513d6e1c3c9` | PASS, 15 checks |

Both read the same sequence. Before: the key and the package's DLL (byte-identical to the shipped one) present, and the install log's monitor line reads `key 1 driver 1 subkeys 0 dll 1 receipt 1`. `/list` shows the unregister line and the DLL removal line. First uninstall: prints `Unregistered USB Printer Port (RDC).`, then `rdcuprmn.dll is still in use: restart Windows, then run the uninstall again` and ends with exit 4 (the spooler holds the DLL); the key is gone and the DLL is kept for the restart. After the restart the second uninstall prints `Deleted` for the DLL; key and DLL are gone, and so after a cold start. The log's monitor line after reads `key 0 driver 0 subkeys 0 dll 0 receipt 0`: the receipt is dropped with the last file.

An earlier submission of the 98 SE leg (prnmon-se-1) is not a reading: it ended after 0 seconds because its machine had not been staged; that is a rig fault, not a reading.

## Owned monitor, no receipt (the pre-existing case)

| Leg | Guest (base image SHA-256) | Result |
|---|---|---|
| prnmon-me-1 | Me, `winme-stock-base.qcow2` `4578c938fb42e9732727039984d4c86ac80d044517e2d1b5afd4a5787749b7b2` | PASS, 13 checks |

The monitor is placed with no receipt, as a monitor from an earlier release is. The same sequence as above (exit 4 at the first uninstall, `Deleted` after the restart, key and DLL gone after a cold start): the bytes equal to a shipped one are what the plan accepts as the package's. The two receipt rows (the receipt present before, and gone after) are not read, which is why it has 13 checks and not 15.

## Foreign monitor, left

| Leg | Guest (base image SHA-256) | Result |
|---|---|---|
| prnmon-fo-1 | 98 SE, `w98se-nonusb.qcow2` `4fe54dfbb5df04cf8f3968e4a68a8279a503840b9df7f5c424ef1513d6e1c3c9` | PASS, 12 checks |

Two cases run one after the other in one guest, with no restart (the uninstall ends before any removal). Foreign bytes: `rdcuprmn.dll` of SHA-256 `b1668699f56d96ff4de85959f17794fdcae13ee28588b9d2b95e46a9e9cfd9af` (not in the table of shipped monitors) at that name with the matching key; the uninstall prints `not this package's: left.`, the key and the DLL stay with their bytes unchanged, exit 3. Foreign key: the key's `Driver` value names `FOREIGN.DLL` (SHA-256 `058b2672a9922eedc57c790c3300f6b2b06b8eddebf1133dcb125f52121613f6`); the same message, key and `rdcuprmn.dll` kept, `FOREIGN.DLL` kept, exit 3. After a cold start the key and the DLL are still there.

## Limits

Windows 95 was not read: the kit read holds only the Windows 98 and Me packages (a 98-and-later kit), so the Windows 95 leg was skipped; the Windows 95 path (the install record as the receipt, the rename-aside restore) has no guest reading here. The Me leg has no 98 first edition or SE counterpart without a receipt, and the foreign leg ran on 98 SE only. Single emulator readings, one per leg.
