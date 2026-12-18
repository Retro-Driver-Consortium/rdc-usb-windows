# UAS per-command cost, candidate guest readings

Design record [0268](../design/0268-uas-per-command-cost.md) section 6 and
rdc-usb-function-drivers design record 0104 section 5 ask for guest readings
of two candidate packages. Every reading here is an emulator reading (QEMU
with a model of the UAS device behind a model xHCI) and, unless it says
otherwise, a single one. Nothing here is a real-machine reading; the real
laptop reading belongs to the user pack at the end.

## Candidates

| Candidate | xHCI map pump default | Built from |
| --- | --- | --- |
| P0 | off (`RdcUsbXhciUasMapPump` 0 in the xHCI INFs) | this repository's `wt/uasfast3` at `b707d95c1` and rdc-usb-function-drivers `wt/uasfast3` at `2ede8da8` |
| P1 | on (1 in the four xHCI INFs) | the same files; only seven INF initializers and the regenerated inventory differ |

The packages are the unsigned 98-up release layout with the 0.1.8.0 package
as the base. P0 ZIP SHA-256 `fbc2742549192ca950f54f48e9f94c5209ae14f939e3d84d188ed2280eed768b`,
P1 ZIP SHA-256 `be3d2f93eecba6782bfddc595cac41e900440686938a1d5dfa65c7294e3dd22c`.
The 98 SE legs run the rig in `tests/guests/stress` (single CPU, TCG,
qemu-xhci, the UAS disk behind the hub, Safely Remove and forced detach
by QEMU).

## Verdicts

| Reading | P0 | P1 |
| --- | --- | --- |
| 98 SE, xHCI, hot-plug, Bulk-Only and UAS copy and compare, Safely Remove, Tree report and quick save, controller restart | Pass | Pass on the rerun (see below) |
| 98 SE, 30-minute UAS and Bulk-Only load, forced UAS detach, replug, compare | UAS half read twice: load, forced detach, interrupted I/O, replug and compare pass. The Bulk-Only half stopped at the text-mode box of [issue 0103](../issues/0103-w98se-bulk-only-load-error-reading-disk-at-flush.md) both times | Pass, every check, positive inline retirements |
| 98 SE, the same load with Safely Remove before the UAS detach | UAS half read: pass. Bulk-Only half stopped at the issue 0103 box (one rerun was lost to a dropped connection to the remote machine and not repeated) | UAS half read twice: pass. Bulk-Only half stopped at the issue 0103 box both times |
| 98 SE, stalled device (record 0104 section 5) | Fail as read: the copy did not return, as on the 0.1.8.0 baseline; a rig fault, the rig's Retry never reached DOS's question (see the stalled-device reading) | Fail as read: the same, as the baseline, and the same rig fault |
| 98 SE standby with the mounted UAS disk | Not read: QEMU never suspended, see below | Not read: QEMU never suspended, see below |
| XP, xHCI, hot-plug, copy and compare, Safely Remove, Tree report and quick save, controller restart | Pass | Pass |
| XP, 30-minute UAS and Bulk-Only load | Pass | Pass |
| XP, the inbox EHCI stack with the UAS disk (foreign-stack policy) | Pass | Pass on every check that applies (the pump-counter check has nothing to read: the disk is on Windows' own EHCI stack, not the xHCI driver) |
| ME, surprise removal of the UAS disk | Pass on the rerun | Pass on the rerun |
| ME standby with the mounted UAS disk | Not read: QEMU never suspended, see below | Not read: QEMU never suspended, see below |
| XP standby with the mounted UAS disk (S3, QXL display, one virtual processor) | Pass, every check | Pass, every check |
| 2000, non-ACPI profile with the UAS disk (UAS binding and a fresh read; standby and hibernation are not served on this profile) | Pass, every check (box 3) | Pass, every check |

"Not read" means a reading was run and could not read its subject; it is not a
pass. Every reading here is single.

## What was read and what each failure was

- **P1, 98 SE, xHCI.** The first run ended with the system's own fatal
  exception 0E in a ring-3 application (`0177:BFF86EBD`) about 20 s into the
  measured boot, before any step. The rig counts any such screen as a guest
  fault, so that run is incomplete, not a driver reading. The rerun passed
  all nine checks. Its pump-counter check first read incomplete because the
  judge looked for `inline retirements=` while the Tree prints
  `inline retirements N`; the judge was corrected and the same evidence reads
  pass with positive inline retirements. The Tree's `MapDoneDpc runs N` line
  was missed for the same reason by the guest filter and is now kept.
- **Forced detach receipt (98se-load).** Both candidates first failed with
  "forced detach did not interrupt I/O". The load tool reported its errors
  (22 and 1) as the interruption should, but the guest compared the receipt
  word without removing its CR and LF. The same failure is in the 0.1.8.0
  gate evidence, and the gate rig of the 0.1.9.0 line already carries the
  fix. After taking those fixes the P1 leg passed; the P0 leg's UAS half
  passed and its Bulk-Only half hit issue 0103.
- **Safely Remove on a blanked screen (98se-load-clean).** The first P1 run
  waited 490 s for the Tree's eject dialog: after the 30-minute load
  Windows 98 SE had blanked the monitor. The gate rig's wake before the
  dialog read is in the rerun.
- **Issue 0103.** Both candidates stopped at the same "Error Reading Disk in
  Drive F:" message in the Bulk-Only step after the UAS half had passed, in
  the load and clean legs (P1 load passed the same step). It is the open
  issue 0103, first seen on 0.1.8.0; nothing here shows it is caused by the
  candidates, nor that it is not.
- **Remote standby.** Both 98 SE standby jobs placed on the remote machine
  failed in 5 s with "QEMU exited at start" and an empty message, before any
  guest ran. They are a rig fault and were resubmitted on this machine.
- **Missing XP base.** Several XP jobs found `winxp-base.qcow2` absent from
  the shared bases folder (an earlier copy remained under another run
  folder; its SHA-256 matched the pinned value and it was copied back).
  Those jobs were resubmitted.

- **XP, pump counters.** The first P1 XP runs (xHCI and load) passed every
  check but one that the old judge could not confirm: the counters were in
  the serial log as `inline retirements 647` and `998093`, and the judge
  wanted the `=` form. Both candidates were then read again with the
  corrected judge (box 3) and pass, every check.
- **ME, surprise removal.** The first runs, on both candidates and on two
  machines, stopped in the setup boot with "key refused: Run no longer holds
  the focus": the Windows ME Run box's AutoComplete list covered part of its
  caption and the keyguard read that as a different window. The keyguard now
  accepts that frame and still refuses a changed caption, the desktop and the
  hardware wizard. P1 then passed; P0 stopped once at the known ME shut down
  stop of [issue 0031](../issues/0031-me-shut-down-stops-at-black-text-screen.md)
  and passed on the next run.
- **9x standby.** Windows 98 SE and ME standby with the mounted UAS disk
  could not be read in this emulator. The guest's standby call returned
  12 to 14 s after the host handled the request while QEMU's status stayed
  running: the guests ask for the ACPI sleep state S1, which QEMU's PIIX4
  power management does not enter (only S3 is wired to a suspend). The UAS
  disk read before and after the call and stayed mounted, and ME passed
  every other check, but the reading's own check that the system slept and
  woke cannot pass, so it is "not read" and not a driver result. The 98 SE
  run was also held back by its keyguard (a minimised batch window of the
  rig's own on the taskbar differs from the desktop template).
- **2000, power.** The leg stopped at its install boot until three rig
  faults were fixed: the install step exited 4 ("still installing
  something after a minute") because Windows 2000's own "System Settings
  Change, restart now?" box on the plain desktop was never answered, and the
  keyguard did not recognise the 2000 desktops at 1024 by 768 once the
  tray and clock differed. With the box answered No the leg ran through on
  both candidates: `UAS0001` bound to `rdcuas`, a fresh read of the UAS disk,
  and every other check. The leg runs on the non-ACPI 2000 profile, where
  the rig takes no sleep: standby and hibernation are not read for 2000.
- **Rig faults found and fixed on the way** (all in this repository's guest
  rigs): the 9x and power legs started QEMU without its BIOS folder
  ("could not load PC BIOS"); the power stage pinned a base hash with a
  dropped substring; the 2000 setup boot opens the setup disk in an Explorer
  window and then asks to restart later, and shows a "D:\ is not accessible"
  box at the first mount, none of which the 1024 by 768 keyguard knew; XP
  standby needs the QXL display and a QEMU that has it, which the model QEMU
  does not. The power legs on the remote machine stopped at "QEMU exited at start" with
  no message: the model QEMU there ends with 0xC0000135 (a DLL not found) in
  the guest queue's session, which the stress legs avoid by using the other
  model QEMU; the power rig now does the same there. The 98 SE and ME
  standby legs and the XP leg ran on this machine.

## Stalled-device reading (record 0104 section 5)

Rig: leg `98se-uas-stall`. The UAS disk idles 45 s so the one-shot watchdog
expires. The host then limits the disk's block backend to 1500 bytes a
second for reads, the guest copies a 192 KiB file it has not read before,
and after 120 s the host lifts the limit. QEMU cannot cancel a throttled
request, so its main loop waits for the read the driver cancelled; the
rig's QMP calls retry through that wait. After the release the guest answers
the DOS "Abort, Retry, Fail" question with Retry, and the disk is read back
and compared (after a replug if it does not answer).

Rig: leg `98se-uas-stall`, and `98se-bot-stall` as a control with the
Bulk-Only disk on the same SuperSpeed port. The DOS box that copies the file
now uses the real console (`ctty con`), runs full screen, and the host reads
its text page, so the rig sees the question and checks that each key it
sends is echoed.

- What happens: the driver answers the held read with a time-out (status 1E)
  about 20 s after it was issued and the requests behind it the same way,
  and resets the device. DOS asks "General failure reading drive F, Abort,
  Retry, Fail?". Once the host has lifted the limit, one Retry finishes the
  copy ("1 file(s) copied"), and the disk is then copied to and compared
  directly, with no replug or restart.
- Readings (emulator): the 0.1.9.0 drivers six times, the 0.1.8.0 drivers
  three times, the Bulk-Only control twice: the same in every run. Three
  control runs of the same sequence without the limit raised no question.
- The earlier readings in which the copy never returned were a rig fault:
  the DOS box had inherited a null input and a file as its output from the
  rig's helper, so the question went to that file and no key could answer
  it.
- Not explained: in one of the six 0.1.9.0 runs, after the copy and its
  direct write had finished, the next hidden DOS box the rig started did not
  return. No disk request was outstanding and the driver had none in hand;
  no thread was found waiting in the file system or the I/O Supervisor. It
  did not recur in the other runs.
- No real machine was read.

## Pack smoke test (the user's P14s pack)

The pack `RDCUAS-speedtest-v3.zip` (SHA-256
`0aba90039c09f0715820e7e2e8622e2d95754f406a26d5829022043f0a25006e`) was
followed step by step on a Windows 98 SE guest with 0.1.8.0 installed, the
UAS disk on the model xHCI: copy of the folder to `C:\RDCUAS`, each `.REG`
imported through the shell (confirmation, then the "successfully entered"
box), the swap from the "Command prompt only" start menu entry, a copy to
the UAS drive, a copy back and `FC /B`, `SAVE.BAT` and the Tree report, and
the restore with `SWAP O`.

- `SWAP O` and `SWAP T` ran from the command prompt and copied the files
  with no overwrite question. The O, T, TP, TC and TPC variants each booted
  to the desktop and compared a 3 MiB copy with no differences. `SAVE TC`
  and `SAVE TPC` wrote the `-UAS.REG` and `-HCD.REG` files and the Tree
  report wrote `-TREE.TXT` (82 KB). Restoring O after TPC booted and
  compared again.
- Not read: CrystalDiskMark and its speeds, the Safely Remove step 10 and
  the replug of step 11.
- Emulator accommodations, not pack faults: the guest's startup menu would
  not take F8, so `BootMenu=1` was added to the guest's `MSDOS.SYS` and the
  entry chosen with its number; a Windows restart hangs at the startup menu
  in this emulator, so each restart was a power cycle after a Windows shut
  down.
- No step or script of the pack needed a change, so its name and SHA-256
  stay as above.
