# The WDM test driver on rdc-winwdm: the older-system readings

Task 25.4, design record 0013 section 13, as far as it applies. These are emulator readings of the unchanged `rdcuwtst.sys`, hosted by rdc-winwdm. Each run is single; the earlier NT runs and the NT 4.0 shakedown are separate readings, not repetitions of every case. No real machine was read. The Windows 98 SE reference is [rdcu-ntwdm-shim.md](rdcu-ntwdm-shim.md); the first edition reference, loaded by its own NTKERN, is [ntwdm-win98-reference.md](ntwdm-win98-reference.md).

## Results

- On NT 3.1, 3.5, 3.51 and 4.0, the test driver loaded and started; the user-mode log, orderly removal, start after removal, refused removal, S5 request at shutdown, restart and start with the system were read. The request order differs from both Windows 98 references as set out below.
- No `FILTER_RESOURCE_REQUIREMENTS` arrived on NT. `QUERY_CAPABILITIES` preceded `START_DEVICE`. An S0 request and its D0 request followed start, before `QUERY_PNP_DEVICE_STATE` and bus relations. At shutdown and restart, S5 had action 4 (`PowerActionShutdown`), followed by the driver's D3 request; SE's shutdown had action 6 and first edition's had action 5 (both references give 5 at restart).
- The available raw NT logs show `poreq-done` D0 and D3 status `00000000`, at IRQL 0, and `poreq st 00000103`. `C00000BB` is the incoming PnP or power request's status, not these `PoRequestPowerIrp` completions. The NT 3.51 rerun's queue summary gives request sequences but does not print completion status; its first run's raw log gives success. A completion with `C00000BB` is not established by the available evidence.
- After the last device's orderly removal under `WDMHOST.SYS`, no `Unload` arrived. The next start began at `AddDevice`, without a new `DriverEntry`. All four NT systems' queue logs fail `last-device-unload`; this is a reading of rdc-winwdm's host, not a fault of the test driver. Reported here to rdc-winwdm as host behaviour: the image was retained after its last device was removed. Both Windows 98 references unload there.
- Removal without query is not available under WDMHOST for a PCI root, and was not read. The checker prints `NOT READ` for that step; it is not a successful removal reading.
- On Windows 95 first release, OSR2 and OSR2 with the USB supplement, every saved start has the PnP order of both Windows 98 references. The full sequence also has S0 and D0 power requests, shown below. The runs used the direct control program before the rig used rdc-winwdm's gateway client. Completed log attempts returned `WCTL log err 00000002`; completed removal attempts returned `WCTL cm-load err 00000485`. No user-mode control reached the test driver in these runs. Their removal, refusal, unload, shutdown S5/D3 and restart controls are not read.

## What was read

The rigs are `tests/guests/ntwdm/wdmold.py` and `checkold.py`, with the helpers they import (`tests/guests/winwdm-usbd/run_wwusbd.py`, `run_oldinf.py` and the NT guest helpers). `checkold.py` reads saved steps without starting a guest. The Windows 95 gateway path in the current rig was added after the first runs recorded here; no gateway result is claimed.

The evidence is identified by run ID and file name, with no guest image or log copied into the repository. For each local run, `inputs.json` supplies the binary and base hashes, `steps.json` the named steps, `debugcon-b*.log` the driver's request lines, the individual `.txt` files the command replies, and `result.json` the run exit. Queue logs are named `<run ID>.log`.

| System | Principal run ID | Evidence limit |
|---|---|---|
| NT 3.1 | `winold-r2.winold.winold-wtst-nt31-r2` | raw files and queue log |
| NT 3.5 | `winold-r2.winold.winold-wtst-nt35-r2` | raw files and queue log |
| NT 3.51 | `winold-r2.winold.winold-wtst-nt351-r2` | queue log only locally; first run's raw files retained |
| NT 4.0 | `winold.winold.winold-wtst-nt40` | raw files and queue log; shakedown `winold.winold.winold-wtst-sk-nt40` has a queue log only locally |
| Windows 95 first release | `winold.winold.winold-wtst-w95rtm` | raw files and queue log |
| Windows 95 OSR2 | `winold.winold.winold-wtst-w95osr2` | raw files and queue log |
| Windows 95 with USB supplement | `winold.winold.winold-wtst-w95supp` | raw files and queue log |

The first NT 3.1, 3.5 and 3.51 runs are `winold.winold.winold-wtst-nt31`, `winold.winold.winold-wtst-nt35` and `winold.winold.winold-wtst-nt351`. Their queue logs fail the install and system-start-setting exit checks in addition to the common last-device-unload check. The command output records installation and the driver starts; the exit capture was a rig fault, fixed before the reruns. The reruns pass both exit checks and still fail only last-device-unload; all four NT principal runs exit 1. The NT 4.0 shakedown also fails only last-device-unload.

### Binaries and bases

SHA-256 values below come from the local `inputs.json` files. The NT package rows occur in the first runs of all four NT systems and the local NT 3.1/3.5 reruns; the Windows 95 rows occur in all three first runs. The NT 3.51 rerun and NT 4.0 shakedown have no local `inputs.json`, so their hashes are not independently assigned here.

| Binary | Used in local inputs | SHA-256 |
|---|---|---|
| `RDCUWTST.SYS` | NT and Windows 95 | `d94e3a7a42edac4727c56475857310997994e091007dcb9148e81e6b507de66d` |
| `RDCUWCTL.EXE` | NT and Windows 95 | `ca6df75a31877e5b8363e1ad79ef57b6292a60bb6c4c258d4cf41ef587dec57e` |
| `WDMHOST.SYS` | NT | `ebf3af98619e0fda8240c4e3402f40745b58a69596c3b5e9533b4b067978d6e1` |
| `HOSTCTL.EXE` | NT | `a57000256a69cee6360ec794e3e5bcc0673622c5157fe3b80ff11f4f492e9bbb` |
| `WINWDM.386` | Windows 95 | `d40067fae52a3408db1605d26972a639ff356e75bc5fb7972ebd4c79537ed7d3` |

`RDCUWTST.SYS` and `RDCUWCTL.EXE` have the same hashes as the first edition reference.

| Base | SHA-256 from inputs.json |
|---|---|
| `nt31` | `9e6ae4c18489eeed93120ff27023f2f5b546136f11d3723bf8d2ba38980ba0f6` |
| `nt35` | `16f20f6489a3089873d773cfc28a5bb74414a68503171b6d889fbefd197cb7eb` |
| `nt351` | `ece7cfbda07969ab9fedfd5c00811a7350cd85123aba67aef100b7fae38414be` |
| `nt40` | `433b8135de12e9e717a23c75768c57a5adb09ab1049972fc24070d7cd7196010` |
| `w95osr2` | `61da28e6123dafedb79430a635afa5fd291c366306f51c5e0552beb2aea74d50` |
| `w95rtm` | `bde84ebf320c6aa289fda5997825e0f5d661740f63b20419cdae5f04639f6712` |
| `w95supp` | `1a02c09d715da9a1c50a9f087caebe3f44e27c13bdb156f59547c2cd47a50ebe` |

`cmdline-b*.txt` records QEMU's `pc` machine, a Pentium CPU, 64 MB and `pci-testdev` at slot 7 for the local NT readings. The Windows 95 command lines record `pc,usb=off`, Pentium, 64 MB, `-icount shift=2` and the same test device. Each run uses an overlay. The saved command lines, QEMU output logs and queue logs do not contain a QEMU version banner or saved QMP version reply. The emulator version of these runs is therefore not established here; the references' QEMU 11.1.0 does not establish it for these runs.

## The NT readings again on rdc-winwdm 1.2's release (0.1.4.0)

Task 25.4's NT half, read once more with rdc-winwdm 1.2 as released: `WDMHOST.SYS` and `HOSTCTL.EXE` taken from the release zip `rdc-winwdm-1.2.zip` (SHA-256 `421d25f88bfe2799c3789b22286992a75463025ea053a0bb5065594f588229ab`), not from a development build. The rig is `tests/guests/ntwdm/wdmold.py` as above; each run is a single emulator reading (QEMU TCG, Pentium, 64 MB, `pci-testdev`, one overlay per run, the four starts of the rig). The test driver was built from the 0.1.4.0 tree by `scripts/build-ntwdm.ps1`; its source and build are as in the earlier readings.

| Binary | SHA-256 |
|---|---|
| `RDCUWTST.SYS` | `a7236346d9c855338fb42dcf624fbd8f6b343229386c0c2e58f33f6c0507ecf1` |
| `RDCUWCTL.EXE` | `17356a35615f0ddb16beb4126be1a63266cf9d0813e304a4ba14700b950d40ea` |
| `WDMHOST.SYS` (release zip, `HOST\`) | `f5ebe42be0a83415af8382ca79c4463295a4c3ba81bd89c52cbcfeee9a2c08a6` |
| `HOSTCTL.EXE` (release zip, `HOST\`) | `d190b5cd4ef03a2633f9a84fbfc8cc1fa2b82bc0782ce3a0f0a5aceae910d4d3` |

The bases are those of the table above (same SHA-256 values, read from each run's `inputs.json`).

| System | Queue job id | Exit | Checks |
|---|---|---|---|
| NT 3.1 | `win14nt-wtst-nt31-r2` | 1 | 20 pass, `last-device-unload` fails |
| NT 3.5 | `win14nt-wtst-nt35-r2` | 1 | 20 pass, `last-device-unload` fails |
| NT 3.51 | `win14nt-wtst-nt351-r2` | 1 | 20 pass, `last-device-unload` fails |
| NT 4.0 | `win14nt-wtst-nt40-r2` | 1 | 20 pass, `last-device-unload` fails |

- The result is the earlier one, on the release: install, first start, the user-mode log, orderly removal, start after removal, refused and cancelled removal, S5 and D3 at each shutdown, the restart and the starts with the system all pass on the four systems, and the saved request sequences are identical on all four and identical to the order `N` above (`DriverEntry`, `AddDevice`, `QUERY_CAPABILITIES`, `START_DEVICE`, S0, D0, `QUERY_PNP_DEVICE_STATE`, `QUERY_DEVICE_RELATIONS`; start after removal without `DriverEntry`).
- The one failing check is unchanged: after the last device's orderly removal `WDMHOST.SYS` keeps the image and no `Unload` arrives, where both Windows 98 references unload. This is a limit of rdc-winwdm 1.2 that this project inherits; it is reported to the maintainers of rdc-winwdm for 1.3. Removal without query is NOT READ, as before (`HOSTCTL` has no such command for a PCI root).
- The host told the four kernels apart in its own log (`host: kernel 3.10`, `3.50`, `3.51` and `4.00` at the first start of NT 3.1, 3.5, 3.51 and 4.0); NT 3.5 was not taken for NT 3.1, and the test driver started and ran its dispatch routines on NT 3.1 and NT 3.5 as on the others.
- Evidence kept outside the repository (`E:/rdc-usb-scratch/win14-nt/evidence/wtst-<system>-r2`): `inputs.json`, `steps.json`, `result.json`, the command replies, the `debugcon-b*.log` lines and the queue log of each run. The disk overlays were deleted.

## Request order beside the references

In the sequences below, PnP names mean `IRP_MN_...`; power requests are `IRP_MN_SET_POWER`. `QUERY_DEVICE_RELATIONS` is bus relations (type 0). `N` is this NT order:

`DriverEntry -> AddDevice -> QUERY_CAPABILITIES -> START_DEVICE -> system S0 (action 0) -> device D0 (action 0) -> QUERY_PNP_DEVICE_STATE -> QUERY_DEVICE_RELATIONS`.

`W` is the Windows 95 full order:

`DriverEntry -> AddDevice -> FILTER_RESOURCE_REQUIREMENTS -> START_DEVICE -> QUERY_CAPABILITIES -> QUERY_PNP_DEVICE_STATE -> system S0 (action 0) -> QUERY_DEVICE_RELATIONS -> device D0 (action 0)`.

`R` is both Windows 98 references' start order:

`DriverEntry -> AddDevice -> FILTER_RESOURCE_REQUIREMENTS -> START_DEVICE -> QUERY_CAPABILITIES -> QUERY_PNP_DEVICE_STATE -> QUERY_DEVICE_RELATIONS`.

| System | Each saved start | Windows 98 SE | Windows 98 first edition |
|---|---|---|---|
| NT 3.1 | first-start, b2, b3, b4: N; start-after-removal: N without DriverEntry | R | R |
| NT 3.5 | first-start, b2, b3, b4: N; start-after-removal: N without DriverEntry | R | R |
| NT 3.51 | first-start, b2, b3, b4: N; start-after-removal: N without DriverEntry (rerun queue log; also first run's raw logs) | R | R |
| NT 4.0 | first-start, b2, b3, b4: N; start-after-removal: N without DriverEntry (also shakedown queue log) | R | R |
| Windows 95 first release | b1, b2, b3, b4: W | R | R |
| Windows 95 OSR2 | b1, b2: W; no later start saved | R | R |
| Windows 95 with USB supplement | b1, b2: W; no later start saved | R | R |

The first NT runs have the same N order at each start. On NT, the raw lines show incoming `st C00000BB irql 0`; capabilities and start complete with `00000000`. Both resource counts at start are 1. On Windows 95 the incoming S0 status is `00000000`; the incoming D0 status is `C00000BB`, and its completion is `00000000`. Its resource-requirements list is non-null, unlike the references' null list. Thus the Windows 95 comparison is the same PnP order, not an identical full log.

## Removal, shutdown and restart

Each principal NT queue log records the following named steps. The local raw logs of NT 3.1, 3.5 and 4.0, and the NT 3.51 first run, give the detailed lines. All are single readings within each run.

| Case | NT 3.1 | NT 3.5 | NT 3.51 | NT 4.0 | Windows 98 SE / first edition |
|---|---|---|---|---|---|
| Orderly removal | QUERY_REMOVE_DEVICE, REMOVE_DEVICE | same | same | same | query, remove, Unload |
| After last removal | no Unload; next AddDevice | same | same | same | next DriverEntry, AddDevice |
| Refused removal | QUERY_REMOVE_DEVICE, refusal, CANCEL_REMOVE_DEVICE; no REMOVE_DEVICE | same | same | same | same query and cancel |
| Removal without query | not read | not read | not read | not read | REMOVE_DEVICE, Unload |
| b1, b2, b4 shutdown request | S5 action 4, D3 action 0 | same | same | same | S5 action 6 / 5, D3 action 0 |
| b3 restart | S5 action 4, D3 action 0; reboot exit recorded | same | same | same | S5 action 5, D3 action 0 |

The raw NT power lines have context 0, incoming `C00000BB`, IRQL 0, then `posetstate prev 00000001`, `poreq-done ... D3 st 00000000 irql 0` and `poreq st 00000103`. The references have context `4D505950` and `posetstate prev 00000004`. A recorded S5 dispatch is not proof of power-off: `guest_shutdown` is false at all three NT 3.1 shutdowns, at b1/b2 on NT 3.5 and true at b4 there; on NT 4.0 it is false at b1/b2 and true at b4. All three local NT principal runs record `guest_shutdown: true` at b3 restart. The NT 3.51 rerun queue log records the restart check passing, without the raw shutdown flags.

On Windows 95, b1-log returned error 2 on all three systems. First release also returned it at b2 and b3. OSR2 and the supplement stopped at b2-log with `no command end`; first release stopped at b4-log with the same rig failure. The saved debugcon starts above remain readable despite these failures. No S5 request is saved in these Windows 95 runs. A step named shutdown or restart with no matching request is not a power reading.

## Not read

- The three Windows 95 gateway reruns: `winold-r3.winold.winold-wtst-w95rtm-r2`, `winold-r3.winold.winold-wtst-w95osr2-r2` and `winold-r3.winold.winold-wtst-w95supp-r2`; queued and paused, not run. User-mode log and refusal controls, orderly and refused removal, unload, removal without query as applicable, S5/D3 at shutdown and restart remain owed there. Task 25.4 stays unticked.
- Removal without query for the WDMHOST PCI root; no command provides it.
- A QEMU version from these runs' saved logs, and the NT 3.51 rerun's raw inputs, command replies and completion lines, which are not locally available.
- Any stress or altered-image reading on rdc-winwdm; these runs do not establish the references' other cases.
