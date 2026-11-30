# tests/guests/hlpr

A rig to read the x86 helper `rdcuhlpr.sys` (`src/wdm/hlpr`, `docs/roadmap.md`, task 6.2) in QEMU guests of Windows 2000, XP and 7 (Vista offered, not read) through what the 32-bit `rdcuxhci.sys` makes of it: the finer system timer while the controller is polled (`RdcUsbPollFineTimer`), and the test build's injections, which make the helper fail in each of the ways the driver must survive (`RdcUsbQemuHlprInject`, `docs/using/settings.md`). The legs are xHCI98's N1 and N3 (xHCI98 3.6.0.0, `docs/contributing/design/18-msi-helper-x86.md`, section 15.12), adapted here for this project's images. No case of it has run in a guest yet (`docs/testing/rdcuhlpr-timer-and-injections.md`). Every run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done").

The rig is `tests/guests/rdcu-nt`'s (`run_rdcu.py`, imported, not copied): its overlay, medium, set-up start, its phase 1's install of the package from `PKG\rdcuxhci.inf` (`RDCUDEV havedisk` on 2000 and XP, `update` on Vista and 7) and its answers to the dialogs. `run_hlpr.py` puts `guest\HLEG.CMD` on the medium as `RLEG.CMD` and rdcu-nt's own `RLEG.CMD` beside it as `RLEGO.CMD`, which `HLEG.CMD` calls for the install; `guest\HSET.VBS`; the USB Tree (`--tree`, the x86 `RDCUTR32.EXE` of the same build); and the plan's cases as `CASES.TXT`.

## The starts

1. The install (rdcu-nt's phase 1), then switched off.
2. Case 0, the system as the install left it, nothing set; then each case of the plan, one a start. In each: the values as they are (`HSET.VBS show`), the helper's service and the controller (`RDCUDEV svc rdcuhlpr`, `show`); a `usb-storage` stick plugged on root port 4 and a 1 MiB file written to it and compared, so a polled controller has transfers and its poller is active; 30 s let pass, so the poller is idle again and a held timer request given back; the Tree's `/report` (`HSET.VBS tree`), sent on COM1. Then the next case's values set (`HSET.VBS set`) and a restart, or `END` after the last.

A case sets `RdcUsbInterruptMode` and `RdcUsbPollFineTimer` in the machine-wide key `HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb`, which the driver reads before the controller's own key (`src/wdm/rdcu_hcd_ctl.c`, `hcdReadDwordFrom`), and `RdcUsbQemuHlprInject` in `HKLM\SYSTEM\CurrentControlSet\Services\rdcuhlpr\Parameters`, the one key the test build's helper reads it from, once, when it loads at boot (`src/wdm/hlpr/rdcu_hlpr_entry.c`, `xhcihlprReadInject`); `-` deletes a value. So every case is set before the start it is read in. 2000 has no `reg.exe`; `HSET.VBS` writes through WSH.

## The plans

`hl_check.py` holds them, each case with what this repository's source says it gives (the file's head names the source lines):

| Plan | Systems | Cases after case 0 |
|---|---|---|
| `nt5` | 2000, XP | `fine` (mode 2, the finer timer on): N1; `fine-i7`, `fine-i8` (and injection 7 or 8): N3's 7 and 8 on XP, and on 2000 |
| `nt6a` | 7 (Vista) | `m0-i7`, `m0-i8`, `m0-i9` (mode 0, the message): N3's 7, 8 and 9 for the message; `m2-fine`, `m2-i7`, `m2-i8`, `m2-i9` (mode 2, the finer timer on): the same for the timer |
| `nt6b` | 7 (Vista) | `m0-i1` to `m0-i6` and `m0-i10` (mode 0): N3's re-read of 1 to 6, and 10, no routine lookup, under which the driver's message and timer services are to stay accepted |

## The check

`run_hlpr.py check` reads each case's report from `logs\rep-<case>.txt` (the Tree lists nonzero counters only, so a counter not listed is 0), the start that read it (its `R CASE` line) and that start's port 0xE9 log, in which the test build writes its start decision (`M86 S`, `rdcu_hcd_msi86.c`, `HcdMsiTraceStart`); and holds the counters to the case's expectations: `IntrDelivery`, `IntrReason`, `Msi86State`, `Msi86Refusal`, `HlprMsiVerdict`, `HlprTimerVerdict`, `TmrSwitch`, `TmrSource`, `TmrDesired`, and for the timer's requests "paired" (at least one hold, each given back but one still held) or "none"; and the start's last `M86 S` record: present, its status 0, its mode the case's, its delivery and reason the expected ones (its helper field is not judged: on 2000 and XP the binding comes later, at the timer thread's look). A case with no `R CASE` line or no such record fails, as does a case whose stick was not written and compared or whose report holds no counter; a case with no report is NOT READ. `check.txt` and `check.json` hold the result.

## Running it

```
scripts\build-wdm.ps1 -Arch x86 -Flavour qemu
scripts\build-tree.ps1
tests\guests\rdcu-nt\build-rdcudev.cmd <MSVC 6.0 folder> <WDK 7.1 folder> <tool folder>
python tests\guests\hlpr\run_hlpr.py one --guest <2000|xp|vista|7> --base <image> --package <folder> --tool <tool folder> --tree <RDCUTR32.EXE> --work <work folder> --plan <nt5|nt6a|nt6b> [--name <name>] [--port <N>] [--qemu <exe>]
python tests\guests\hlpr\run_hlpr.py check --dir <work folder>\<name>
python tests\guests\hlpr\selftest.py
```

`--package` is a folder with `x86\rdcuxhci.inf`, `x86\rdcuxhci.sys` and `x86\rdcuhlpr.sys` of the `qemu` flavour, as `run_rdcu.py` takes it (`make-package.ps1` makes one; the 32-bit INF names no catalog, so the x86 folder needs none), and a `rdcutest.cer` beside it, which `run_rdcu.py` copies and only Vista and later read. The injections are the `qemu` flavour's alone. Everything takes its paths as arguments; nothing of a run is tracked.

## What it does not read

The update legs (an earlier package's helper loaded while a later one is installed), F6 text-mode Setup, Driver Verifier (N2), the 32-bit Vista image (offered, not read), the timer's effect on the clock (only that the requests were made and given back, from the driver's own counters), and the message's behaviour under load.
