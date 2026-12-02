# 0145. xHCI98 upgrade gate evidence

Scope: roadmap-release-2 task 13.17, the guest test rig.

Require a complete leftover summary and reconcile removal claims with
the final service and INF inventory. Identified xHCI98 residue in that
inventory fails even if the summary reports kept or pending items.
The installer summary
"upgrade: removals: some are left" fails the leftovers check and the leg
even if other evidence is clean or incomplete (maintainers). A terminal
rollback failure also fails this check when the final inventory still
lists xHCI98 entries. Apply the same inventory requirement when the
checked journal exhausts its retries with device entries left.
On 98 SE and ME include DevicePath,
the default xHCI98 directory and the recorded install directory. Read
the xHCI98 console log on every guest and reconcile it with the process
exit. On 98 SE and ME also read installation registry state, where
COMMAND.COM cannot report the installer's exit. Unknown devnode
status is unread evidence. Judge a 9x binding by its miniport or port
driver when supplied, with the loader as the fallback.
The USBSTOR BOT branch on 98 SE and ME may use USBNTMAP's IOS
port driver and the native DiskDrive child. Require the live branch
and the identified INF when the child has no driver value of its own.
An absent UAS fixture in a read device tree fails the binding check.
Missing inventory or unknown devnode status leaves the evidence unread.
A matching old INF or stale binding still fails the check.

Use each leg's expected UAS service before and after Setup. On
Windows 10 use UASPStor (maintainers), which both installers leave
in service. The controller must move to rdcuxhci, no devnode may
use the old drivers, and the UAS disk must
show UAS traffic. The package, driver behavior and guest placement stay
as before.

Budget each boot from its guest and recipe, with separate shutdown
time. The queue budget covers the longest path through all finish
boots and leaves time for staging overlays and collecting evidence.
Sweep only marked, inactive lane run directories older than two hours
with no reparse points in the path or subtree.

Exercise evidence omissions and contradictions using synthetic host
fixtures. Exercise failed launches, new tray windows, and failed window
raises with the observer's host self-test. Check that the explicit
removal failure fails by itself and alongside a clean removal summary
and inventory. Check the full queue budget, probe builds and both
wrapper preview paths. Guest readings remain with the queue.
Record the SHA-256 of every staged package and source file and each
rig program placed in the guest. Print the manifest file digest and
package file count independently of the check verdicts.

## Release-gate site configuration

The release-gate bridge stages each leg in its own standalone directory
and sets RDCU_X98_SITE to the site's JSON file and RDCU_X98_WORK to the
private work root. In this mode GUESTQ_MACHINE selects box3 with TCG or
local with WHPX (TCG for TCG-only guests). The queue still enforces each leg's assigned machine.

The site supplies top-level python and qemu executable paths and a
bases directory. Each leg keeps its base filename from legs.json.
A leg that needs a CD takes its ISO from isos by guest. An absolute ISO
path is used directly and a relative ISO path is resolved under bases.
Report missing or invalid site configuration with exit 4. A work
override requires a site file. Results and the wrapper log stay in the
standalone stage for collection.

With both overrides unset, keep the existing stage-derived placement
and paths, including the standalone previews for both placements.
Compare those previews with the previous wrapper. Exercise both site
placements, relative and absolute ISO paths, and invalid or missing
site settings with the host tests.

## Legacy source preparation

Use the native 98 SE and ME wizard preparation boot before the xHCI98
console run, with no USB children until the source installation is
complete. ME uses the verified SweetLow base and starts with the OS
issue rig's eight high-speed ports and reset-to-stop restart. Later
boots expose four high-speed and four SuperSpeed ports for the
StoreJet UAS fixture. Hotplug creates this model detached. Set
its attached property and verify a 5000 Mb/s link before judging
the guest binding. In the ME present leg
and the 98 SE x98gone leg, the uninstall start exposes only the
high-speed ports and adds the USB hub and keyboard after the desktop
probe starts.
Confirm the native PCI wizard before that probe on 98 SE. Initialize a BOT
stick under xHCI98 on ME before the first UAS attachment, as the
source installer directs, and keep that boot's disk evidence. On Windows 2000 cancel the native device
wizard before the source console run. Match the older 2000 readings
by selecting Ignore through native System Properties. Complete
the native drive wizards on a distinct source boot before Setup. In all three cases the host
must verify and capture the active title for each key. The 98 SE
source preparation may give the native file-copy prompt the Windows
CD path. Capture each answer with its phase. During RDC Setup on
98 SE, answer only the confirmed Windows CD copy prompts. Keep
the guard off on subsequent starts.

For XP use the driver's Warn policy. The signing companion checks a
pinned Setup process tree, exact title, class and button captions, and
the device label or the outstanding staging log entry. Keep the
unanswered dialog and its logs on timeout. Match the title guard with
host tests and verify the prompt and per-driver consent in the guests.

The host OCR image excludes the bottom-right 64 by 30 pixel clock slot
when the XP Luna taskbar is visible. Mask the slot before OCR so its
glyphs cannot skew the recognition of other text or be included in a
dialog line. Preserve the original frame for screenshots and visual
classification. The host detects text-mode modals by screen pixels on
98 SE and ME. XP signing confirmation uses the native window checks
above. Replay a captured XP desktop with the clock and verify that
text outside the slot remains readable.

## Windows 10 UAS fixture trial

Run the native N0 reading with the StoreJet emulator model, using the
same marked image through its built-in SCSI disk. For this trial match
the model's VID/PID and require the same started UASPStor binding,
command trace and data transfer. The stock fixture read native UASPStor problem 10 and no disk
child. The StoreJet native N0 read a started UASPStor protocol 62
device and its SCSI disk child, command activity and successful
read-back. Use the StoreJet fixture and keep UAS in the gate.


## Ordered logon and late-device evidence

Use the rig2 Win32 heartbeat and ordered markers. Keep each upgrade
phase and its begin and done receipts. Preserve raw COM1 and 9x
debugcon plus host-timed helper records. A shutdown after a recipe
completion is a separate reading. Treat an older DOS heartbeat timeout as a rig artefact.

On 98 SE and ME, attach late storage in its own boot. The native
wizard must name a fixture device before the host can answer.
Confirm the active title and keep the screenshot of each answer.
Restart before reading A1. Resolve the Setup CD source and staged
USBD.SYS relative to the drive letters actually read in the guest.

Exercise delayed marker delivery and framing on the host. Replay the
saved upgrade and resume readings. Verify the independent menu
verdict and title-guarded wizard sequence with host fixtures.

## UAS binding and Tree menu verdicts

On each upgrade leg read the live UAS transport and its disk child
before and after the final replug. On 98 SE and ME a started ESDI
disk with the Windows disk INF belongs to RDC when its live parent
chain includes the RDC IOS disk and the bound RDC UAS device. Windows
2000 and later expose a disk-class SCSI child. Record the bindings and
reject old xHCI98 bindings in Enum, even when the device is absent.

Read and judge the installed Tree's Action > Safely Remove menu after
a successful finish on 98 SE, ME, 2000, XP, 7 x64 and 10 x64. Select
the live UAS USB node and its RDC IOS disk on 9x or its disk-class
SCSI child on NT. Read InstallDir from the native installer's registry
view. Prefer a main window owned by the launched process. A successful
second launch may hand off to the running tray. Allow a short wait for
a newly opened main window from that tray. A main window already open
before launch cannot supply the reading. Read the menu state without
keys or command invocation. A captured disabled menu or an observation
naming a different instance fails. Missing menu or screenshot evidence
leaves the gate incomplete. Keep per-selection screenshots with the raw
results. At the release gate, verify the same evidence along with the
challenge and both independent disk readbacks.

Use present and late fixtures on all six systems. Test missing,
contrary and successful evidence on the host, including the native
ESDI chain, both menu states, and the gate's replay of the raw evidence.

At the release gate, retain an unexplained nonzero standalone exit as
a failing check, even with otherwise passing or unread evidence. Exit 1
is the standalone rig error. Exit 4 covers preflight refusal or a runner
receipt with an incomplete verdict and an unread check. A recorded rig
error, heartbeat loss, stall episode, or explicit source premise failure
also explains an exit 2. Independent false checks still fail in those
cases. A host replay uses the actual standalone runner's JSON output
and rechecks the raw evidence for both Windows 10 modes.

## Control shutdown and bootstrap handoff

The ME BOT-only control records the challenge write and read-back, flushes
the tagged volume with the 9x level-zero logical volume lock and unlock,
then requests host removal of that fixture. The guest confirms that its
BOT marker is gone before requesting shutdown. The rig requires this
receipt and verifies the bytes on the detached disk before RDC Setup.
The offline gate requires the host removal and guest confirmation
notes in order, and compares both read-backs against the 64 KiB
fixture challenge. The RDC-installed shutdown still requires a
clean guest exit.

xHCI98: same gap. Its run-36 S5 investigation records the same ME VMM
loop with xHCI98 and with inbox UHCI and USBSTOR. A prior file read did
not always avoid it. The xHCI98 matrix can end guests at poweroff, and
its stor98 VWIN32 test documents the level-zero lock as the 9x writeback
operation. The upgrade control uses that operation before fixture removal.

An unclean shutdown records the terminal screen while QEMU is still
running, tails of the available E9 and serial streams, and whether the
uninstall had requested a restart. The offline gate checks for the
retained files and identifies missing shutdown evidence. The RC2 98 SE present
stall after uninstall exit 3 resembles the recurring 98 SE VMM stalls.
It has changing instruction pointers and does not meet the stable
signature in record 0149. Keep the bounded wait and stop the leg as
incomplete. Do not power-cycle and continue this boot as a flake.

On Windows 2000 the seed resolves the recipe medium, then starts the
helper executable directly from that medium with its directory as the
working directory. The bootstrap logs the path and closes COM1 before
creating the process. Failure to flush the path note is diagnostic.
A nonzero bootstrap dispatch exit before the helper starts, including
from START on 98 SE and ME, stops the leg. If process creation fails,
the bootstrap reopens COM1 to log the error. The helper's boot marker
confirms a successful handoff. The failed RC2 boot reported exit 999
and an inaccessible E: dialog before the first helper
heartbeat. The old command used CMD START, and the old exit alone could
not distinguish an evidence-file, process launch or wait failure. The
direct handoff removes shell dispatch from this boot.

Host tests exercise the ME recipe and detach handshake, the pre-worker
bootstrap diagnostics, and the shutdown failure receipts. Guest proof
requires the ME detach receipt and clean exit, the Windows 2000 path,
process creation and worker markers, and the independent clean final
shutdown.

See the [xHCI98 upgrade readings](../testing/upgrade-readings.md#rc2-release-gate-readings)
for the RC2 release-gate evidence.
