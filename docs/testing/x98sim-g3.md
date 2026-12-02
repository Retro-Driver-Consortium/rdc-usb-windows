# G3 emulator readings for audio, Setup, port switching and PCI routing

The reference source is xHCI98 commit 044021d0178de83f8c6b0818bc3aa1ecc10cc2f5.
Each result below is a single emulator reading or attempt.

## XL.12, interior isochronous Stop

The XP SP3 x86 leg plays two tones around an interior Stop on TRB 2.
It requires a counted interior completion, zero malformed refusals,
no added audio-slot xfer.unmatched and recovery within 60 s. Not read.
The bx and gx b2 attempts hit the 720 s queue limit before the audio
arm. The gx b2 log reached the leg PnP probe at 718 s. The g3 and g6
wrappers failed with no command on the first remote box, where they
were never staged. The g6 retry xl12-r6b and the r7 rerun both gave
RIG: no interior Stop was counted after arm.

## X15.1 and X15.2, XP x64 SP2 text Setup

The first three F6 jobs selected two Python paths as a single command
and never started Setup. The r2 wrapper chose one interpreter.

| Row and leg | Emulator reading |
|---|---|
| X15.1 x151-r2, 70 ms firmware PR hold | FAIL in the judge. Setup listed the USB disk. The model logged handoff and completion, but there was no successful nonzero port 4 prwait and the trace included a later hold at the driver's reset write. RIG for the intended handoff wait. |
| X15.1 x151-control-r2, 1500 ms hold | The queue log ends with VERDICT FAIL. Setup listed the 8190 MB internal disk and the 503 MB USB disk. The USB Down key moved the selection to the USB partition, but the rig logged "the text of the screen changed after the key" and rejected that check. The intended wait-budget expiration remains unread. |
| X15.2 x152-r2, dual-mode StoreJet | FAIL in the judge. Setup listed the USB disk and the selected row moved. The rig rejected the keyboard evidence because the screen text also changed. The USB disk listing is observed. The combined positive leg remains RIG. |
| X15.2 x152-control-r2, plain UAS | EXPECTED-FAIL. Setup listed only the internal disk, as required for the no-USB-disk control. |

## X27.5, Intel port switchover on XP SP3 x86

The fresh-install leg checks a machine-wide port-switch value written
after Results, first-session deferral, and a later startup with the
stick routed to xHCI. The explicit-zero update checks preservation
and continued EHCI routing.

- Fresh g3 r2 reported FAIL for driver-route and final-xhci. The
  installer wrote 1 after Results. The first start that saw the new
  value still reported the first-session guard and the stick was on
  EHCI. This run stopped short of the separate final startup.
- The x275-fresh-r6 log reports
  `PSW verdict FAIL (failed checks: fresh-boot-order, final-xhci)`. The run recorded the preparatory
  boot plus all three test boots. The boot-order checker expected three
  entries in total. The installer, guard, driver route and stick I/O
  checks passed. The final trace shows XUSB2PR written to 0xf and later
  back to 0. The final snapshot listed the partner route with the
  device detached, leaving final xHCI attachment unverified.
- The x275-update-r2 log reports PASS. Explicit 0 was read before and after
  update and after restart. The stick remained on EHCI across all
  starts. This is the single update-control emulator reading.

## X21.1 and X17.5, Windows 98 SE

X21.1 uses a non-ACPI ASM4242 fixture to compare PFW disabled and
enabled, then reads the affected devnodes and unrelated tunnel and
xHCI interrupt lines. The g3b off leg retained the injected NHI/PORT
lines 7 and 9. The on leg showed both PFW writes and FF readback.
Both raw verdicts were FAIL. The line comparison crossed boots and
could not distinguish PFW from later PCI writes. The on leg also
lacked started-devnode evidence. These are partial observations.
The full on/off comparison remains unread. The x21line-off-r6 log
reports "the copy step did not end" and a staging failure. The
x21line-on-r6 log reports `INCOMPLETE: u4-started, d3-started`.
The same-boot evidence showed PFW wrote FF to both targets, and
later writes accounted for both desktop values. The tunnel and
xHCI line checks passed. The log marks both started-devnode checks
NOT READ.

X17.5 scripts a PCI.VXD route mismatch, transient all-ones reads
and an invalid vendor FFFF, then checks route diagnostics and gates
bus-number writes. The g3b mismatch and vendor-FFFF attempts gave
RIG because the intended two reads were unread or interrupted by
another access, or the route had already opened. The transient job
stopped during Copy Files. The g6 mismatch, transient and vendor-FFFF
legs all report RIG for route-model, with `served {'tp0': 0}` and
`read pair: none`. The model served none of the scripted reads, so
the intended route diagnostics and write gating remain unread.
The M4 conventional tunnel exposed a direct NVMe endpoint. The
bridge-chain numbering leg remains unread.

The X17.5 host worker fixture (`tests/host/test_cm_pci_route.js`)
passed six scenarios. A usable mismatch logged and latched once
without a numbering write. All-ones, vendor FFFF and retry-status
reads kept the gate closed without latching. A matching retry
reached the write stub. An unreadable or all-ones HAL sample skipped
PCI.VXD until retry. The negative control that latches an unusable
PCI.VXD sample failed the transient check.

## Inputs

The G1 package table identifies [pkg and pkg3](x98sim-g1.md#builds-and-rigs).
The QEMU executable for audio, F6 and port switching had SHA-256
`883546230d48850d272a7aa95a9d1f4ad4b8db6da94e0e833e089226eed4cbd4`.
The M4 QEMU executable for both CM rounds had SHA-256
`a0cb37fe7a3adbabcabb006477a459ebcb847822bf0bd867e994b82b7a4eecf4`
and its 208-file manifest had SHA-256
`ead5ca5c0428923ae8eab87e9f3ae7de06778809398d22f4e4b8d4c7913973e5`.

| Attempts with input evidence | Package | Rig commit | Entry script SHA-256 |
|---|---|---|---|
| bx audio | pkg | `2a3513f821795267ad3f9b261bd3074be1f31841` | `337ae81bc8a90036eefce41cfce68880aff096cbd13ee6c888b56753b7d86138` |
| gx audio | pkg | `bc3d4541340dccc5601d25189a60c06853d2c058` | `bbaf7b3d592fd8f7f90661a8c1c4cf2ded46ed73b9a4f56d4edc8712458a1b62` |
| g3 F6 | XP x64 F6 qemu package and floppy below | `2a3513f821795267ad3f9b261bd3074be1f31841` | `fa287211f5cd80c4f0d4a4a0f4493fed1d94e36f40400e65a24f80db37bb4be0` |
| g3 port switching | Release package below | `2a3513f821795267ad3f9b261bd3074be1f31841` | `ff9ae60d972b39fa3bd4b0350196cf10a01ba090580c179b08cd19e16e786f76` |
| g6 port switching | Same release package | `72ad29086669abe7f8535b555f15e4a9a7d651bb` | `0eb07631b8ccdeeffaf69d1466aa63cfd4ac3e28d82ee50c3a8e57a603d4d7a0` |
| g3b CM | pkg3 98-me with CM inputs below | `2a3513f821795267ad3f9b261bd3074be1f31841` | `193bfadddf06a6671c964bbd3caf38526bb7bce1a6817334c873b0cd03439f6d` |
| g6 CM | Same pkg3 and CM inputs | `72ad29086669abe7f8535b555f15e4a9a7d651bb` | `68a405a7ecdd1e25fb35db2272fe2dca4934c40ccd023c914cbf3cad05a3097c` |

The CM entry script hashes were read from the archived rigs at the
logged commits. Package input SHA-256 values are below.

| Reading | Input | SHA-256 |
|---|---|---|
| F6 | rdcuxhci.sys x64 | `d0bfa8ae8b7ade6af3b599b21975f0dd10bbbda231975518a6f1ba6fdd30569c` |
| F6 | txtsetup.oem | `0a5db346503c996c5832972b60dfd2ae074bacd91c551177f6110684d3a81151` |
| F6 | rdcu-f6-x64.img | `23c416ebb404a80877e668f78be7346385bd8a5b014549de8d4b9d7c3dbd3ef0` |
| Port switching | Release PACKAGE.TXT | `517cf48d52c164706064ff0c3aef05d5d1a91c0dbd497b4b5ab899e9c1cea0a9` |
| Port switching | rdcuxhci.sys x86 | `d4f3f441a238dc0878dabaa523b32ca0945b1bf681a0a1ef0987beee2fdc1c3b` |
| Port switching | RDCUINST.EXE | `bee66e104e627cd3bf5ea9c6a0ffe25df6dc9b486e27464e801a98b64397e97e` |
| CM | rdcucm.sys | `fbf172fcfa1e02fbd9f767be6053f8e552b83d02f2acab3456807abf9e2aa4ce` |
| CM | rdcucm.inf | `e9f623b8ca4cdecb09babe814ce092e8d32258ad019a6d37f11dc758459932fb` |
| CM | rdcucmf.inf | `736e18ae712d3c7f829610570bb1c228d472e402aaa624dbce9f79e4bc3d1fdb` |
| CM | rdcuhlpr.sys | `b371d9799240664e01af390be45c56fb1b8333fac87f1e0323a7e579e002881b` |

## Follow-on rows

G4 remains a plan. X18.1, X18.2 and X18.4 through X18.7 await the
bridge-chain model and guest fixtures. X28.1 through X28.6 await
XDomain and firmware fault fixtures and paired guest readings.

## Queue verdicts

The table preserves the raw judge results. Not read means the attempt
ended without a verdict. Pending means the queue had yet to yield a
verdict at the evidence snapshot. Interpretations and offline
rejudgments are recorded above. Round names omit the x98sim prefix.

| Round | Job suffix | Logged verdict or queue outcome |
|---|---|---|
| bx | xp-xl12 | Not read (queue timeout) |
| g3 | xp-x275-fresh-r2 | FAIL |
| g3 | xp-x275-update-r2 | PASS |
| g3 | xp-xl12-b | Not read (no command on the first remote box, wrapper not staged there) |
| g3 | xp64-x151-control-r2 | FAIL (USB disk listed, screen text changed after Down) |
| g3 | xp64-x151-control | Not read (interpreter selection) |
| g3 | xp64-x151-r2 | FAIL |
| g3 | xp64-x151 | Not read (interpreter selection) |
| g3 | xp64-x152-control-r2 | EXPECTED-FAIL |
| g3 | xp64-x152-r2 | FAIL |
| g3 | xp64-x152 | Not read (interpreter selection) |
| g3b | 98se-x17route-mismatch | RIG |
| g3b | 98se-x17route-transient | Not read (Copy Files) |
| g3b | 98se-x17route-vendor-ffff | RIG |
| g3b | 98se-x21line-off | FAIL |
| g3b | 98se-x21line-on | FAIL |
| g6 | 98se-x17route-mismatch-r6 | RIG |
| g6 | 98se-x17route-transient-r6 | RIG |
| g6 | 98se-x17route-vendor-ffff-r6 | RIG |
| g6 | 98se-x21line-off-r6 | Not read (staging failed: the copy step did not end) |
| g6 | 98se-x21line-on-r6 | INCOMPLETE |
| g6 | xp-x275-fresh-r6 | FAIL |
| g6 | xp-xl12-r6 | Not read (no command on the first remote box, wrapper not staged there) |
| gx | xp-xl12-b2 | Not read (queue timeout) |
| g6 | xp-xl12-r6b | RIG |
| r7 | xp-xsim-xl12-r7 | RIG |
