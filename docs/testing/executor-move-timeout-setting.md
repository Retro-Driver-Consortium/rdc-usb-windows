# The xHCI core's kit-named words, and its command timeout as a setting

What was run and read for rdc-usb-core's records 0032 (the candidate's kit-named words retired where safe: the staging lock through the contract, `KSPIN_LOCK` gone) and 0033 (the xHCI command timeout a setting, roadmap task 4.7) on this host. The guest reading is an emulator reading, in QEMU, single. Nothing here was read on a real machine. The part before is `executor-move-lock-and-types.md`.

## The commits

| Step | rdc-usb-core (branch `wt/move-5`) | This repository (branch `wt/move-5`) |
|---|---|---|
| Record 0032 (design) | `62cc448` | - |
| The staging lock through the contract, `KSPIN_LOCK` gone | `38b356e` | `bbef006` |
| Record 0033 (design), its questions; questions 60, 61 and 63 decided | `00c6c5d`, `f5b6ec3` | - |
| The command timeout a setting | `b9849e5` | `92c3790` |
| The development branch taken in; the regions of its logging change | - | `e91780e`, `bb05671` |

## What changed

- **The staging lock** (record 0032). The core's staging takes the contract's `RdcuSvcStageLock` and `RdcuSvcStageUnlock`; `rdcu_hcd_stage.c` gives them on the controller's `StageLock`, the acquire's IRQL as the token, in place of `HcdStageLock` and `HcdStageUnlock`.
- **The command timeout** (record 0033). `rdcu_hcd_ctl.c` reads `RdcUsbXhciCommandTimeoutMs` at every start, before the controller starts, and hands it to the core, which takes 1,000 to 60,000 ms and the default 5,000 for anything else, and moves the health poll's backstop with it; the value and how it was read are noted in the log ring (`cmd.timeout`, `cmd.timeout.read`). Both INFs write it at 5,000 (the record's question 62; maintainers: "INFs write 5,000 (Recommended)"). The synchronous waiter in `rdcu_hcd_enum.c` takes its first phase, the busy episode's deadline and the completion wait from the latched timeout, so it gives up after the ladder's worst case and before the backstop whatever the timeout; nothing else of that file changed. `docs/using/settings.md` documents the setting.
- **The development branch** brought issue 0002's diagnosis, whose logging change in `rdcu_hcd_urb.c` came without its regions of the arrival check (8 differences on that branch); its eight regions are added here.

## The checks

| Check | Result |
|---|---|
| rdc-usb-core `strip_compare.py` (121 files; 42 regions, 35 of them adaptations), `ranges.py check` | 0 differences, 0 failures, after each step |
| `find_citations.py` over the changed core files | 0 citations |
| rdc-usb-core: every `xhci_*.c` of the candidate compiled alone with MSVC 6.0 at `/W3 /WX` with no kit header, as a host unit and with the qemu flavour's defines | no warning |
| rdc-usb-core's host suites (41 runs; `test_cmd` 777 checks with the timeout's cases: 1,000, 5,000 and 60,000 ms taken, 999, 60,001 and 0 refused for the default, the watchdog armed for the value and the backstop beyond the ladder) | "Host tests PASSED" |
| rdc-usb-core `scripts/build.ps1` | BUILD PASSED, after each step |
| This repository's `arrival.py check` and `--self-test` | 0 differences (322 regions, 58 line rules); 0 failures |
| `scripts\build.ps1`: the checks' self-tests (170 cases), the text check (643 files), the settings check (129 settings, the new one among them), each folder's build with the packages, the import check (24 binaries) | pass, at the merge of the development branch; `src/nt` and `src/vxd` built at their own pin (rdc-usb-core `1fbca90`) |
| `tests\run-host-tests.ps1 -CoreDir` | 27 passed |
| The four images' imports | the same as before the steps, all four |

## The images

| Image | Dev (`4d76b86` pin) | The staging lock | The command timeout |
|---|---|---|---|
| x86 release | 504,860 | 504,796 | 505,212 |
| x86 qemu | 600,894 | 600,830 | 601,246 |
| amd64 release | 559,104 | 559,104 | 559,616 |
| amd64 qemu | 1,090,560 | 1,090,560 | 1,091,072 |

Warning line counts unchanged (289, 291, 0, 8).

## The guest reading

The test build of the command timeout: `x86\rdcuxhci.sys` SHA-256 `e3577011d37987bf09064abacdce6d51aacf7aa7b2271db43bdefea17f4d8424`, 601,246 bytes; `rdcuxhci.inf` `929ead45117bc39ed4d62fa9126289808bcd6029727726f5be89fb8f8e50a1ed`. Windows 98 SE on the machine and with the method of `executor-move-transfer-path.md`, on a qcow2 overlay of its base, which was only read; a new 64 MiB file of random bytes on the medium. The setting at its default as the INF writes it; a set value is read by the host suites only, since the timeout fires only on a controller that does not answer a command, which QEMU's does not model. The staging lock's step was not read on a guest of its own: staging is off by default and that step changes no IRQL, order or bound (record 0032).

| Item | Windows 98 SE |
|---|---|
| Install | the wizard found "USB 3 Controller (Red Hat QEMU xHCI) (RDC)" at `D:\RDCU`; the CD asked for `usbd.sys`; the controller's driver key holds `RdcUsbXhciCommandTimeoutMs` = 5000 (0x1388), at install, boot, after the injected failure and after Refresh |
| The driver loads | `RDCUXHCI.SYS` 601,246 bytes; "init complete", the No Op self-test matched; the controller and root hub problem 0 |
| Keyboard, mouse | token `K479420` arrived; `info mice` named the USB mouse; the pointer moved |
| Stick at High Speed | drive F:; 1 MiB written and compared: pass; high speed in the trace |
| 64 MiB both ways | to the stick and back, `fc /b` pass |
| Injected failure | `controller reset requested`, `qemu inject: fired=011C0004`, the self-test matched, `slots invalidated`, `transfers cancelled=00000004`; then 1 MiB pass, token `K548568`, the mouse, every USB devnode problem 0 |
| Shut down and cold start | no wizard; token `K331859`, the mouse, 1 MiB pass |
| Removal and Refresh | removed with no restart asked; the release down to the BAR, staging's counters 0, every DMA block freed; Refresh: the devices again; token `K783692`, the mouse, 1 MiB pass |
| Unplug during a write | issue 0002: "Disk Write Error" once, then a black screen with the USB mouse still served, no remove request for the stick's PDO in 12 min 46 s; a replug enumerated by the driver, Windows not asking the root hub's relations again; a memory capture taken, the guest stopped from the host |
| Read back on the host | `RAND1` to `RAND4` and the 64 MiB file equal to their sources; `BIG2.BIN` 0 bytes; `RAND5` not written |
| Trace | 653 lines in the second start, as in the readings before (the same lines, sorted, values masked); 915 in the third, cut short by the hang, its lines from the removal to the unplug those of the reading before; no failure, refusal or time-out line with a counter other than zero; no `quirk` line |
| Reading | about 64 min |

Issue 0002 was seen in this single reading, as in the one before (`docs/issues/0002-w98se-hang-after-unplug-during-write.md`, whose diagnosis finds the hang not specific to this driver in these readings).

## Not read

- Windows 2000 SP4 and Windows 7 SP1 x64 with these images; any system twice; the release flavour on a guest.
- A set command timeout on any guest, and the timeout firing.
