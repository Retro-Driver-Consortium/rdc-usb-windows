# 0127 - Windows 7 standby storage reading

Status: Implementation. Roadmap task: [7.1-R](../roadmap.md).

The L5 fixture requested by the maintainers extends the existing emulator
standby leg to Windows 7 SP1 x86. It uses the i440FX ACPI machine with
S3 enabled and an overlay over the base. The existing BOT and HID ports
and trace numbers are kept. A QEMU UAS disk occupies High Speed port 4.
Its SCSI removable bit is varied independently of the BOT keep policy
and the machine-wide selective suspend setting.

The guest checks that the packaged UAS driver owns the fixture. One
sleep process holds an uncached file on each disk across S3 and compares
the data independently. A separate process started from the UAS disk
continually checks mapped data and an uncached file, including after a
working-set trim at wake. COM1 carries the readiness, wake and exit
evidence. The release Tree report supplies the driver ring when present.
QMP and the wake trace must show standby, wake and controller reset.
Fresh reads from both disks are required. Retention is recorded separately
and can be required explicitly by a later reading.

The XP, 10 and ACPI 2000 standby fixtures keep their established verdicts
with their original arguments. No product code or shipped settings change.
Host checks cover the registry inputs, command lines and evidence parsers.
The baseline queues each of the eight combinations on the shipped package
to establish the observations before the driver changes are read.

The Windows 7 grid starts working-set trims on PSLEEP's wake marker and
repeats them through the probe window. Mapped pages may return from the
standby list. The uncached handle supplies the device-read evidence.
PSLEEP checks both retained handles at wake and again after a 45-second
settle. Both reads must pass to call a handle kept. A UAS keep
expectation also requires PRUN alive at wake and a clean exit. A UAS drop
expectation requires PRUN to report a held-read failure, held-data or
page-data mismatch, an NTSTATUS of at least 0x80000000, or 'died'.
The PSLEEP handle reads are still recorded independently. A UAS leg
requires PSLEEP to report successful creation of the wake marker and PRUN
to report a clean exit or one of the drop outcomes. A missing or failed
marker or a rig failure such as TRIM_FAILED, LOG_FAILED or NO_WAKE_PASS
makes the leg incomplete with exit 1 and a reason. The report runs after
the fresh reads and PRUN stop, with a bounded wait outside the measured
wake window.

Host checks cover a delayed loss on each handle, changed data, missing
read evidence, and the PRUN outcomes used by the UAS expectation.
They check that exit 17 and exit 15 make the leg incomplete even with
a lost PSLEEP handle, and that a failed or missing wake marker makes
the leg incomplete even with PRUN drop evidence.
Separate job IDs use separate work folders and logs, with a new work
folder verified before submission. The eight shipped baseline cases
use the local WHPX queue.

The Windows 7 standby install boot leaves the USB test mouse detached.
The installer can switch the active pointer away from PS/2 while it
binds the controller. Keeping PS/2 available follows the matrix install
and lets the existing unsigned-driver click use the desktop pointer.
The test mouse returns to root port 2 at the next cold boot, before any
standby measurements. The watcher closes the foreground Optional update
delivery notification through the window's Close action before answering
the publisher prompt underneath it. The RTC and S3 wake sequence retain
their settings. Host checks cover the install and measurement device
lists and the screen recognition and action order. The new baseline
guest jobs check that the shipped package completes the install.

The Windows 7 standby rig can stage a signed QXL XPDM package in the
elevated setup boot. Setup and the unsigned RDC driver installation
keep standard VGA and the existing screen watcher. Subsequent boots
use the QXL primary display in the same PCI slot so Windows can use
the staged package before the S3 request. QMP input and screen captures
keep the same display ID. The guest exports the staging result on COM1
and still reads powercfg /a before PSLEEP. The display package is a
local test input, with its file hashes in the rig record.

Host checks cover package staging, missing inputs and the display on
each boot. The queued proof requires an observed S3 wake and an xHCI
reset, with the existing storage and input checks still in place.

The QXL reading presents one virtual processor throughout the overlay
run. With two processors under WHPX the guest entered S3 and then
reported a HAL initialization bugcheck after the wake. A fixed
uniprocessor topology avoids bringing a secondary processor back from
sleep and keeps the machine topology the same across all boots. The
host tests the processor count on the setup, install and measurement
command lines.

PSLEEP uses the process hard-error mode so a lost retained volume is
reported through its read error without a desktop dialog. For a UAS
grid run the process exit reports the sleep and wake-marker result.
The four retained reads continue to report their individual outcomes
in the log. The BOT-only invocation keeps its retained-read exit.

The XP standby fixture can use a local XP x86 QXL package. Both the
shipped and candidate packages failed the standby call under standard
VGA. An earlier native XP preflight with no RDC controller also failed.
The QXL option uses the same display and PCI slot on every boot and
explicitly enables PIIX4 S3. The guest installs the XP display driver
on the first install boot using RDCUDEV after setup has selected the XP
driver signing policy. The next boot loads the installed driver. The
guest reports the driver update result and the available sleep states.
The BOT and HID topology and the S3 verdict stay as defined above.
Use one virtual processor on every XP QXL boot. With two virtual
processors under WHPX, QMP saw S3 and returned to running but the guest
stopped sending COM1 lines, and two post-wake desktop captures matched
pixel for pixel. The same uniprocessor topology was used for the
Windows 7 QXL proof.

Host checks cover the XP-only inputs, medium, command lines and install
order. A fresh overlay with the shipped package must show QMP suspended,
wake to running and a successful guest sleep call before the candidate
package is queued.

## Fixed UAS disk image

The Windows 7 baseline with UAS removable off reached the RDC UAS
binding check but found no drive letter containing UASHOLD.BIN. The UAS
image already contains one MBR FAT16 partition. The QEMU vvfat IDE setup
disk, BOT stick and original UAS image start with the same MBR disk
signature, 0xBE1AFDFA. Windows 7 can take an MBR disk offline when its
signature matches an online disk. The missing letter is consistent with
that collision. See [VDS disk offline reasons](https://learn.microsoft.com/en-us/windows/win32/api/vds/ne-vds-vds_disk_offline_reason).

For UAS removable off, set a distinct MBR disk signature when building
the UAS image. Keep the existing FAT16 partition, payload and removable
bit. UAS removable on keeps its original image path for comparison with
the completed readings. The IDE setup disk and BOT stick keep their
existing images.

A host self-test checks that the fixed UAS image takes the alternate
path and that only the four signature bytes change before qcow2
conversion. The queued Windows 7 baseline and candidate runs must reach
the UAS file on a mounted drive before measuring standby retention.

The [standby storage grid](../testing/power-standby-storage-grid.md)
records the completed control and candidate readings.

## Win32 logon helper

Use the Win32 E0HELP bootstrap for new power readings, under the
maintainers' decision for the Rig2 heartbeat and ordered relay. Keep the
matrix install as E0MLEG.CMD and the power phases as E0LEG.CMD. The
shared E0 and matrix preparers select the new setup files with --e0help.
Power requires that argument. A helper medium stages the four setup
files from tests/guests/guest/rig2 under their existing names and omits
E0POLL.BAT, E0POLL.CMD and E0RUN.VBS. Other staging paths can use the
existing setup files during the shared port.

The pinned reference E0HELP.EXE has SHA-256
6997cc438f4a3b484c64a92d85576e2eb092344ba2adfc0d8d6da7a53bce873f.
The preparer checks the pin before creating an overlay and records the
staged hash alongside the matrix's package hashes.
[Record 0153](0153-treeleg-receipt-relay.md) describes the TREELEG relay
in this build.

The helper keeps the E0LEG Run value or highest-level logon task and
reports BOOT and, on Vista and later, elevation on COM1. In a finite
boot it closes COM1 before starting the leg, leaving the direct markers
and log relays available to the existing reader. This includes the 98 SE
and ME matrix. The reference selects E9 only when E0STRESS.FLG selects
its SDRUN.VBS workload and E0E9.FLG selects E9 on 9x. That workload has
its own shutdown sequence and does not run the matrix phases.
The stress heartbeat and marker relay are separate from PSLEEP and PRUN.
The standby request, QMP wake and
reset window, per-device checks, and PRUN wake and exit proofs stay as
specified above. The NT setup keeps its QXL package staging.

xHCI98 has the same batch bootstrap gap. Its
scripts/vm-matrix/leg/XHSETUP.BAT:8 installs XHPOLL.BAT and
docs/contributing/runs/run-48.md:9361 records its CHOICE box going silent.
The archived note does not establish the cause.

The host checks verify setup selection, media contents and the retained
power leg. Rebuild the pinned helper, compare its PE bytes with the
reference after masking the timestamp and checksum, and run the native
pump check. Replay the archived COM1 and trace evidence and compare the
standby and wake verdicts with the existing results, including S4 boot
classification. Read the new bootstrap and confirm serial continuity
after it hands COM1 to the finite leg in a guest after the reference
shakedown.

## Modal watcher input

The matrix and power watchers require an archived dialog bitmap and, for
windowed dialogs, matching active caption or button decoration before
sending input. Screen colour and stability alone cannot authorize input.
A missing match saves a screen and logs "modal not recognised". Duplicate
unmatched frames can share one record. The text-mode media errors match
their own message and escape with the existing key. Existing restart and
Insert Disk captions retain their phase-specific answers. Each new key
after a change of controls or focus requires another screen match.

The r3 98 SE matrix host log at 254 s records Escape against the navy
desktop in screens/b1-w001-bluemsg.png. A host replay covers that capture,
the supported dialog templates, and a decoy. Run the power, E0 evaluator,
matrix and screen host suites and the two repository list and text checks.
No guest starts are needed for this change.

In r3 host.log there are 18 boot-1 Escapes, from 254 s to 442 s.
Replay all 18 via the retained evidence folder. Track fingerprints of
short caption and control crops and cite each PNG beside its fingerprint.
The opt-in watcher also covers setup and the pre-poller wizard paths.
Use the caption and the specific page for Found New Hardware, and remove
focus-switch and screen-saver probes. Match the active publisher question
and the install choice before issuing its click. Match the boot menu title
and selected answer before Enter. The existing WGA caption and active Close
match already meet the input rule. Task 7.1-R includes the first guest reading of these templates.

The setup launcher and signing-policy input sequences also belong to the
E0 rig. Apply the modal rule to the consent prompts and retire blanket
Escape used as focus preparation when launching a command. Shell commands
and explicit input-device tests are separate from modal responses and go
in the input inventory.

xHCI98's scripts/vm-matrix/lib/leghost.ps1:251-289 use a red-band
count for the unsigned-driver question and a click at the resting PS/2
pointer. The reading retains that input route and matches the active
publisher question and its Install choice before the click. The archived
interrupted-copy readings in docs/contributing/runs/run-45.md:4122-4137
in xHCI98 record acknowledgements of the disk error.

On 9x the foreground Add New Hardware Wizard, Insert Disk, its source
field, New Hardware Found with a source field, and System Settings
Change have distinct actions. In the XP and 2000 phase, match signing
and removal questions separately and recognise only the recorded pages
of Found New Hardware. Run, the signing settings, the elevation
prompts and the Win+X administrator console have their own templates.
The monitor checks the target again for each field selection, character
and final confirmation in a Run or copy sequence. Run retries select
any text left in the field before typing. The Driver Signing shortcut also requires the Hardware tab.
The 98 SE and ME matrix setup checks an archived desktop bitmap before
Win+R and checks the active Run dialog before each subsequent input.
The desktop comparison excludes the taskbar clock. The Vista, Windows 7
and Windows 8.1 elevation paths also check the desktop before opening
their shell menus. Windows 7 Start search matches its fixed edit-field
border and neighboring menu controls before each character and elevated
submission. The search text and search icon can change within the field.
The Vista Start-search and Windows 8.1 Win+X menu states lack matching
archive frames. The rig saves the screen and stops at the unmatched
state until an active template is available. The guest's Device Manager
property-sheet traversal still uses its established route.

Derived 9x rigs including byhand9x and the EHCI box keep their specific
restart and wizard handling. Generic questions have no default answer:
the watcher saves the unmatched screen and waits for a specific positive
match. The base E0 signing-policy keys use the selected guest layout.

The xHCI98 matrix launcher sends Win+R and its command in sequence
(scripts/vm-matrix/lib/leghost.ps1:455-459). Its launcher has the same
gap before Run input.

Replay the archived modal frames with
`python -B tests/guests/screens_selftest.py --modal-evidence <archive-root>`
using Pillow. The source PNG hashes are in
`sleepkeep/modal-source-sha256.txt` in the archive. The default host tests
need only the Python standard
library. The replay tests use captured screens, a copied-title decoy
and an inactive XP signing window. No capture is stored in the tree.
