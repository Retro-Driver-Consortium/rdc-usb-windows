# Guest release gate shakedowns

Roadmap task 13.17 and [design record 0149](../design/0149-guest-release-gate-verdicts.md).
Each leg and each XP capture repeat is a single emulator reading. The stress
guests used single-CPU Windows 98 SE and XP. The native upgrade legs used
98 SE, XP, 7 x64 and 10 x64. The signed native upgrade candidate and previous
package in Shake2 through Shake8 both declared 0.1.1.0. These rounds exercised
restaging and binding on those inputs. Native upgrades are optional shakedowns.
The release candidate still needs the required xHCI98 migration readings.

## Inputs and retained records

Paths in this record are relative to the retained relgates evidence directory
unless a repository path is named.

| Input | Build commit | ZIP SHA-256 |
| --- | --- | --- |
| C6 stress candidate | dcc3fa2cc5ffd6ba9398eefe4f16712c55349021 | 4b62570e4bb543ffa98f70182efc0a15df69b096e237043a2b58ae97f6cc2c94 |
| QEMU-flavour native upgrade candidate, Shake1 | bcf186819e0f0d60af30f43652afe29c819ab432 | 11816459a844d4711b1f6bc543549bd0b965f2333de340781260f385aa0735f5 |
| Signed native upgrade candidate, Shake2 through Shake8 | 951583344ad19a0f4c815e67d0efc816ec212b65 | 0cd017c068260bbeef28ebfe09d55538ce9ea0e0ef97e035b6300497fa40d0b6 |
| Previous native upgrade archive | | 84515c538765964d01635c17a022ae060566377d83da9cc7a3f143eb735b606f |

The tables list legs that were selected. RIG marks guest setup, emulation or
fixture blockers. HARNESS marks runner, recipe or evidence interpretation
faults. PRODUCT marks a failed product operation observed in the evidence.

## Shake1

Sources are the two Shake1 reports and the retained stress and upgrade
evidence. Fixes are in 872d2704, 0e85764c, 949e83a35 and 992e63e3.

| Leg | Observation |
| --- | --- |
| 98se-xhci | HARNESS and RIG. Quick Save had the required report and D/T/P snapshots. The judge had demanded an optional BIN. Tree then refused Restart Controller with the detached disk's H: ownership unresolved. The rig moved to confirmed safe removal and letter disappearance before restart. Offline replay leaves restart unread. |
| 98se-ehci, xp-ehci | RIG. Forced /ehci was refused. Setup saw zero EHCI devnodes on 98 SE and XP had inbox usbehci. Restored normal Setup on 98 SE and explicit candidate INF selection on XP. |
| xp-xhci | RIG. XP's active Safely Remove confirmation omitted OK in OCR. Added a captured caption and button match. |
| 98se-load | RIG. CDM could not be configured and the fallback worker stopped awaiting a response. The revised recipe runs the native helper after CDM exits. |
| xp-load | PASS. UAS and BOT buffered and unbuffered runs and post-load comparisons passed. |
| 98se-upg, 98se-uas | RIG. The cold USB topology stopped startup before COM1. Attach after the SeaBIOS disk handoff. |
| xp-upg | RIG. Previous Setup timed out waiting for Windows device installs. Added guarded wizard handling and explicit previous MIDI and CDC binding. |
| 7x64-uas | RIG and HARNESS. Setup rejected a QEMU image in the release-flavour package. Preflight and offline classification recognize that refusal. |
| 10x64-restage | RIG. The stock usb-uas fixture gave inbox UASPStor problem 10. The StoreJet model replaced it. |

## Shake2

Source is the Shake2 report. Stress fixes are in 1218aaee and native upgrade
fixes are in 6c81d929.

| Leg | Observation |
| --- | --- |
| 98se-xhci, 98se-ehci | PASS. Full xHCI restart and remount and the expected clean EHCI refusal passed. |
| 98se-load | PRODUCT and HARNESS. CDM fell back to native I/O. Windows displayed Disk Write Error on F: during UAS writes. Initial INCOMPLETE rejudged FAIL for uas-load. |
| xp-xhci, xp-ehci | RIG. First eject confirmation was answered. The second, successful-stop dialog held the command open. Added ordered confirmation for both. |
| xp-load | FAIL for the original BOT creates. The capture repeats below isolated the RIG first-volume-install window. |
| 98se-upg, 98se-uas | RIG. Previous Setup returned 3 and the probe logged done. Shutdown remained on the desktop outside the VMM flake criteria. |
| xp-upg | RIG. The previous MIDI INF had a manual-only model and the inbox audio driver remained bound. Added explicit manual model selection. |
| 7x64-uas | RIG. UAS I/O and disk readback passed. The keyboard window was unread. Offline result changed from FAIL to INCOMPLETE. |
| 10x64-restage | RIG. StoreJet I/O and restaging were observed. Keyboard focus and the inbox image capture were unread. Offline result changed from FAIL to INCOMPLETE. |

## Shake3

The stress and native upgrade runners used 6c81d929. See the two Shake3
reports. Stress handling changed in 4ec5874a5 and a26713e32, and the native
relay was ported in d6d80b5ba and pinned in 9c17d8b1. Native upgrade proof
changed in dfefbebb and 02b92136.

| Leg | Observation |
| --- | --- |
| 98se-xhci | PRODUCT check failure. Tree returned 1 at the first safe-removal prerequisite during restart preparation. That request's refusal text was unread. The change retains Tree output on 98 SE. |
| xp-xhci | PRODUCT check failure and HARNESS timeout. After S1 removal, the Tree refused S2 because the device list changed. The unhandled refusal blocked command return. The changed harness recognizes the active refusal and preserves FAIL. |
| xp-ehci | PRODUCT symptom and HARNESS classification. STOP 0x0000000A followed successful S1 removal. The watcher mistook it for New Hardware. Two retained frames support FAIL on replay. Dump-based attribution is below. |
| 98se-load | RIG. Native fallback issued successful reads, then the old CHOICE/COM1 relay stalled. Completed load and ring-0 freeze were unread. |
| 98se-ehci, xp-load | PASS. EHCI binding and required workload checks passed. XP again compared both UAS and BOT data. |
| 98se-upg, 98se-uas | RIG. The previous-phase shutdown again stopped outside the known flake. Tightened the native shutdown request and evidence. |
| xp-upg | RIG. A stale probe rejected the manual-bind recipe. Added the startup protocol handshake and matching seed and probe receipts. |
| 7x64-uas, 10x64-restage | RIG. Keyboard foreground proof remained unread. Windows 10 also lacked the inbox image snapshot. Added native focus proof and the StoreJet snapshot filter. |

## Shake4

Runner 61cc0ea7. See shake4-classify/REPORT.txt and the retained verdicts.

| Leg | Observation |
| --- | --- |
| 98se-xhci | PASS. |
| 98se-ehci | HARNESS. Hotplug, BOT copy, Safe Removal and the ordinary report succeeded. The Quick Save relay reached TL without a child action or completion receipt. Archived FAIL rejudged INCOMPLETE with acdf64180. c38e9c587 kept the pinned relay source. |
| 98se-upg, 98se-uas | RIG. Protocol 2 reached direct ExitWindowsEx, then the desktop remained and the QMP power-off proof was absent. fa961bda5 switched to the asynchronous 9x shell request. |
| xp-upg | HARNESS. Previous GIP INF was staged, but the GIP node was unconfigured and the bind recipe omitted it. 2ff7a9dfb added the explicit bind. |
| 7x64-uas, 10x64-restage | PASS. All required checks passed on the signed diagnostic package. |

## Shake5

Runner c38e9c587. All selected legs were INCOMPLETE. fix5/REPORT.txt records the
host replay and f70f3b03e repairs the shared pin check and shutdown handling.

| Leg | Observation |
| --- | --- |
| 98se-ehci | HARNESS. Stress preflight rejected the shared site's valid native upgrade base pin before boot. |
| 98se-upg | HARNESS. The previous phase logged the shell launch, then CDC reset with WinError 10054. The QMP receipt was absent. |
| 98se-uas | HARNESS. The previous phase logged the shell launch, then a bare 10054 consistent with QMP disconnect while collecting the event. The receipt was absent. |
| xp-upg | HARNESS. Previous completed with a zero QEMU exit, then MIDI reset surfaced during teardown. Bind never ran. |

## Shake6

Runner f70f3b03e. See shake6-classify/REPORT.txt and fix6/REPORT.txt.

| Leg | Observation |
| --- | --- |
| 98se-ehci | PASS. The shared pin preflight and required stress checks passed. |
| xp-upg | PASS. Previous GIP binding and the candidate checks passed. |
| 98se-upg | INCOMPLETE, HARNESS. Previous clean shutdown was proved. The bind watcher accepted the New Hardware restart, interrupting the bind recipe. 4aded503c makes the watcher decline the prompt and lets the recipe own shutdown. |
| 98se-uas | INCOMPLETE, HARNESS and unread baseline. Previous and baseline had clean QMP shutdown. A00002B.I differed only in the SourceDisksNames field pointing to the validated C:\RDCUSB root. The SYS matched. 4aded503c accepts that projection and retains DriverVer and image checks. ANODE.TXT lacked the UAS parent and IOS bridge, ADISK.TXT had no usable letter and the UAS traces were empty. The same commit adds topology and attach receipts and one reattach on a started controller with an absent parent. The missing guest baseline still leaves this leg INCOMPLETE. |

The 98 SE native legs stopped before candidate Setup. Their previous logs
report xHCI98 absent. A migration or rollback reading needs a separate
xHCI98-present guest.

## Shake7

Runner 4aded503c. See shake7-classify/REPORT.txt.

| Leg | Observation |
| --- | --- |
| 98se-upg | INCOMPLETE, HARNESS. The watcher sent Enter on two partly painted wizard frames. Windows shut down during bind. The exact restart trigger was unread. |
| 98se-uas | FAIL, HARNESS input limitation. Reattach recovered UAS enumeration and the disk and IOS bridge checks passed. Equal-version Setup refreshed the controller SYS and retained its prior INF, which failed strict candidate identity. |

## Shake8

Runner c3ed28859. See shake8-classify/REPORT.txt.

| Leg | Observation |
| --- | --- |
| 98se-upg | INCOMPLETE, HARNESS baseline preparation. Previous, bind and cold baseline boots completed. Controller and MIDI matched. CDC serial and XUSB bind attempts returned Win32 error 2. BOT worked on kept NUSB storage, leaving the two RDC storage roles unmet. Candidate Setup was unreached. |

## XP first-plug volume install

The Shake2 xp-load run found the BOT marker on D: after UAS removal.
serial-stress.log lines 2818-2837 show both original creates returning error
3 before rig detach. Three single XP SP3 capture repeats used one CPU,
qemu-xhci and qhub2 with C6, as recorded in XPLOAD-CMDS.txt and
xpload-REPORT.txt. All three original BOT runs failed and all three 10 s
diagnostic retries created the file. The original verdicts remain FAIL.

In shake3/xpload-r1/evidence/xp-load, serial-stress.log lines 2816-2833
show QueryDosDevice error 2 and CreateFile error 3 after marker discovery.
xp-load-capture-stress.txt lines 419-426 show SetupAPI's copy-only and full
STORAGE\REMOVABLEMEDIA installs. The r3 serial lines 2823-2832 show D:'s DOS
target disappearing between the marker snapshot and create. The storage
traces show plug-time resets and the later fixture detach, with neither
event in the failed-create interval. The capture also retains mount and
device state, Tree output and driver identities. The capture and trace hashes are for xp-load-capture-stress.txt and
xp-load-trace-stress.log in each repeat's evidence/xp-load directory.

| Repeat | Capture SHA-256 | Trace SHA-256 |
| --- | --- | --- |
| r1 | 3db8e1ae2b8afe1f862aab6c1a1123f5704fe3156bdf34dca58e02904599846c | 8bdfeaf93a1eb410d087181ca603135d91896ad0b0eea1bb552bcac61eac69cf |
| r2 | 98f8582ceb290d124270fe59c45569b688bf498af029fc5813b59d6684547ee2 | 2aa1e2758069e0b5b4a1c69b489e2ebfa43fe330b30d8194d90106abae933258 |
| r3 | 0187e402a5b4aba5a41e6af5db05f226a2d529a5155f1d218da50f7ed9e45205 | a866e3931a5d225628d8b0ef9bb23215539cba8dfc3948035e5abc3c4ca04e5b |

The RIG cause was XP's first volume installation withdrawing a just-discovered
letter. Capture commits b6fc31dc5 and 5ff5a8564 added the failure diagnostics.
4f5b46bda and 9b8de9cf0 preserve the original result and capture receipts.
1967af3da adds SDREADY to wait for the PnP queue, two fresh reads of the
expected marker at least two seconds apart with the same DOS target, and
old-letter unmapping before the next plug. The recorded fix checks were
host-only.

At xHCI98 commit 044021d0178de83f8c6b0818bc3aa1ecc10cc2f5,
scripts/vm-matrix/leg/LEGNT.CMD lines 373-434 describe the same XP volume
restart. The matrix waits for completed STORAGE installs and a quiet SetupAPI
log, then finds TESTDATA.BIN by existence and copies. The matrix lacks the
repeated marker-and-target check and the old-letter unmap check.
xhciperf/xhciperf.c lines 3041-3054 report the create error and end the attempt.

## Product findings reported to main

- XP EHCI STOP 0xA after Safe Removal. Follow-up dump readings reproduced
  it three times. The stack reached IoDeleteDevice from rdcuehci+0xc5d7
  during REMOVE_DEVICE. Driver Verifier reported WDM driver error 240 and
  the inbox usbehci control passed. EHCIRM owns the fix under design record
  0147. The Shake3 stop frame has SHA-256
  8be1ba62c7a8aaea7907d9f4d7c678707ec25892debf5809e6b3cf9880feb33b.
- Tree Safely Remove refusal. Shake3 XP captured "The device list changed;
  nothing was stopped" after a prior removal. Shake3 98 SE recorded Tree
  exit 1 at the equivalent prerequisite, with the refusal text unread.
  The Tree work is tracked in the treefreeze lane.
- Windows 98 SE Disk Write Error during UAS load. The Shake2 modal identified
  the [issue 0061 family](../issues/0061-w98se-ehci-first-write-after-mount.md).
  The specific cause remained unread. The uasbsod lane owns the follow-up.

## Install gate, Windows 8.1 and 10 x64 matrix

Single readings on QEMU under WHPX, the install suite's `81-x64`, `10-x64` and `10-x64-matrix` legs, from the signed release ZIP (SHA-256 19fbf2e214d5b315724fc158322b344319a1e84a09357a1aa6c164a772e83008). Earlier runs of these legs failed for two rig reasons, neither a product fault. On Windows 10 x64 the desktop gate refused every Win+R because the Test Mode watermark of the test-signed guest was not in its reference desktop, so no key was sent. On 8.1 and 10 x64 a controller remove and rescan returns the controller to Windows' inbox USBXHCI (documented in `docs/using/troubleshooting.md`; Setup /xhci restores it), and the stick and keyboard were read on the inbox driver. The rig now ignores the watermark, checks the return (`rescan-inbox`), runs Setup /xhci (`reinstall-rescan`, exit 3) and checks the controller on rdcuxhci again (`bind-reinstall-rescan`) before the stick, keyboard and mouse are read after the rescan.

| Leg | Result |
| --- | --- |
| 81-x64 | PASS. Rescan: stick PASS/PASS host=equal, keyboard PASS, mouse 337 px; `rescan-inbox`, `bind-reinstall-rescan`, hub-start and cold-start binding PASS; no input withheld |
| 10-x64 | PASS (default installer, inbox xHCI kept) |
| 10-x64-matrix | PASS. Keyboard PASS at every step; rescan: stick PASS/PASS host=equal, keyboard PASS, mouse 649 px; `rescan-inbox`, `bind-reinstall-rescan`, hub-start and cold-start binding PASS; no input withheld |

Verdict JSON SHA-256 c44b5d60eed9f925ebb2797c659b662ff3aed1a9e276b5392856faf22468a2cd. The suite verdict stays INCOMPLETE because only these three legs were selected.

## Guest proof still owed

- xHCI98 bridge retention and replay of the challenge and physical disk
  readbacks, and the standalone xHCI98-present upgrade legs.
- Quick Save with an existing report directory, live E0HELP output and
  child exit or launch error, DN and final-drain failure semantics, and
  unread XP COM2 sections. The Shake6 EHCI PASS covers the pinned helper.
- Windows 98 SE Restart Controller focus before and after Shift+Tab and
  request-specific dialog receipts. 98 SE and ME wizard and Insert Disk
  guards on lost or unrelated captions. XP and 2000 signing radio and
  slow-wizard captures, including handoff after cancellation.
- XP install and retry STOP attribution with same-boot binding, crash
  settings, retained dump and signed-image proof. XP storage readiness
  and old-letter removal on the live failure path.
- Native probe bounds for externally supplied recipes, COM configuration
  and file-copy error receipts, early orderly fixture EOF and standalone
  transport exits. Capture real CDC requests before tightening recipients.
  Restore the pinned umtab descriptor sources before exercising that shape.
- HUBREAD export and error behavior, and 9x and NT setup retries and command
  failure receipts.
- Optional 98 SE native control. Diagnose the serial and gamepad bind
  errors and establish RDC storage roles before reading 98se-upg through
  final. Shake7 read the 98se-uas parent, IOS bridge and disk through final
  and left candidate controller INF replacement unproved on equal-version
  inputs. A shutdown-stall flake still needs the screen and stable VMM samples.

## Verdict JSON SHA-256

| Round | Stress | Upgrade |
| --- | --- | --- |
| Shake4 | eb1a437f2b774a2f4e9cd3810cf07cc6ad39fe7a60c70e5d13cc3da8e9c8f8c1 | e969878356f7eee417f472aaf19f9b655e5a47df98fc456306e7840a45b871e6 |
| Shake5 | 9930fc67b3a62eb2bd3142be6b3cb6cf9d67998ce427799fd1a55e5448a6ee37 | 8991aafdb34053aa752e14c173e4c90cb11a029845a267b7f5dfc22f238c7df4 |
| Shake6 | 94d1860cf64a2e855fa35c75b7933370c4025b3f2027dc2c7df25763732f5e93 | d9f9d32fbb45aa13f2c809488e166cbda925cf67d25b916aed0a4ac79cc28665 |
| Shake7 | | 71af7f0d0b07f3e640a9210d3e54cf62ba1e295e8a2e32ae0a8906ef6b4a903c |
| Shake8 | | 12ffc856dac7f3a7857af789dfc1a718dadbdbfca1cb1ee192c2e263088ceed1 |
