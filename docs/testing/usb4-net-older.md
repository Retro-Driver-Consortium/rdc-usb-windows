# USB4 networking E1 on the older systems

The NT readings below describe the retired route. rdc-winwdm 1.4 removes its NDIS host, and Windows 95 and NT 3.1 to 4.0 no longer carry USB4 networking. The Windows 98 first edition reading remains a historical experiment.

Task 19.1; design record 0077 section 2.2 and record 0032 sections 11.3 and 15. These are single emulator readings in QEMU with usb4-emu's host interface model on q35. E1 is INF acceptance and staging. A child, a successful driver entry or a start is additional evidence, not a linked-peer or traffic reading. No real machine was read.

## Results

| System and run ID | What the saved evidence shows |
|---|---|
| NT 4.0, `winold-e1sk.winold.winold-e1-sk-nt40` | `result.json`: 11 checks true, exit 0. Both installs, registrations, INF imports and files pass; network ID, PDO and NDIS host checks pass. `floppy/LOG.TXT`: `RDCUCM\TBNET` child of node 0 bound to rdcunet, `rdcunet DriverEntry -> 0`, `AddDevice -> 0`, `start device -> 0`. `floppy/TREE.TXT` shows the started network child. |
| NT 3.1, `winold-e1.winold.winold-e1-nt31` | `result.json`: 9 checks true; only `CM-install-exit` and `NET-install-exit` false, exit 1. `floppy/CMINST.TXT` and `NETINST.TXT` record installed drivers and imported INF settings, including `RDCUCM\TBNET`. `CMRC.TXT` and `NETRC.TXT` contain `ECHO is off.` rather than a numeric exit: the rig's exit capture failed. `LOG.TXT` records the same network child, `rdcunet DriverEntry -> 0`, `AddDevice -> 0` and `start device -> 0`; `TREE.TXT` shows it started. |
| NT 3.5, `winold-e1.winold.winold-e1-nt35` | Stopped at boot on q35: `text-boot.txt` records `STOP: 0x0000007B (0xF3BDEA9C,0xC0000034,0x00000000,0x00000000)`, `INACCESSIBLE_BOOT_DEVICE`. The queue log records failure at boot and exit 3. No install or networking reading was reached. The false result checks are missing guest evidence, not refusals by a running installer. |
| NT 3.51, `winold-e1.winold.winold-e1-nt351` | QEMU refused `usb4-tunnel-port` before the guest ran: `qemu-nt.log` says `MSI-X is not supported by interrupt controller`; queue exit 2. The rig used `pentium,-apic` for this system. No INF acceptance or driver reading was reached. |
| Windows 98 first edition, `winold-e1.winold.winold-e1-98fe` | `98fe/qemu-setup.err`: `Bus 'pide.0' not found` for `ide-hd`. `98fe/result.json` has only `reading-ended: false`, exit 1; the queue log also records exit 1. No setup-engine acceptance or driver reading was reached. |

The NT 4.0 and NT 3.1 observations do not establish a working network adapter carrying traffic. No peer was joined and no packet exchange was read. Windows 95 is not read by these E1 runs.

## What was read

The former NT rig was in `tests/guests/installer/old_tbnet.py`, importing the existing installer and rdc-winwdm guest helpers. The run folders are identified above by run ID. Queue evidence is `<run ID>.log`; the NT runs also retain `result.json`, `cmdline-nt.txt`, `debugcon.log`, `qemu-nt.log`, guest command files under `floppy/` and screenshots. The first edition's files are under its `98fe/` subfolder. No raw log, screenshot or binary is tracked with this record.

The NT package uses rdc-winwdm's `WDMHOST.SYS` and `HOSTCTL.EXE`, the connection manager `rdcucm.sys` with `rdcucmw.inf`, and `rdcunet.sys` with its hosted INF named `rdcunet.inf` on the medium; NDIS host inputs are `WKNDIS3.SYS`, `WKNDIS31.SYS` and `OEMSETUP.INF`. The rig's medium enables `RdcUsbCmNet` before host start. The successful child observations are with that rig input, not a reading of the release installer's default choice. The retained NT 4.0 and NT 3.1 media inputs have these SHA-256 values:

| File | SHA-256 |
|---|---|
| `WDMHOST.SYS` | `ebf3af98619e0fda8240c4e3402f40745b58a69596c3b5e9533b4b067978d6e1` |
| `HOSTCTL.EXE` | `a57000256a69cee6360ec794e3e5bcc0673622c5157fe3b80ff11f4f492e9bbb` |
| `rdcucm.sys` | `4ab1f1d07a44e5016b63e67dad8f278cd75e75ada9692041a495b4786fb14352` |
| `rdcucmw.inf` | `fbc2bfccb3c5323223240dc6e90c63dea573d9dbb38a6d2f5ff8d15462a43009` |
| `rdcunet.sys` | `e8dd76c1ff890f4e204dd5d4dabfa4b55d7f5723368b2363bab50bf4f5dbf8a9` |
| `rdcunet.inf` | `9d226774a8985e93b2b8cda3fbf58d6413f9f6a0c9857aba3086e2890536a6df` |
| `WKNDIS3.SYS` | `4cf600282690e3829ab2ca7ac70c1b259715e40de60b4e69fc163f640705f67b` |
| `WKNDIS31.SYS` | `0caef0e356fa94c3bb6229ff66e4b872ee6c97c3e6f86fe8bad6a651397aec3b` |
| `OEMSETUP.INF` | `b48940cf2762492166b5d609225e0ce141843e2f722c8f71fca2d6ba6872b7f0` |

The run logs identify QEMU's invocation and model, but contain no version banner. No QEMU version or base-image hash is inferred from a different run. The failure observations above come from the saved error and boot text, not an assumption about the failed systems' driver support.

## Rig corrections and readings still owed

The NT rig used these staging corrections:

- Capture NT command status with `IF ERRORLEVEL` and `IF NOT ERRORLEVEL`, with a space before `>`; NT 3.1 to 3.51's command interpreter did not expand the old `%errorlevel%` capture.
- Keep NT 3.51's APIC by using `pentium` without `-apic`; the USB4 model needs MSI-X.
- For NT 3.5, use `q35,sata=off` and put PIIX IDE at `00:01.1`, matching the rig's stated installed-disk layout. This is a proposed boot correction, not evidence of a successful rerun.
- Create first edition's `pide` controller before its disks and replace their bus with `pide.0`.
- Share the NT command construction between staging and running; `--stage-only` writes `cmdlines.txt`, with NT's command or both first edition phases, without an overlay or guest start. First edition's staging errors propagate.

The NT 3.1, 3.5, 3.51 and first edition reruns with these corrections are queued and paused, not run (`winold-e1-nt31-r2`, `winold-e1-nt35-r2`, `winold-e1-nt351-r2`, `winold-e1-98fe-r2`). Their results remain owed. No task is ticked by the corrections or by a queued run. Linked-pair traffic and the other systems remain unread.
