# xHCI standby storage control and candidate readings

Design records [0127](../design/0127-standby-storage-reading.md) and
[0128](../design/0128-standby-storage-default.md). Each completed S3 row
is a single emulator reading on a fresh overlay under QEMU 11.1.0 with
the i440FX pc machine, QXL, WHPX and one virtual processor. The
[Windows 7](power-standby-7.md) and [XP](power-standby-xp-qxl.md)
records describe the rig bring-up.

## Package identity

The package column in each table identifies all three SHA-256 values
for that leg. The inventory hash is over the exact bytes of
`PKG-SHA256.txt`. All 37 listed files matched for each standby leg.
The driver hashes identify the payload staged for the guest. The
readings did not hash the files after installation. The x86 NT and
98 SE/ME copies of each listed driver have the same hash within a
package. The control uses the Windows 0.1.1.0 release (`b22e5a7c`).
The candidate xHCI driver was built from Windows commit `8eba54a6`
against core `6ecc0447`. The final branch pins the combined core
`a11ef73e`.

| Package | Inventory SHA-256 | `rdcuxhci.sys` SHA-256 | `rdcuas.sys` SHA-256 |
|---|---|---|---|
| Control (0.1.1.0) | `72f8de76f6190781631d95171a521ac8eee7d513da2373bd56a9b357dc26eb3c` | `f3c856b676dad5c5157e843b2d894409d72005e17fbb164f17bdcd6f811da785` | `69341399c1b6d8754ab51007d8c1fb58d4e86f4043d7ef6dfb1d4235a9579212` |
| Candidate | `b0cb4fe99350c571fb86439329451be17dc79fe346a0c549126aa302d5b2b8c8` | `148ee0e0ac10d35f71b8535482b1cbb053624482ef8f66d15426bdefab3ae9b8` | `53445e077059e715170cd7c87dff817ec7112e91f38f5070b02689f748e98611` |

## Windows 7 SP1 x86 and Windows XP SP3 x86

All 19 legs entered S3, woke, showed an xHCI reset and passed fresh I/O
and host readback. LOST refers to the handle opened before S3. KeepBot
is `RdcUsbResumeKeepBot`; SS is `RdcUsbSelectiveSuspend`. The two XP
legs explicitly set KeepBot to 2 and use only the Bulk-Only storage
fixture, so their UAS driver hash identifies the packaged file.

| Leg | Package | Rig commit | UAS removable | KeepBot | SS | UAS old handle | Bulk-Only old handle | PRUN at wake and exit |
|---|---|---|---|---|---|---|---|---|
| `sk-base4c-w7-rmon-kb0-ss0` | Control (0.1.1.0) | `104ac89d1` | on | 0 | 0 | LOST | LOST | alive, `0x0000000C` |
| `sk-base4-w7-rmon-kb0-ss1` | Control (0.1.1.0) | `e04da10f9` | on | 0 | 1 | LOST | LOST | alive, `0x0000000C` |
| `sk-base4-w7-rmon-kb2-ss0` | Control (0.1.1.0) | `e04da10f9` | on | 2 | 0 | LOST | LOST | alive, `0x0000000C` |
| `sk-base4-w7-rmon-kb2-ss1` | Control (0.1.1.0) | `e04da10f9` | on | 2 | 1 | LOST | LOST | alive, `0x0000000C` |
| `sk-base5-w7-rmoff-kb0-ss0` | Control (0.1.1.0) | `95b2cef51` | off | 0 | 0 | kept | LOST | alive, `0` |
| `sk-base5-w7-rmoff-kb0-ss1` | Control (0.1.1.0) | `95b2cef51` | off | 0 | 1 | kept | LOST | alive, `0` |
| `sk-base5-w7-rmoff-kb2-ss0` | Control (0.1.1.0) | `95b2cef51` | off | 2 | 0 | kept | LOST | alive, `0` |
| `sk-base5-w7-rmoff-kb2-ss1` | Control (0.1.1.0) | `95b2cef51` | off | 2 | 1 | kept | LOST | alive, `0` |
| `sk-base-xp3-standby-keep` | Control (0.1.1.0) | `8385d3c69` | n/a | 2 | not varied | n/a | LOST | n/a |
| `sk-fix2-w7-rmon-kb0-ss0` | Candidate | `f5997601f` | on | 0 | 0 | kept | LOST | alive, `0` |
| `sk-fix2-w7-rmon-kb0-ss1` | Candidate | `f5997601f` | on | 0 | 1 | kept | LOST | alive, `0` |
| `sk-fix2-w7-rmon-kb2-ss0` | Candidate | `f5997601f` | on | 2 | 0 | kept | kept | alive, `0` |
| `sk-fix2-w7-rmon-kb2-ss1` | Candidate | `f5997601f` | on | 2 | 1 | kept | LOST | alive, `0` |
| `sk-fix2-w7-rmon-kbabs-ss0` | Candidate | `f5997601f` | on | absent | 0 | kept | kept | alive, `0` |
| `sk-fix3-w7-rmoff-kb0-ss0` | Candidate | `95b2cef51` | off | 0 | 0 | kept | LOST | alive, `0` |
| `sk-fix3-w7-rmoff-kb0-ss1` | Candidate | `95b2cef51` | off | 0 | 1 | kept | LOST | alive, `0` |
| `sk-fix3-w7-rmoff-kb2-ss0` | Candidate | `95b2cef51` | off | 2 | 0 | kept | kept | alive, `0` |
| `sk-fix3-w7-rmoff-kb2-ss1` | Candidate | `95b2cef51` | off | 2 | 1 | kept | LOST | alive, `0` |
| `sk-fix2-xp-standby-keep` | Candidate | `8385d3c69` | n/a | 2 | not varied | n/a | kept | n/a |

In the control, every removable UAS leg lost its old handle and PRUN
reported held-read failure. Fixed UAS kept its old handle. The candidate
kept the UAS handle and PRUN exited cleanly in every Windows 7 leg.

The control Bulk-Only stick lost its old handle in every row. On the
candidate it kept the handle with KeepBot 2 and SS 0, and in the
removable-UAS row with KeepBot absent and SS 0. With KeepBot 2 and SS 1,
the old Bulk-Only handle was lost for both UAS configurations. The
wake ring shows removal of the old Bulk-Only device and fresh I/O
succeeded, so Windows found the stick again. The ring reports keep
refusal 2 (FAULTED) for the stick in those rows. SS 1 is the
configured policy; these readings do not isolate the refusal to an
observed selective-suspend state. On XP, the control lost the
Bulk-Only handle and the candidate kept it.

## Windows 98 SE sanity matrix

Each row is a single emulator reading on the stock
`w98se-nonusb.qcow2` base, with rig commit `95d76466` and QEMU
11.1.0 using the i440FX pc machine under TCG. The package identities
above apply to the 98 SE/ME payload. The Bulk-Only fixture offered no
UAS setting, so `rdcuas.sys` identifies the packaged file only.

| Leg | Package | xHCI driver file, keyboard and audio checks | Bulk-Only stick | Matrix exit |
|---|---|---|---|---|
| `sk-ctl-98se-matrix` | Control (0.1.1.0) | PASS | Code 28, no drive letter, 12 read/write failures | 2 |
| `sk-fix1b-98se-matrix` | Candidate | PASS | Code 28, no drive letter, 12 read/write failures | 2 |

The installer log showed that the base had no NUSB storage stack and
neither package carried `rdcumsc.sys` or `rdcumsio.pdr`. The identical
result is a rig gap. Bulk-Only keep remains unread on this setup.

## xHCI98 cross-check

- Product keep. xHCI98: same gap. A removable UAS LUN with a medium blocks a quiet declaration, Bulk-Only keep defaults off except on Windows 2000 for hibernation, and a successful restore leaves the keep path disarmed (`src/uas/uas_iu.c:908-916`, `src/uas/uas_xport.c:3848-3852`, `src/xhci_bot.h:226-233`, `src/hcd_power.c:215-221`).
- Windows 7 and XP S3 in QEMU. xHCI98: same gap (never reached S3 on 7/XP; QXL plus one vCPU is new here) (`runs/run-36.md:1165`, `runs/run-36.md:3647`, `runs/run-42.md:333-336`, `runs/run-48.md:8635`).
- Activation and lost clicks. xHCI98: handled by a fixed `-rtc` date and PS/2 input. This rig keeps the existing guest clock and PS/2 input available during installation. It closes the foreground Optional update delivery popup to uncover the unsigned-driver publisher prompt on the existing base (`docs/contributing/build-and-test.md:10135-10137`, `scripts/vm-matrix/lib/legvm.ps1:91-127`, `scripts/vm-matrix/lib/leghost.ps1:251-289`).
- Duplicate disk signature. xHCI98: handled by `diskpart online` by hand. This rig sets a distinct MBR signature on the fixed UAS image (`runs/run-28.md:345-349`).
- Windows 98 SE stick with no drive letter. xHCI98: same cause class (missing NUSB USBSTOR yields Code 28) (`docs/using/release-notes.md:533-549`).
