# xHCI98 to RDC guest upgrade readings

These legs extend the installer upgrade readings in
[The upgrade](../../installer/README.md#the-upgrade) with two drives,
late arrival, and an uninstall reading. They use the xHCI98 3.6.0.0
release directory and an extracted RDC release or a make_pkg.py folder.
The guest scripts use an IDE staging disk and a private startup overlay.
The host answers the confirmed native PnP window on 98 SE, ME
and 2000. The title guard saves evidence before each key.

| Legs | Windows | Placement |
| --- | --- | --- |
| 98se-present, 98se-late, 98se-x98gone-late | 98 SE, one processor | box3, TCG |
| me-present, me-late | ME | box3, TCG |
| 2000-present, 2000-late | 2000 SP4 | box3, TCG |
| xp-present, xp-late | XP SP3 | Local WHPX |
| 7x64-present, 7x64-late | 7 SP1 x64 | Local WHPX |
| 7x64-present-nostreams | 7 SP1 x64, every controller streamless (`RdcUsbXhciStreamsOff` `2` machine-wide before RDC Setup, as the ASM1042 is by its quirk), the StoreJet UAS fixture with its Bulk-Only alternate, attached across the finishing start (issue 0089) | Local WHPX |
| 7x64-present-rbfail | 7 SP1 x64; after stage 1 a critical device entry naming `xhcicm` fails the finish's check, and xHCI98's controller INF deleted from the driver store fails every device restore (issue 0089): the Tree's value and the uninstall entry must stay removed | Local WHPX |
| 7x64-present-uasredo | 7 SP1 x64; after stage 1 the UAS drive's device key names a filter service that does not exist (written by SYSTEM), so rdcuas does not start on it at the finish (issue 0089, the maintainers' decision refining Q2258): the controllers kept with no rollback, the drive's node removed and reinstalled by Windows after xHCI98's removals and working, the result naming it, and the Tree and uninstall entry gone | Local WHPX |
| 10x64-present, 10x64-late | 10 x64 | Local WHPX |

Windows 98 SE has no uninstall finisher, so the rig reads the give-up
path on Windows 2000 only.
The Windows XP x86 installer has the same uninstall journal and
finisher. The rig would need XP-specific wizard handling to capture
and answer the prompt for an `xp-giveup` leg.

The optional give-up leg uses the Windows 2000 present-leg setup.
Select it for a rehearsal with `--suites upgrade --suite-legs upgrade=x98-2000-giveup` in
`release-guest-gates.py --rehearsal`.

| Standalone leg | Gate leg | Placement | First boot | Retry boot | Job |
| --- | --- | --- | ---: | ---: | ---: |
| 2000-giveup | x98-2000-giveup | box3 (remote-tcg), TCG | 5180 s | 1995 s | 577 min |

After REMOVE arms the uninstall journal, the final recipe imports
FINBLOCK.REG to make the automatic rdcufin service depend on ClipSrv
and disable ClipSrv (Start=4). ClipSrv is the Windows 2000 ClipBook
service and normally starts on demand. The disabled dependency blocks
rdcufin at the next boot while its identity still matches the journal.
FINBLOCK.REG sets rdcufin's ErrorControl to Ignore for this boot so the
expected startup warning cannot obscure the wizard.

The uninstalled recipe sleeps 240 guest seconds while the keyguard
withholds input. At the ready marker the keyguard confirms the native
Found New Hardware wizard and saves screens/uninstalled-before-net-start.png.
The recipe allows 10 guest seconds for this check, then imports CLIPDEM.REG
to set ClipSrv to demand start. CLIPMODE.VBS applies the same change to
the running Service Control Manager through WMI, since SCM loads the
disabled setting at boot. Running net start rdcufin then starts its
dependency and the finisher with the wizard still pending. The recipe
sleeps 660 guest seconds after net start returns. The finisher's
ten-minute wait runs during this hold.

The recipe captures U1, the journal, the legacy node and the service's
log from C:\RDCUINST.LOG. It then imports FINREST.REG to delete
rdcufin's dependency, restore its normal startup error handling, and
restore ClipSrv to demand start (Start=3).
At the capture marker the keyguard saves
screens/uninstalled-unanswered-wizard.png if the wizard is still open.
It has 240 guest seconds to answer before shutdown. The first boot
budget includes 910 extra host seconds for TCG across the wizard and
finisher waits and 840 seconds for the two additional commands.
The uninstalled2 boot starts the finisher automatically and uses the
normal keyguard and the 480-second finish wait, then captures U0. The boot budgets are recipe
deadlines before the shutdown allowance.

`giveup-read` requires a new give-up line, the unanswered wizard
screenshot, the pending journal, the pending trigger and a U1 log
free of "identity changed". Windows 2000 uses the `rdcufin` service and must also pass
`node-removed-at-giveup`. Its first log must record removal of
`ROOT\LEGACY_RDCUFIN\0000` and its first registry dump must show the key
absent. `retry-finishes` requires a new completion line,
an absent journal and a passing `uninstall` check from U0.

These are the requested systems supported by xHCI98's installer.
Windows 2000 needs SP4. Windows 10 needs xHCI98's /usb switch for
the USB drivers. The x64 startup runs bcdedit and restarts before
installing either test-signed package. The pinned 98 SE base already
has NUSB 3.3. ME and NT use their own USBSTOR for Bulk-Only.
xHCI98's default UAS selection and Tree startup are exercised.
The source step runs the console binary directly with INSTALL.BAT's
arguments and saves both its exit and C:\X98INST.LOG. On Windows 2000
and XP, a first start with no xHCI controller prepares the private
overlay for unattended device detection. On Windows 7 the private
seed selects normal startup through its BCD store.
On XP, stage the built xpsign.exe beside probe86.exe. It can accept
the pinned source installer's INF staging warnings and the QEMU
hardware signing warnings for the controller, root hub, QEMU hub
and UAS disk when their controls match. It records
the prompts and console exit and sends no keys. For RDC Setup it pins
RDCUWIZ and its process tree, verifies the hardware names or the
pending INF in Setup's staging log, and records each Continue Anyway
answer under the existing Warn policy. The rig keeps the foreground
screen and Setup and PnP logs when a prompt blocks Setup.

The RDC commands use RDCUWIZ.EXE on 98 SE, ME, 2000 and XP, and
RDCUWZ64.EXE on 7 and 10. These are the window binaries SETUP.EXE
starts. They give the engine exit code to the waiting probe.
The switches are /unattended /upgrade, /unattended alone for
98se-x98gone-late, and /unattended /upgrade /usb on 10. The same
window runs /unattended /uninstall /yes. On NT, exit 4 causes one
restart and a second invocation, with its own exit marker and a log
capture. The gate requires exit 0 on that invocation and checks the
uninstall inventory after it. The RDC package selects UAS
by default where offered. The Windows 10 legs expect Windows' own
UASPStor before and after Setup (maintainers). The other legs expect
xhciuas before Setup and rdcuas afterward. Every leg
requires a switch to rdcuxhci, real UAS traffic and no old devnode
bindings.

The present legs keep both disks attached at Setup. The late legs
first bind both disks under xHCI98, then start with the disks absent
and run Setup. The x98gone leg first binds both under xHCI98, runs
its uninstall, starts with the disks absent and runs RDC Setup as
a new install. The late legs attach the disks after the upgrade
trigger clears. Each leg unplugs and plugs the stick at the last
start, then uninstalls RDC and reads another desktop start.
The 98 SE and ME legs begin with a separate setup boot that walks the native Add New
Hardware Wizard, with the controller empty through the xHCI98 install.
ME uses the SweetLow base and eight high-speed ports from the OS
issue rig for its initial controller-only boots. The 98 SE and ME
storage boots expose four high-speed and four SuperSpeed ports,
with the StoreJet fixture on SuperSpeed connector 2.
The host attaches the StoreJet object after QMP creates it and
checks its negotiated speed in QEMU's USB inventory.
The ME present and 98 SE x98gone uninstall starts use high-speed
ports and add the hub and keyboard once the probe starts. The 98 SE start can
clear its confirmed native PCI wizard before the probe. A ME boot with only the keyboard and BOT stick prepares
IOS for the first UAS disk, as xHCI98's console log directs. Before
shutting down that control, the guest flushes the tagged BOT volume,
the host removes the fixture, and the guest confirms the marker is gone.
The host checks the retained read-back and the detached disk's challenge
before RDC Setup.
The seed starts X98BOOT at logon. It dispatches the rig2 Win32 helper
and exits. On Windows 2000 X98BOOT starts the resolved helper executable
directly. It logs the path and releases COM1 before starting the
helper. If process creation fails, the probe reopens COM1 to report
the error. The helper's boot marker confirms the handoff. Regenerate
the matching startup seeds when staging rebuilt probe binaries.
The helper starts the separate phase recipe, relays its
markers in order, and emits heartbeats on 9x debugcon or COM1.
It requests shutdown after the worker exits successfully and the
ordered terminal marker has been sent. A failed shutdown retains a
terminal screenshot when QEMU is still reachable and the available
debugcon and COM1 tails. After a 98 SE uninstall requests a restart,
a stalled shutdown still leaves the leg incomplete.
The rig attaches scheduled
devices ten seconds after QEMU
starts, once it has observed the SeaBIOS disk handoff. On 2000 the guard cancels the native Found New Hardware Wizard
before the console installation, then restarts with the controller
still empty. The Windows 2000 preparation selects Ignore through
System Properties using confirmed titles. After the source install,
a dedicated start clears native wizards for the two drives and lets
the guest restart before running RDC Setup. The 98 SE copy dialog receives the CD's WIN98 path after title
confirmation. When the CD letter changes, a private stage can
supply the Windows 98 SE 4.10.2222 USBD.SYS under
fixtures/win98/usbd.sys. The rig checks its SHA-256 and offers it
from the IDE staging disk during RDC Setup. The source installation
uses the Windows CD path. During RDC Setup, only the confirmed 98 SE Windows CD prompts can
receive a response. The rig records each answer in the phase result.
Device-at-power-on coverage remains open on those two systems.
The Windows 10 leg records the native stack and reads both drive
markers before either installer runs. It uses the usb-uas-storejet
model with its built-in SCSI disk and the same marked image.
The generic usb-uas fixture showed native UASPStor problem 10 and
no SCSI disk. The StoreJet fixture starts and transfers data under
the native stack, so the UAS checks apply. A site running any StoreJet leg
supplies a QEMU executable that implements usb-uas-storejet.

The result names the Setup exit and log, xHCI98 leftovers and their
log claims, the live and registry-only bindings, UAS binding and
transport, drive letters and SHA-256 read-backs, competing INFs,
Tree Run values and process, and uninstall state. The 9x probe joins
Enum Driver to Services\Class for NTMPDriver, DevLoader and InfPath.
The IOS disk bridge uses PortDriver when NTMPDriver is absent. The
binding check uses DevLoader when both driver values are empty.
On 98 SE and ME, the probe saves the xHCI98 console logs and reads
HKLM\Software\xhci98\InstallDir to check source install and removal.
Its INF inventory includes DevicePath, C:\XHCI98 and the recorded
install directory, even if Setup subsequently clears the record.
The NT probe reads Enum Service and the Control\Class INF name. Both
compare the registry with the live Configuration Manager tree, read
the process list and Run values at logon, and snapshot the contents
of relevant OEM INFs. The USB keyboard is read by devnode status.
The host verifies the marker file's random payload on each guest's
read-back copy and directly in each disk image. Missing evidence
gives NOT-READ and a rig fault gives RIG. PASS requires every check.
The result records SHA-256 for each file in the staged RDC and
xHCI98 trees and for the rig programs placed in the guest. The
wrapper log includes the manifest file's SHA-256 and package file
count even when a guest check fails.

Stage a candidate as `pkg/<tag>` beside `x98leg.ps1`. Include
`tests/guests/placement.json` under the staged `rig/` directory. Use
`x98leg.ps1 <leg> <tag> -Print` to see its queue command and ask
the lane to run the matching guest job with that tag. The shipped
0.1.1.0 package uses tag `011`. Keep each package complete, including
its manifest, SETUP.EXE and public signing certificates where supplied.
The published bases are read-only. Startup seeds are tied to their
base and probe by SHA-256. The wrapper keeps the result, logs and
screens by queue job ID and removes the private run disk images.
At the start of a queued run it also sweeps its marked, inactive
run folders older than two hours. It skips folders with reparse
points and leaves active runs and unmarked folders in place.

The release-gate bridge sets `RDCU_X98_SITE` to the site JSON file and
`RDCU_X98_WORK` to the private work root. Set both together. In this
mode `GUESTQ_MACHINE` must match the site's `queue_machine`. The
site placement selects TCG for `remote-tcg`. Box2 uses TCG for
TCG-only guests and WHPX for capable guests. Local placement uses WHPX
for capable guests and TCG for TCG-only guests. The wrapper rejects a site `accel` value
that conflicts with the resolved accelerator. The site JSON supplies
`python` and `qemu` for the
executable paths and `bases` for the directory containing the base
filenames in `legs.json`. StoreJet legs on `box2` use `qemu_storejet`.
The standalone queue defaults apply to a site without `placement`.
For a leg that needs a CD, `isos.<guest>` specifies the ISO. Use an
absolute path or a path relative to `bases`. The Windows 98 SE key is
`isos.98se`. Missing or invalid site configuration exits with code 4.
The run uses `RDCU_X98_WORK/<id>` for temporary files and keeps
`results/<id>` and `logs/<id>.log` under the standalone stage.
With both overrides unset, the stage location selects the standalone
paths using the remote roots in the placement table. The box2 tree
previews the guest's accelerator and requires a gate site for a queued
run. The standalone `-Print` command also accepts `-Placement` and
uses Python from PATH if the target Python path is unavailable.
In site previews, `GUESTQ_MACHINE` takes precedence over `-Placement`.

Boot budgets include an OS-specific startup allowance, recipe sleeps,
420 seconds per command, 45 seconds per disk write/read-back, and an
overhead margin. Queue limits cover up to five finish boots, shutdown
allowances, and at least ten minutes for host preparation and evidence
collection. The TCG legs have longer startup allowances.

Build the guest programs with `build_probe.cmd`. Stage
`x98hb.exe`, `work86.exe`, `work64.exe`, `x98tree.exe`, and `x98tree64.exe` beside
the seed-matched probes. Run `seed.py fixtures`
once to make the UAS, BOT and evidence disks. Run `seed.py overlay`
for each base and point it at the probe for that architecture. On
9x it appends the probe to WIN.INI's run list. On NT it adds a
Startup command, using the existing desktop logon. On the two
x64 overlays only, the seed sets the consent policy for the test
administrator so Windows can elevate the scripted probe without
keyboard input. The seeds do not preinstall either driver.


On 98 SE and ME late legs, a separate boot attaches the two fixture
drives. The guard confirms the active wizard title, matches the fixture
on its welcome page, and follows the best-driver search through the
existing DevicePath. Each answer has a screenshot. The next boot
records A1's binding, disk child and drive letter.

After a successful finish on all six guests, A1 reads the installed
Tree's Action > Safely Remove menu on the fixture's USB device and
its RDC IOS disk on 9x or SCSI disk child on NT. The probe selects
each instance by its live devnode ID, queries the menu state by window
message and saves the selected-node screenshot. The Tree draws no
separate row for a disk, so when no node carries the disk's own ID the
disk reading takes the fixture's USB port row, the one owner node whose
details open with "USB port" and list a Disk drive among the devices
that stop with it, and the result names the disk's ID with a second
line naming that owner. A captured disabled
menu or an observation naming a different instance fails the check.
Missing menu or screenshot evidence leaves it unread. The upgrade
checks also report the UAS transport and disk-class bindings in A0
and A1. The wrapper keeps the challenge, both disk-image reads, and the
guest copies for offline judging.

The standalone wrapper exits 0 on PASS, 2 on a failed check, 4 when
evidence is incomplete, and 1 for a rig error. In bridge mode the
release gate collects the same standalone result by queue ID and
rejudges it from the evidence.

## Power-off stalls on Windows 98 SE and ME

A guest that does not switch off at the end of a boot (the "Windows is shutting
down." logo, or ME's black screen) is a failure of that boot ("did not shut down
cleanly"), with the screen, the 60 s and 300 s register dumps and the shutdown
tails kept. One exception: in the boots that run before RDC's Setup (`source`,
`prime`, and on ME `me-bot`), a guest that is still running when the wait ends is
cold-stopped, recorded as `cold_stop` ("<boot>: stock <system> power-off stall before
RDC, cold stop", issue 0074, with the screen and the registers) and the leg goes on.
A QEMU that exited with a code is a failure in every boot, and so is a stall in any
boot from Setup on. See [issue 0074](../../../../docs/issues/0074-me-post-install-power-off-hang.md);
xHCI98 treated such hangs as driver defects and has no cold stop for 98 SE or ME (its
rig quits a Windows 2000 guest without ACPI at "safe to turn off").

A leg that fails only by such a stall after Setup is run once more by the gate's
`run` mode, on a fresh overlay, with both runs recorded; a second stall fails the
leg (task 11.59; [the gate README](../../gate/README.md)).

## Snapshot resume

After each clean boot of the main sequence (`pnp9x`, `pnp`, `pnp2000`, `sign`, `source`,
`me-bot`, `w2k-drives`, `prime`, `setup`, `F1` to `F5`, `late-pnp`, `final`; the
uninstall's own boots are left out because the reading code between them adds to its
records) the rig can keep a cold copy of the leg's working folder and its own state, taken
with the boot's QEMU gone (task 11.61; the model is the ww51 reading rig's phases and
snapshots, as the shared library `rigcore/resume.py`). A later run resumes from it and
makes only the boots after it.

- `--snap-dir DIR` keeps the snapshots in DIR (outside `--work`, which the wrapper deletes),
  the newest `--snap-keep N` (default 3). The wrapper passes it as `DIR\<job id>` when
  `RDCU_X98_SNAP` is set.
- `--resume-store DIR --resume-from TAG` (or `latest`) resumes from the snapshots an earlier
  run kept. The wrapper passes both from `RDCU_X98_RESUME_STORE` and `RDCU_X98_RESUME_TAG`.
- The snapshot holds the working folder except `medium/PKG`, `medium/X98` and
  `medium/W98CD` (staged again from the same inputs), and the rig's state: the result
  record, the boot list, the run token and the xHCI98 install directory. A resume refuses
  unless a fingerprint of the leg, the package, xHCI98's files, the rig's guest-side tools
  (the hashes `stage_payload` records), the seed receipt (which carries the base's hash) and
  the three fixture images is the same; it names what differs. Every copied file is hashed
  at the save and again at the restore. A boot that did not end PASS, or whose copy failed,
  keeps no snapshot, and a full disk does not fail the leg.
- The resumed result carries `resumed_from` (the stage, the snapshot and the boots not run
  again). The rig's own Python can change between the run and the resume, which is what the
  resume is for; a change to the guest-side tools or the package cannot.

