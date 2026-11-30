# The installer's EHCI box

Roadmap tasks 24.9 and 24.10. Design record 0015, section 9.2, and
design record 0002, sections 8.13 and 8.15.

These are single emulator readings of each listed case on QEMU 11.1.0.
The ICH9 set was `ich9-usb-ehci1` at 1d.7 with three UHCI companions.
The standalone case used `usb-ehci` with no companions. The acting and refusal cases used the installer
guest rig's `--ehci-box` and `--ehci-refuse` paths. Each base image
was used through an overlay. The installer proof packages used
`RDCU_EHCI_OFFER=2` and the release flavour of `rdcuehci.sys`.

## What was read

The saved runs have IDs beginning `wininst-ehcibox-`. The acting IDs
use `98se`, `me`, `2k3` or `xprtm`, followed by `-ich9` or
`-alone` and the round suffix. The refusal IDs end in `ref-2k4`,
`ref-xp3` and `ref-98nusb`. The reading uses the saved verdicts,
guest logs and runner completion logs for the cases below.

| Guest and base | ICH9 set | Standalone EHCI |
|---|---|---|
| Windows 98 SE without an EHCI stack, `w98se-nonusb.qcow2` (`4fe54dfb...c3c9`) | PASS, round 2, 150 checks | PASS, round 2, 142 checks. The round 8 repeat also passed. |
| Windows ME, `winme-stock-base.qcow2` (`4578c938...b7b2`) | PASS, round 4 | PASS, round 4, 142 checks |
| Windows 2000 SP3, `w2k-sp3.qcow2` (`48b7a4c3...677c`) | PASS, round 4 | PASS, round 8: runner reached the final phase and exited 0. Guest install and uninstall each returned 3 (restart required) |
| Windows XP first release (RTM), `winxp-rtm-x86.qcow2` (`b27ea748...b9c`) | PASS, round 6 | PASS, round 8 |
| Windows 2000 SP4, `win2k-clean.qcow2` (`6c77e4f0...2df`) | Refusal PASS, round 1, 32 checks | |
| Windows XP SP3, `winxp-base.qcow2` (`53388768...36d`) | Refusal PASS, round 1, 32 checks | |
| Windows 98 SE with NUSB 3.3, `win98-clean.qcow2` (`827f89f5...6ee`) | Refusal PASS, round 1 capture evaluated in round 2, 36 checks | |

The acting runs read the ticked offer in the console plan, the install
by `/ehci /yes` per controller, the controller bound to `rdcuehci` and
started with its root hub, high-speed stick I/O and host read-back,
unplug and replug, disable and enable, refusal of `/noehci` over this
project's driver (question 1720), and uninstall through the final restart.
On the ICH9 runs the companions kept Windows' drivers and the keyboard
worked through a companion.

The refusal runs read the state, `/list`, `/ehci /yes` and the state
again. The install switch returned 1 and named Windows' EHCI driver or
NUSB's USB 2.0 driver. Driver bindings and file and INF inventories
stayed as read before the run, and the log showed no EHCI install call.
The corrected round 2 evaluator also passed the two saved NT readings.

## Earlier attempts and corrections

- Round 1. The 98 SE acting runs reached the end with a started EHCI
  controller and root hub, but the base lacked a storage driver for the
  stick. Two evaluator faults counted root hub IDs as PCI controllers
  and counted a stale `Enum\PCI` devnode as a live binding. The latter
  affected the NUSB refusal case. ME restarted out of setup after an
  affirmative answer to its restart prompt. Windows 2000 SP3 stopped
  on logon failures, including a failure to load `msgina.dll`. XP
  first release stopped at a hardware restart prompt with the original
  guest profile.
- Round 2. The package added the 98 SE/ME storage front end and the
  corrected evaluator passed the saved refusal readings. Both Windows
  98 SE acting cases passed. ME enumerated only the companions on the
  first reading start and the EHCI appeared on the next start. Setup
  correctly reported no EHCI controller at the first reading. The NT
  acting guests reached the desktop, but their setup script produced no
  readiness marker through 16 cold starts.
- Round 3. The setup retry reached readiness on NT. On ME the rig
  still answered Yes to the restart prompt. On Windows 2000 SP3 the
  later boots waited at the interactive logon. On XP first release the
  console plan offered EHCI ticked and the install produced no further
  output. Those NT runs were stopped after they ceased to make progress.
- Round 4. Periodic screen captures showed the XP boot-logo image was
  the screen saver. An unanswered Windows Logo testing dialog from
  staging `rdcuxhci.inf` had held the install. ME passed both cases
  after the rig declined the restart prompt and allowed another
  enumeration start. Windows 2000 SP3 passed on ICH9 after the rig
  answered the logon on each start. The standalone Windows 2000 SP3
  attempt in the same round produced no completed guest reading.
- Round 5. XP first release on ICH9 completed its captured reading.
  Offline evaluation passed 141 checks. The runner returned 1 when
  it raced the guest's own shutdown. The final hardware wizard was for
  the EHCI freed by uninstall. In the standalone XP attempt the rig
  mistook the no-driver wizard for the signing dialog, leaving Setup's
  pending-device guard to refuse with exit 4. Windows 2000 SP3 alone
  failed storage and uninstall checks after a successful bind and replug.
- Round 6. XP first release passed on ICH9 with the revised rig.
  XP alone failed the high-speed read check. The standalone NT guests
  had no companion install to supply Windows' `usbd.sys`.
- Round 7. Question 430 added the Windows-source `usbd.sys` copy to
  `rdcuehci.inf` through its `Ehci.CopyOS` section. The standalone XP
  log shows the file present after EHCI install and the high-speed read
  passing. The standalone Windows 2000 SP3 stick and enable checks also
  passed. The XP install returned 2. The Windows 2000 SP3 install
  exit was assumed to be 2 and was not read. On XP, the section 9.7
  per-driver journal reader treated an absent first-run key as
  unreadable, so recovery stopped the selected Basic floppy row before
  it could create its journal. The guest log showed the row failure,
  and the registry status was inferred from the reader. The 98 SE
  standalone run also had install and final/uninstall failures. This
  proof package had a separate class INF stamping defect.
- Round 8. The section 9.7 journal reader distinguishes missing keys
  from read errors. The proof package used the pinned function-driver
  revision and stamped the class INFs. All three standalone reruns
  passed. The Windows 2000 SP3 completion entry and runner log both
  report the runner's exit 0, and the log records the final phase and PASS.
  The guest install and uninstall each returned 3 (restart required).

The staging fix from question 1873 is in the later proof packages. A
confirmed EHCI-only plan with no xHCI work uses the per-device install
from the package's `rdcuehci.inf` and files, avoiding unrelated
`rdcuxhci.inf` staging. The round 4 signing prompt exposed the old
staging path. The round 7 XP log shows the EHCI install completed from
its own INF and the later journal failure occurred in a separate class
row.

## Proof package identity

Round 1 used package A. Rounds 2 through 6 used package B, with the
98 SE/ME storage front end added and the same installer and EHCI driver
as A. Round 7 used C (Windows `b44c0de1`, core `0f6bc5bd`, function
drivers `6dd749aa`). Round 8 used D (Windows `4abafd5b`, core
`0f6bc5bd`, function drivers `ff11b329`). A and B used core
`1126f4cd` and function drivers `6dd749aa`.

Guest rig commits for rounds 1 through 8, respectively, were
`513c0e49`, `a9a8591a`, `270a85ba`, `3d216c9b`, `0db8bf08`,
`affef562`, `affef562` and `affef562`.

SHA-256 of each proof package's `PACKAGE.TXT` inventory and its
installer and driver files follows. The EHCI file hashes apply to both
the NT x86 and the 98 SE/ME copies.

| Package | File | SHA-256 |
|---|---|---|
| A | `PACKAGE.TXT` | `7035b25d8c1d14c9a84042a1dc898908fa868810ca2246cb5abe629ab3824cf2` |
| B | `PACKAGE.TXT` | `55fa2c0885b4efe4ea6caf670f2c86a0f7480e7e2ffadcc900105f42ca813080` |
| A, B | `RDCUINST.EXE` | `e1290667be4380a3d9758c462d7c80689a156919ad86c6445df1e405c9edde2e` |
| A, B | `RDCUWIZ.EXE` | `3960789456c1b3d65ecb3a8191632e712b4bc4a99719709add432e66577143ad` |
| A, B | `rdcuehci.sys` | `40ebb4d1f351e7ccd0b0590bd847a2707491d701e9fa5dc5ff2c0677a4f4d993` |
| A, B | `rdcuehci.inf` | `9cc9d2d438a58d1fccb9fb474b13b56dc8d067f5a18fcd7fa632628e2c1fa349` |
| B | `98-me/rdcumsc.sys` | `c2fe9cfaea41403c4b248f4e796ea25d4bfaddcb8396d36d5b11ec047993de12` |
| C | `PACKAGE.TXT` | `c7bd319259fde8126323a25bb6ea6c7ba1d15c5a1bf52210b2f66da5d3491166` |
| C | `RDCUINST.EXE` | `eb6dd42f2258e27b9ec48888374ba4241a37663ce3907b8031cafb02d39c8815` |
| C | `RDCUWIZ.EXE` | `00b37583f939848d3028e6e95469370dae47042ec632b3546c1811e5a51a6690` |
| C | `rdcuehci.sys` | `04d6444dc78a72e33414ed8adba8fac2c35f662b36c2c7b6ad23be838b95d5ec` |
| C | `98-me/rdcumsc.sys` | `3658f43bec135da7c782da26ea170eff2719842e0432accff356f5db78334986` |
| C, D | `rdcuehci.inf` | `6cdd0010b7be32a844665f55e7fca6eebfe1fe3ad252531beef6c025af64f641` |
| D | `PACKAGE.TXT` | `035ae4169fcaa19058ea64ed1156da1396e9eafe283db47f41308e7799c82788` |
| D | `RDCUINST.EXE` | `37c1151f32ee21c5de5874d9abbfda198407d6d1e319aa5719b833edc053dd29` |
| D | `RDCUWIZ.EXE` | `8fa5c5fc3520af8ead55e3330c225a41dc2bafda9e01a6ecd3e0626b275ba016` |
| D | `rdcuehci.sys` | `524b91ccbb8176ff761bed18323f00f2198e5385cb92d81730ebf4c315966592` |
| D | `98-me/rdcumsc.sys` | `f7aa07804ceab9eec1a7bb0724a786e448e85c21b7aa649bdd507a2c3862d359` |

The round 8 `PACKAGE.TXT` predates stamping eight class INFs. The
final `build8/pkg.sha` inventory includes the stamped files and
matches all 33 files in the staged proof package. Its SHA-256 is
`805927b86c3e656b249c6a21b98cf44f0052349c4788c1c381af936297e1057f`.

## Readings still owed

The readings cover the console path of the offer on proof packages.
The Components page and the release package still need readings. The
24.9 exit also includes a later service pack over this driver (2000
SP3 to SP4 and XP RTM to SP1), suspend and resume, controller removal
and rescan, both driver load orders, low-speed devices, hubs and their
transaction translators (including Clear TT Buffer), and real hardware.
The mouse on the shared ports and a separate third-party EHCI stack
apart from NUSB were not established by these readings.
