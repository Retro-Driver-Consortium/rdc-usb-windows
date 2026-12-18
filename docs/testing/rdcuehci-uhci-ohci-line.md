# rdcuehci.sys: UHCI and OHCI controllers take the interrupt line by default

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

Issue 0097 (`../issues/0097-uhci-ohci-keep-running-in-dx.md`) and design record 0023, section 13.11. What changed: in automatic mode (`RdcUsbInterruptMode` 0) `rdcuehci.sys` prefers the interrupt line for UHCI and OHCI controllers, as it does for EHCI, and polls where no line is granted or connected; rdc-usb-core's UHCI and OHCI cores now suspend and resume (core request R8; rdc-usb-core design record 0110, host contract 0.42). All guest readings here are emulator readings: QEMU under TCG, each leg run once unless a row says otherwise.

## What was built and read on the build host

| | |
|---|---|
| rdc-usb-core | the branch `wt/uhciirq`, `src/wdm/ehci/core.commit` names its head |
| The host suites | `tests/run-host-tests.ps1 -Suite test_ehci` passed on x86 and amd64 (98,440,341 checks, 0 failures each). Its interrupt-mode cases expect the line for UHCI and OHCI in automatic mode and polling for mode 2 |
| The host power path | fixtures in `tests/host/test_ehci_power.h` drive the real suspend and wake path with the core's success answer for UHCI and OHCI: the handler is drained, delivery is restored after the saved PCI header and Bus Master Enable are checked, a failed restore retries after 100 ms, LOST, FAILED and GONE take their plans, and a failed lower D0 takes the gone path. Eleven altered copies of the host source were each caught |
| The core's suites | rdc-usb-core's UHCI and OHCI host suites read suspend and resume against register models (`docs/testing/uhci-ohci-suspend-resume.md` there): interrupt masks proven before the sleep gate, a failed mask, pre-PCI-2.3 UHCI with the mask at USBINTR and the PCI interrupt route, lost state, a gone controller, requests held through sleep, the done-list drain of OHCI |
| The build | `scripts/build-ehci.ps1` with the Windows 2000 DDK: both flavours, 0 compiler or linker warnings |
| The checks | `check-text`, `check-lists`, `check-ehci-inf`, `check-settings` |

## The guest rigs

- **Windows 95 and Windows NT 4.0, 3.51 (rdc-winwdm).** The class rig's storage case `msc-stick` (QEMU's `usb-storage` on a `piix3-usb-uhci` or a `pci-ohci`): the guest reads a known file, writes a file to the stick and reads it back, the host compares the stick's image with the file written, and on Windows 95 the stick is pulled and plugged again. The NT cases use the qemu flavour, whose log on port 0xE9 says `interrupt live` or `polled: RdcUsbInterruptMode` and counts the handler's claims. Windows 95 cannot load the qemu flavour (its `RtlAssert` import is not in WINWDM), so Windows 95 readings use the release flavour and the line is read from the command times.
- **Windows 2000 and XP.** The ICH9 EHCI with its three UHCI companions (`tests/guests/ehci`). `rdcuehci.inf` binds the EHCI alone there; the companions keep Windows' drivers.
- **Mode 2.** The same package with `RdcUsbInterruptMode` written as 2 by its INF.

## The readings

| Leg | Result |
|---|---|
| NT 4.0, UHCI, default | passed: `interrupt live` on both UHCI functions, 240 claims, 0 declines, 221 DPC polls by the interrupt; the guest read, wrote and read back the stick |
| NT 4.0, OHCI, default | passed: `interrupt live`, 225 claims, 0 declines; read, write and read back |
| NT 4.0, UHCI and OHCI, mode 2 | passed: `polled: RdcUsbInterruptMode`, 0 claims; read, write and read back |
| NT 4.0, UHCI, release flavour | passed |
| NT 3.51, UHCI and OHCI, default | every check passed but `late-disk-rescan`, with 293 and 252 claims, 0 declines. The same check fails in mode 2 and with the 0.1.8.0 candidate, so it is not a result of this change. The check's premise was wrong for NT 3.51 (Scsidisk's alias load finds the disk, and the rescan after it answers STATUS_NO_SUCH_DEVICE); the function drivers' rig now reads that order, and with rdcumsc from their 0.1.9.0 the NT 3.51 UHCI and OHCI legs pass every check |
| NT 3.1 | not read: the class rig has no storage case for NT 3.1 but a boot case, which needs the boot driver not in the package |
| 95 OSR2, UHCI, default and mode 2 | passed in both (release flavour): the 192 KiB write was read back equal on the host, the stick was pulled and plugged again, and its drive letter went and came back |
| 95 OSR2, OHCI | the drive does not appear (`ST BEAT DRIVE-x`) in the default, in mode 2 and with the 0.1.8.0 candidate; a limit of this rig and not of the change |
| XP first release, ICH9 EHCI with companions, default and poll-only | passed: `interrupt live` with claims and interrupt DPC polls; keyboard, stick write and read, host read-back equal |
| 2000 RTM, ICH9 EHCI with companions, default | passed: `interrupt live` with claims and interrupt DPC polls; keyboard, stick write and read, host read-back equal. The rig's 2000 SP3 base stops at its logon box in every start in this environment, so the 2000 RTM base was read |

### Speed against polled

Median time from a Bulk-Only command block to its status, from QEMU's `usb_msd_*` events (`-msg timestamp=on`). The NT 4.0 line rows are the final binary, 4.1 ms (OHCI, 82 commands) and 5.2 ms (UHCI, 93 commands):

| Leg | Line | Polled (mode 2) |
|---|---|---|
| NT 4.0, OHCI (both on one machine) | 4.0 ms (82 commands) | 30.0 ms (80 commands) |
| NT 4.0, UHCI | 5.5 ms (93 commands) | 29.6 ms (93 commands; the two legs ran on different machines) |
| 95 OSR2, UHCI (both on one loaded machine) | 48 ms median, 20.8 s for 213 commands | 71 ms median, 29.9 s for 214 commands |

Each leg above was run on the final `rdcuehci.sys` of the branch (NT 4.0 UHCI and OHCI default, NT 4.0 OHCI mode 2, NT 3.51 OHCI default, 95 OSR2 UHCI default, XP and 2000 RTM default, XP poll-only); the 95 OSR2 mode 2 reading, NT 3.51 UHCI and the speed pairs were read on earlier builds of the same branch whose difference from the final one is the host's resume path, which these legs do not reach. The queue logs are `guestq/logs/uhciirq-<leg>.log`: h40-uhci-line, h40-ohci-line, h40-ohci-poll, h351-ohci-line, h95-uhci-line, hehci-xp, hehci-xp-poll, hehci-2000 (final binary); nt40-*-r3, nt351-*-line-r3, nt351-*-base (the 0.1.8.0 candidate), w95-uhci-line, w95-uhci-poll, tb40-*, v95-uhci-* and base95-uhci (earlier builds).

## The final-build reruns and the standby reading

The core was re-pinned after the review fixes (isochronous descriptors use DelayInterrupt 6 so a cancelled stream hands off, UHCI makes no per-port suspend before Enter Global Suspend, a refused halt after a proven power stop answers OK, the failed-power halt drain sleeps on the host, OHCI's ED unlink writes no registers asleep and resume zeroes its current EDs; host's refused line enable falls back to polling). Every leg below ran on the final `rdcuehci.sys` of the branch (queue ids `uhciirq2-*`, logs `guestq/logs/uhciirq2-<leg>.log`).

| Leg | Result |
|---|---|
| NT 4.0, UHCI, default (`uhciirq2-h40-uhci-line-r2`) | passed: `interrupt live` on both UHCI functions, 292 claims, 0 declines; the guest read, wrote and read back the stick |
| NT 4.0, OHCI, default (`uhciirq2-h40-ohci-line-r2`) | passed: `interrupt live`, 228 claims, 0 declines; read, write and read back |
| 95 OSR2, UHCI, default, release flavour (`uhciirq2-h95-uhci-line-r2`) | passed: the 256 KiB write was read back equal on the host, the stick was pulled and plugged again, its drive letter went and came back |
| XP SP3, PIIX3 UHCI, standby (`uhciirq2-sleep-xp-uhci`) | passed (20 checks), see below |
| XP SP3, PCI OHCI, standby (`uhciirq2-sleep-xp-ohci`) | passed (21 checks), see below |

The NT 4.0 legs ran with the host pair (`WDMHOST.SYS`, `HOSTCTL.EXE`) of rdc-winwdm 1.2, because the 1.3 pair with the final qemu image does not fit the rig's floppy.

**Standby.** `tests/guests/ehci/run_sleep.py` (its README section): Windows XP SP3 (ACPI HAL, QXL, one processor) on QEMU's pc machine with `-global PIIX4_PM.disable_s3=0` under WHPX; the qemu flavour bound by a test INF to the PIIX3 UHCI or, in the second leg, to a PCI OHCI (with `RdcUsbOhciOutPackets` 32 in that test INF, for QEMU's OHCI OUT limit); a Bulk-Only stick on that controller. The guest writes and reads a file, enters standby, the host sees QEMU suspended, waits 30 s and sends QMP `system_wakeup`; the guest reads the earlier file, writes and reads a second file; the host compares both with the stick's image. Both legs: `interrupt live` before the sleep; the controller and the stick are started with problem 0 before and after; `rdcuehci` running; no failure stop. At the wake the core answered that the controller's state was lost (`USB_ERR_LOST`), so the driver started it again and enumerated the stick again: these readings are the restart path of a standby. The retained suspend and resume of the cores, with the registers kept, is read in the host suites only. TCG did not complete a standby in this guest (the guest never reported after the wake), so the legs run on WHPX on this machine only.

**Isochronous stream.** On UHCI, in an earlier run of the same rig with `PLAYUSB.EXE`, Windows' `usbaudio.sys` played a tone to QEMU's `usb-audio` through the controller and the guest closed the stream before the standby; the host's capture held 950,345 nonzero PCM bytes (QEMU leaves the WAV length fields at zero, so the host reads the data directly), and the standby, the stick read and the write after it passed. The queued legs omit the audio device. No isochronous stream was read on OHCI.

## Not read

- **A suspend and resume that keeps the controller state.** The standby readings above ended in the lost-state restart. A stop and start of the controller in a lower power state on NT 3.1 to 4.0 and 95 was not read (no rig makes a device power transition there); those paths are read in the host suites above and in the core's.
- **An interrupt line held asserted.** The core's watchdog and the host's silent-line and storm checks are read in the host suites; no guest held a line.
- **Windows 98 SE and Me.** `rdcuehci.inf` does not bind a UHCI or OHCI controller there.
- **Real hardware.** Nothing here was read on a machine.
