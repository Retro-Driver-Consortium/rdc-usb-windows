# Windows 95: the restart after the install, class INFs with and without CopyFiles

Design record [0238](../design/0238-w95-class-infs-copy-nothing.md), issue [0082](../issues/0082-w95-osr2-restart-driver-disk-prompts.md). Guest readings in QEMU, each a single emulator reading, on Windows 95 first release (RTM, `win95-rtm-first.img`, SHA-256 `bde84ebf320c6aa289fda5997825e0f5d661740f63b20419cdae5f04639f6712`) and OSR2 (`dos-win95-osr2.img`, `61da28e6123dafedb79430a635afa5fd291c366306f51c5e0552beb2aea74d50`), the installer's window run by `tests/guests/installer/inst_w95win.py` in its `--prompt-fail` mode (a device-install prompt after the restart is listed; Insert Disk and Copying Files boxes fail the leg; on OSR2 the stick and the keyboard must be bound to this package's drivers). The WINWDM.386 of every leg is the one with SHA-256 `55c72ea5455d5ae81917ed614abd9ce3753ed65b7b18235ef47a2d2209d811d8`, which does not load `rdcumsc.sys` (missing import `ntoskrnl.exe!ZwLoadDriver`; rdc-winwdm's dev holds the fix); the binding rows read the registry, not a started driver.

## Readings that told the mechanism apart

| Leg | Package | Result |
|---|---|---|
| w95inf-e0-n2 (OSR2, control) | unchanged INFs | exit 1: two Insert Disk boxes, two Copying Files boxes, the wizard |
| w95inf-e1-n2 (OSR2) | `CopyFiles` removed from the Windows 95 sections | exit 1 only for the wizard (start 2) and the uninstalled controller's own wizard (start 4); no Insert Disk, no Copying Files; stick bound to `rdcumsc.sys`, keyboard to `rdcuhdu.sys` |
| w95inf-e2a-n2 (OSR2) | as e1, INFs moved to `WINDOWS\INF`, `DRVIDX.BIN` and `DRVDATA.BIN` deleted after the install | exit 1: the wizard stays for the stick and the keyboard |
| w95inf-e2c-n2 (OSR2) | as e1, driver index deleted | exit 1: the wizard stays |
| w95inf-e2b-n2 (OSR2) | as e1, hardware-id lines for the emulator's own stick (`USB\VID_46F4&PID_0001`) and keyboard (`USB\VID_0627&PID_0001`) added to `rdcumscw.inf` and `rdcuhdu.inf` | exit 0: no wizard in start 2; only the uninstalled controller's wizard in start 4 (listed). Result.json SHA-256 `e631a7f3b75011f3feb01525105d7ee0466db58d505d8b5affd9fc22ae772115` |
| w95inf-e0-n1, e1-n1, e2c-n1, e2a-n1 (RTM) | control, e1, e2c, e2a packages | no finish: after the restart the root hub shows the four-choice New Hardware Found box ("USB 3 Root Hub (RDC)", Windows default driver greyed); an error box then stands in start 3 and the leg ends at its time limit (e0-n1, e1-n1) or is cancelled (e2a-n1) |

So the wizard follows the kind of match (a hardware-id match avoids it, a compatible-id match does not, wherever the INF is and whether the index is rebuilt), and the Insert Disk box follows the `CopyFiles` line. The RTM box is the same in every variant, the control included: it is not caused by this change and not cured by these INF placements.

## The fix, read

| Leg | Package | Result |
|---|---|---|
| w95inf-e3-n2 (OSR2, strict) | branch `wt/w95inf` at `d5aa59250`: installer built full scope (`build-installer.ps1 -ReleaseScope full`), the class INFs of the branch with the date and version tokens written in as the control's, `rdcumsiw.inf` in place of `rdcumsio.inf` | exit 0 (28 PASS lines, no FAIL). Prompt rows: start 2 "no device-install prompt", start 4 "no device-install prompt", the stick bound to `rdcumsc.sys`, the keyboard to `rdcuhdu.sys`, all PASS. prompts.txt lists the wizard (30 looks in start 2, 2 in start 4) and one unknown window, a plain New Hardware Found box. result.json SHA-256 `158257d8d3b08fe342817a93708b231e9eb0a2e93184e53b6ba0fa37a7b6f9c9` |
| w95inf-e3-n1 (RTM, strict) | the same package | the same state as the RTM control: the root hub's four-choice box and an error box in start 3; cancelled after the state was the control's. Not a regression and not fixed here |

Package hashes (the leg's `PKG-HASHES.txt`): `RDCUINST.EXE` `3406bb69d080f0bd286fae8380853fe2c0abf14596f97dd85bb875dac1a42fad`, `RDCUWIZ.EXE` `fba20eb713c31e5d36f689ee5e56d0da5436e2ca78bd1c0a0c7471da7ddfbea6`, `RDCUSCR.EXE` `02b9d48efdaac074126960c1700235dcbf2855c301d6d9e3cf854207072a8042`, `RDCUFIN.EXE` `e23743a1dfa1a52fb2ca15a8fd74fcf912c376b880505d99a9aa481958124728`, `rdcumscw.inf` `691c53e7c110949471080b47c8f6d2f6076977d2a7f3aa80c50fd8716bb1114c`, `rdcumsiw.inf` `4f34e37a153cfe05b159a62b003dbeeb3574bcaa4110a37b28d5f13ed65d072a`, `rdcuhdu.inf` `cdd9e342a48d0ad0636463555143143ea9c7eb16e741d3a990046e03dc5cf3a1`, `rdcunetw.inf` `8ea5ab8c0d8f16e0f0ffd5eef26adf3dec8d8b0f77e4e2a3d97816890c5fe509`.

## Windows 98 SE and ME: unchanged

The change is the `winwdm` package's INFs and one table row in the installer (the Windows 98 column keeps `rdcumsio.inf`); the 98-me package is untouched. The 98-up programs built from the branch (`-ReleaseScope 98-up`: `SETUP.EXE` `c4554f9c2ea4d5e7e4ec611f5c690fc9f1299ccf04d2abac0377868424c8d088`, `RDCUINST.EXE` `668a6df7d0dee1e0110c2509731a5dc4b05ab7ab008c89ede59654b8ede52dd5`, `RDCUWIZ.EXE` `ad1aed01636b29bc2b4fb6c34f8799411a378897b9444d4fe4164f2302bc3d40`) were run in the Setup window leg of lane fe95nt (cancel during the read, then Next to Summary, Install, Finish, the installed files listed) on 98 SE (`w95inf-q98w-se`, exit 0) and ME (`w95inf-q98w-me`, exit 0): the install finished on both, and the listing after it (`rdcuas.sys` in `SYSTEM32\DRIVERS`, `rdcuasio.inf` in `INF`) is the one the same leg read on the earlier tip on 98 SE (`fe95nt-m3-q98-se`). These are screen-and-listing readings, single, with no binding read.

## Limits

The binding of `rdcumsiw.inf`'s disk child (RDCUMS\GenDisk to the I/O Supervisor and `rdcumsio.pdr`) was not read in a guest: the legs' WINWDM.386 did not start `rdcumsc.sys`, so no RDCUMS child appeared. The retirement of an earlier install's recorded `rdcumsio.inf` copies (the upgrade path in `rdcu_inst_w95w.c`) was not read in a guest either. Single emulator readings. The Windows 95 first release's root hub box is not understood and not fixed by this change. The wizard on OSR2 remains for devices matched by compatible id.
