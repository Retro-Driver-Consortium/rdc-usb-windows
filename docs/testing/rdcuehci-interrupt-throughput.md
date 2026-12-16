# rdcuehci.sys: Bulk-Only throughput, polled and with the interrupt

Issue 0095 (`../issues/0095-w98se-ehci-bulk-only-throughput.md`) and design record 0023, section 13. All readings here are emulator readings: QEMU under TCG on the second test machine. Each section gives the number of runs of its legs.

## How it was read

- **The legs.** The stress suite's legs (`tests/guests/stress`): 98se-ehci and xp-ehci on QEMU's `usb-ehci` with a USB 2.0 hub, and 98se-xhci and xp-xhci on `qemu-xhci`. The candidate's console Setup installs the drivers, and the rig copies 3 MiB to the sticks, reads it back, and reads 2 MiB from the seed disk.
- **The trace.** On the measured boot, QEMU's `usb_msd_cmd_submit`, `usb_msd_data_in`, `usb_msd_data_out`, `usb_msd_send_status` and `usb_msd_cmd_complete` events are written to `msd-trace-<boot>.log` with `-msg timestamp=on`, so each line has its host time in microseconds.
- **The reading.** `tests/guests/stress/msd_timing.py` reads the trace. It counts commands of 4096 bytes or more, by direction, and reports:
  - the median time from the command block (CBW) to the first data;
  - the median time from the last data to the status (CSW);
  - the median time from the status to the next command;
  - the throughput as bytes over the summed command times.
- **Two limits.** The guest's clock under TCG is coarse, so the times come in steps of about 1 ms. The rates are those of an emulated stick, not of a real one. They compare drivers on one machine; they are not a stick's speed.

## Before: the release candidate, polled

The candidate is `rdc-usb-windows-0.1.8.0.zip`, SHA-256 `58bd8021129261d3f3cfc261f83e02884fa3bb953044e44f3159b49267db8d4a`, built from `a7d8cdd8`. Each of the four legs was run once, so each reading is single. Every leg passed its required checks. On the 98 SE legs the first measured boot's trace is empty, and the copy ran in the leg's retry boot.

| Leg | Trace (SHA-256) | Commands | CBW to data, median | Data to CSW, median | CSW to next CBW, median | Per command, median (read / write) | Read | Write |
|---|---|---|---|---|---|---|---|---|
| 98se-ehci | `msd-trace-stress-retry.log` (`3e9e6638...03ad`) | 770 | 12.3 ms (read), 13.0 ms (write) | 13.0 ms | 21.5 ms (read), 13.0 ms (write) | 32.8 / 26.0 ms | 1.25 MB/s | 0.32 MB/s |
| xp-ehci | `msd-trace-stress.log` (`a7a7bb07...b0f9`) | 927 | 14.5 ms, 14.0 ms | 14.5 ms, 17.0 ms | 15.5 ms | 31.1 / 30.3 ms | 0.37 MB/s | 2.00 MB/s |
| 98se-xhci | `msd-trace-stress-retry.log` (`7a50c5af...8818`) | 1109 | | | 10.0 ms (read), 0 ms (write) | 1.0 / 1.0 ms | 34.5 MB/s | 13.4 MB/s |
| xp-xhci | `msd-trace-stress.log` (`2e2768c1...8866`) | 1845 | | | 1.0 ms (read), 3.0 ms (write) | 1.0 / 2.0 ms | 6.1 MB/s | 39.6 MB/s |

**What it shows.** On the EHCI driver each phase of a Bulk-Only command waits about one poll period of the worker (10 ms, read as 12 to 17 ms in the guest). Each command takes about 30 ms. That is the 31 ms per 4 KB command of the field report, on 98 SE and on XP alike. On the xHCI driver, which takes its interrupt, a command takes about 1 ms.

## After: the interrupt, first image

The image is built from `a7351bbc0` (design record 0023, section 13, first form).

- **The candidate.** `rdc-usb-windows-0.1.8.0.zip`, SHA-256 `67c234dc2b46ad6e1c9ebcb7fc2fdff3ba3216a9339bc8a172948aca3a94c63d`, unsigned. Its release-flavour `rdcuehci.sys` has SHA-256 `a3c359aa218780fc9bd0882a994e6091b4705b4e577412fd37e4c0db91c873f9`.
- **The image's two faults.** It connects the line only after `RdcuCtlStart` returns. The cores switch delivery on inside the start, so the first form had a window with no handler; later changes close it. Its UHCI port services take a spin lock that interrupt level does not allow; later changes remove it. So these readings show the speed of interrupt delivery, not the final code.
- **How the trace is read.** The trace and the reading are as above. "Phase" is the median of the CBW-to-data and data-to-CSW times.

| Leg | Machine | Phase | Per command (read / write) | Read | Write | Rig |
|---|---|---|---|---|---|---|
| 98se-ehci | `usb-ehci`, USB 2.0 hub | 1-2 ms | 4 / 3 ms | 9.7 MB/s | 2.4 MB/s | all required checks passed |
| xp-ehci | `usb-ehci`, USB 2.0 hub | 1 ms | 3 / 2 ms | 3.4 MB/s | 23.1 MB/s | all required checks passed |
| 98 SE, ICH9 | EHCI with three UHCI companions, the line shared | 1 ms | 4 / 3 ms | 9.9 MB/s | 2.6 MB/s | all required checks passed |
| 2000 SP3, ICH9 | 16 MiB copy | 1 ms | 3 / 2 ms | 11.6 MB/s | 25.9 MB/s | every row passed but the log row, not read in the release flavour |
| XP first release, ICH9 | 16 MiB copy | 1 ms | 3 / 2 ms | 11.3 MB/s | 31.1 MB/s | as 2000 |
| XP first release, ICH9, `RdcUsbUseInterrupts` 0 | 16 MiB copy | 13-17 ms | 30 / 31 ms | 1.0 MB/s | 2.1 MB/s | copy and checks passed; the fallback row needs the qemu flavour's log |
| 95 OSR2, ICH9 EHCI, rdc-winwdm | 192 KiB copy | 2-4 ms | 5 / 7 ms | 0.75 MB/s | 1.3 MB/s | passed |
| 95 OSR2, UHCI, rdc-winwdm | 192 KiB copy, full speed | 2-3 ms | 12 / 22 ms | 0.34 MB/s | 0.38 MB/s | passed |
| NT 4.0, ICH9 EHCI behind a USB 2.0 hub, rdc-winwdm | | 2 ms | 3 / 5 ms | 1.2 MB/s | 11.2 MB/s | passed |
| NT 4.0, OHCI, rdc-winwdm | 16 KiB copy | 1 ms | 3 ms (read) | 1.6 MB/s | | passed |
| ME, ICH9 | | | | | | **failed twice**: fatal exception 0E (`0177:BFF7B018`, then `0177:BFF775DD`) in the third start, the first with this driver bound; the same leg on the polled 0.1.8.0 candidate passed once |

- **The xHCI comparison legs.** 98se-xhci and xp-xhci passed.
- **What it shows.**
  - With the line connected, each phase of a Bulk-Only command takes 1 to 4 ms, against 12 to 17 ms polled. That holds on EHCI on 98 SE, 2000 and XP, and under rdc-winwdm on 95 and NT 4.0 on EHCI, UHCI and OHCI.
  - On the same machine and system, XP on ICH9 took 1 ms a phase with the interrupt and 13 to 17 ms with `RdcUsbUseInterrupts` 0. That pair is the reading that the line, not the poll, collected the completions.
- **ME is not read as working.** Its fault is under investigation, and ME's default is polled until it is explained (design record 0023, section 13.11).
- **Single readings.** Each leg was run once, except ME's failed leg, which was run twice.

## Delivery read from the driver's log

The release flavour logs nothing, so it cannot show that the handler, and not a poll, collected the completions. The qemu flavour of the image built from `43bdc4c35` logs its handler's claims and the DPC's polls by source. Its SHA-256 is `9c7ae237f15f2a322f2e513f4d40361d822dac2611821bba66ceaded582b7566`. It was installed through the wizards, because Setup takes release drivers alone.

| Leg | Claims at the end | DPC polls by the interrupt | Phase | Read | Write | Rig |
|---|---|---|---|---|---|---|
| XP first release, ICH9, 16 MiB copy | 1583 | 1569 | 1 ms | 11.2 MB/s | 25.5 MB/s | every row passed |
| ME, ICH9 | 1075 (the use start; none in the start with no USB device) | 1063 | 1-2 ms | 1.4 MB/s | 10.5 MB/s | every row passed |

- **The interrupt is delivered on ME too.** On the same machine the polled 0.1.8.0 candidate took 13 to 14 ms a phase.
- **ME's log also shows a long-held gate.** It counts 7518 times the timer's poll found the gate held, from a worker pass that did not end for a long stretch.
- **ME's fault.** The release flavour of the same sources faulted on ME's first start with it bound, in three of three runs: fatal exception 0E, `0177:BFF7B018` twice and `0177:BFF775DD` once. The qemu flavour did not. The cause is not known.
- **Single readings.** Each of the two qemu-flavour readings in the table was run once.

## The release package: the interrupt and ME's start

The release package built from `62ceca83c`, with `rdcuehci.sys` built against rdc-usb-core 0.1.6.0's code (`a4f67ac8`; the branch now names the 0.1.6.0 release commit `9c407d0c`, the same code). The ZIP's SHA-256 begins `60fc1155`; the release `rdcuehci.sys` begins `c89b3178`. With the default setting, EHCI prefers the interrupt line on every system here, ME included, wherever the line is granted and its connection succeeds (design record 0023, section 13.11). On Windows 95, 98 SE and ME the controller's take-over waits until the VMM reports SYSSTATE_KERNEL32INITED or later, the end of Win32's bootstrap, with the driver quiet until then (design record 0081, section 7; issue 0021). These release-flavour readings measure transfer timing and, on ME, the rig's functional rows; the direct reading of interrupt claims is from the earlier instrumented image ("Delivery read from the driver's log", above).

| Leg | Runs | Phase, median | Per command, median (read / write) | Read | Write | Rig |
|---|---|---|---|---|---|---|
| 98se-ehci | 1 | about 1-2 ms | 4 / 3 ms | 9.33 MB/s | 2.42 MB/s | every required check passed; the trace is the rig's retried stress boot (`msd-trace-stress-retry.log`) |
| xp-ehci | 1 | about 1 ms | 3 / 2 ms | 3.36 MB/s | 29.1 MB/s | every required check passed |
| 98 SE, ICH9 | 2 | | | | | every required check passed in both |
| ME, ICH9 | 10 | | | | | every applicable row passed in all ten (the driver-log row does not apply to the release flavour): install, start, the stick found, written and read back, and the use start ended; no fault |

- **Against the polled package.** The same legs on the polled 0.1.8.0 candidate (above, "Before") read 1.25 / 0.32 MB/s on 98 SE and 0.37 / 2.00 MB/s on XP, with about 30 ms a command.
- **ME's start.** The package's configured take-over boundary is SYSSTATE_KERNEL32INITED or later, with the driver quiet until then, and ME in automatic mode prefers the interrupt line when Windows grants one and the connection succeeds. No fault was observed in the ten default-mode ME ICH9 runs; these runs did not read interrupt claims or the VMM state at take-over. With the earlier boundary, the release flavour faulted in three of three runs (above) and the instrumented images in six of twenty (issue 0021).
- **The earlier sections** record the state before these changes: the "After" table's ME row and the notes on ME's fault and its polled default are superseded by this section.
