# Windows 7 SP1 x86 standby grid proof in QEMU

Design [0127](../design/0127-standby-storage-reading.md). The LOCAL queue
used QEMU 11.1.0, the i440FX pc machine with PIIX4 S3 enabled, and the
shipped Windows and function-driver packages 0.1.1.0. Each reading used
a fresh overlay. The settings were UAS removable on, KeepBot 0 and
selective suspend 0.

- The prior standard-VGA reading, `sk-base3-w7-rmon-kb0-ss0`, installed
  the package. Windows listed VGAPNP.SYS as the S3 blocker and
  SetSuspendState returned error 50.
- `sk-base4-w7-rmon-kb0-ss0` staged QXL, kept standard VGA for the RDC
  install, and used QXL on the subsequent boots. Under WHPX with two
  virtual processors, QMP saw S3 and a return to running. The guest
  rebooted before PSLEEP reported completion. Windows System event
  1001 recorded bugcheck `0x0000005C (0x00002001, 0x00000001,
  0x00000002, 0x00000000)`. Kernel-Power event 41 recorded
  `SleepInProgress=true`.
- `sk-base4b-w7-rmon-kb0-ss0` forced TCG. A setup screenshot showed
  the mistyped setup command and the setup phase ended without its
  COM1 success marker. There was no S3 reading.
- `sk-base4c-w7-rmon-kb0-ss0` under WHPX with one virtual processor
  staged QXL successfully, installed the RDC package, and entered S3
  six seconds after requesting it. QMP woke it after 30 seconds.
  Windows returned to the desktop and the xHCI trace recorded a
  reset. This was a single emulator reading using PSLEEP from before
  `e04da10f`. The first retained reads each returned error 2 without a
  dialog, which already gave both handles their LOST grades. The two
  settled reads raised PSLEEP Wrong Volume dialogs. The operator sent
  Escape outside the rig after each screen dump showed the dialog
  (`rig-fix4c-wake.png` and `rig-fix4c-after-esc.png`). The settled
  reads returned errors 1235 and 1006. This reading needed operator
  input. PSLEEP reported exit 0 and a successful wake marker. The
  keyboard token, fresh BOT and UAS I/O, and BOT host readback passed.
  The mouse reading showed 110 changed pixels before sleep and no
  screen change after wake. The mouse is ungraded.

| UAS removable | KeepBot | Selective suspend | S3 and wake | xHCI reset | UAS old handle | BOT old handle | PRUN at wake and exit | Fresh I/O |
|---|---:|---:|---|---|---|---|---|---|
| on | 0 | 0 | PASS | PASS | LOST | LOST | alive, `0x0000000C` (held read failed) | PASS |

The driver ring recorded `resume.keep.port=00000308` for BOT and
`resume.keep.port=0000040B` for UAS. Both devices produced surprise
removal and removal records. This single reading counts for the grid row.
The remaining baseline jobs use a rebuilt PSLEEP that returns retained
volume errors directly to the probe log.

In a single emulator reading of `sk-base4-w7-rmoff-kb0-ss0`, installer
exit 3 meant a restart was required. The rig shut down and restarted
the guest. The RDC UAS binding passed, but the guest found no drive
with UASHOLD.BIN and stopped before S3. The fixed UAS image already
had one FAT16 partition and started with the same MBR disk signature
as the IDE setup disk and BOT stick. The retry gives the fixed UAS
image its own signature.

## Candidate package

The LOCAL queue ran the candidate payload with the rig at `f5997601`
on QEMU 11.1.0 under WHPX with one virtual processor. Each completed row
is a single emulator reading. In both rows QMP observed S3 six seconds
after the guest request and woke the guest after 30 seconds. PSLEEP
reported a clean return, the wake trace recorded xHCI reset, and fresh
BOT and UAS I/O passed.

| Job | UAS removable | KeepBot | Selective suspend | UAS old handle | BOT old handle | PRUN at wake and exit | Fresh I/O | Exit |
|---|---|---:|---:|---|---|---|---|---:|
| `sk-fix2-w7-rmon-kb0-ss0` | on | 0 | 0 | kept | LOST | alive, 0 | PASS | 0 |
| `sk-fix2-w7-rmon-kb0-ss1` | on | 0 | 1 | kept | LOST | alive, 0 | PASS | 0 |

The SS=0 row passed both retention expectations. The SS=1 row
recorded the same handle outcomes. It carried no retention assertions.

See the [standby storage grid](power-standby-storage-grid.md) for all
completed control and candidate legs and their package identities.
