# 0149. Guest release gate verdicts and cut identity

Status: agreed by the maintainers for roadmap task 13.17.

A false check reported by a suite judge makes the leg FAIL. A passing
verdict requires every named check to be true and each flake ID to be
allowed by that leg's suite definition. PASS with an allowed flake
becomes FLAKE-PASS.
FLAKE-PASS without a flake is INCOMPLETE. Judge errors, including a
judge calling sys.exit, leave that leg INCOMPLETE. An error outside leg
judging exits 3, keeping exit 1 for product failures.

When collection retrieves result.json from an ended job, the engine
judges it even after a rig exit or abnormal queue state. A failure in
the evidence stands. A passing result is incomplete if the queue
reports an abnormal end, an evidence fetch error, or an exit code
inconsistent with success. Passing collected evidence requires queue
state done and exit 0. The wrapper's recorded exit must agree with the
queue exit. Active jobs remain incomplete. A folder candidate needs
its staged ZIP hash for offline judging. A suite with zero required
legs is incomplete.

New submissions and runs record the build commit and the unsigned
payload inventory hash. An unsigned base-download folder can supply its
own payload inventory. The cut re-judges retained evidence offline,
matches the build commit and compares the unsigned payload hash. The
candidate hash identifies the package used by the gate. The receipt,
verdict schema and suite aggregation rules stay as before.

Round and owner names use the same syntax. The output directory has a
lock for concurrent submissions. After the queue, plan, judge paths and
site structure are accepted, submission creates a persistent
<round>.lock in the local stage root, even for remote-tcg-only rounds.
The file records the output path and survives staging or queue errors
after reservation. An existing round marker requires a fresh name.

Host fixtures cover judge errors, false and unread checks, flake IDs,
the queue and evidence combinations, submission identity and locks,
and offline re-judging. A remote-tcg-only refusal leaves a round marker that
blocks a retry from a different output directory. Mutated engines
exercise the verdict rules, including flake consistency.

## Required upgrade paths

The maintainers decided that 0.1.1.0 was never public, so an upgrade
from it is outside the release gate. Keep that package as an old-driver
control. The native upgrade legs remain selectable with --legs and need
previous.zip when selected. Open Windows 98 SE shakedown rig items include
CDC serial and XUSB gamepad binds returning error 2 and RDC storage
roles left unmet when Setup keeps NUSB storage. See the Shake8 evidence in
[the shakedown record](../testing/guest-release-gates-shakedown.md).
These items affect the optional control runs.

The required upgrade legs exercise migration from xHCI98 3.6.0.0
through the bridge. Plan, submit and run default to those required legs.
Both Windows 10 xHCI98 legs are required. They accept UASPStor (maintainers).
A missing include produces a required INCOMPLETE placeholder. An omitted
required leg also leaves the gate INCOMPLETE unless another required leg
fails. The previous RDC ZIP is unnecessary for the default upgrade run.
The stress suite continues to gate fresh installs on Windows 98 SE and XP.
Separate installer readings cover first installs on Windows 7 x64 and
10 x64 on earlier test builds.

Host checks exercise default and explicit selection, the previous ZIP
requirement, the missing include, and verdict aggregation with incomplete
or failed native evidence. Offline replay of the Shake4 and Shake6 native
runs must leave the upgrade verdict INCOMPLETE because neither ran an
xHCI98 leg.

## Native upgrade startup and input receipts

Put the recipe protocol marker before every operation. The startup
probe acknowledges it on COM1 before Setup can run. This catches a
previous probe and seed staged together even when their hashes agree.
Record the verified startup identities with the result. On XP the
released MIDI INF still needs its manual model for the previous
binding. Select the released CDC and GIP gamepad models by compatible
hardware ID from their single INFs. Record each binding attempt and
its return before collecting the baseline. The previous identity
check still has to pass before candidate Setup. Host tests check the
profile paths and the serialized GIP binding command.

The xHCI98 batch calls SHExitWindowsEx with SHUTDOWN | FORCE
(scripts/vm-matrix/leg/LEG9X.BAT, off label). The 98 SE upgrade probe
launches that shell command asynchronously. The direct call repeatedly
left the guest at the desktop without a return receipt. Record the
shell request and the launch result on COM1. The judge requires a
successful launch receipt for the shell route and retains support for
the earlier direct-call receipts. NT keeps its existing shutdown call.
Require guest-shutdown and a zero process exit from QEMU for each
98 SE phase identified by its retained native protocol 2 transcript.
Read the transcripts even when a phase is absent from the result steps.
A timeout needs the known VMM signature to qualify for FLAKE-0031. Host
checks exercise absent, failed and successful shell launch receipts
with both QMP and VMM evidence.

xHCI98's elevated-window recovery changes focus and looks again
(scripts/vm-matrix/lib/legwin.ps1, first installer page). The upgrade
probe recovers focus on its own window, confirms it in the guest,
and paints a known pattern in the client area. For each character
the host checks the current screen at the reported coordinates before
using the USB keyboard. An unread window leaves the check incomplete.
A confirmed read with a missing or wrong token after input still
fails. Keep the before and after driver image hashes with the result.

Host checks replay stale probe receipts, the idle shutdown samples,
QMP shutdown reasons, window guard failures and the token verdict.

## Shared stock pins and upgrade fixture shutdown

The stress runner validates basename pins against the stress and
native upgrade suite base lists and the site ISO names. It checks
the digest of each selected input that has a pin. Unknown or
path-shaped keys fail before boot.

A USB redirection reset at a message boundary can be an orderly
disconnect after the current probe emits its done marker or
shutdown request. A zero QEMU exit alone does not establish phase
completion. Host teardown also closes idle connections. Gamepad
receives check the stop flag at the message boundary. A gamepad reset
before the fixture announces attachment is a rig error, including
during host cleanup. A reset observed
during a live phase or with an unfinished message or queued reply is a
rig error. Classify the reset where it is observed, before later serial
and process state can obscure a live failure. The separate 98 SE shutdown receipt
still needs a QMP guest-shutdown event. Read QMP events while QEMU
is running. A reset ends the read and leaves any missing event unread.

Host checks use the shared site's pin shape and loopback USB
redirection sockets, including resets while a fixture owes a reply.

## Stress Quick Save timeout receipts

Use the TREELEG hotkey action receipt from the pending Quick Save
invocation and the host timeout screenshot to attribute an unfinished
action to the Tree. A relay request or a child BEGIN without that
action leaves Quick Save unread and records a helper diagnostic.
The pinned E0HELP relay is unchanged here; a relay that drains TL.OUT
during the child wait needs a new E0HELP pin. The host's step
deadline and report capture criteria remain in use. Host fixtures
check request-only timeouts, action timeouts and stale action receipts.
The relay change and its pin are recorded in
[record 0153](0153-treeleg-receipt-relay.md).

## XP stress storage readiness

On XP the storage fixture can expose a marker before its first volume
installation finishes. The install can then withdraw the letter while
the workload starts. After a plug request, wait for SetupAPI to report
no pending installs before probing the drive. Identify the fixture by
reading its expected marker twice through the current letter at least
two seconds apart. QueryDosDevice must identify the same current target
around both reads. Check again for pending installs before the second
read and before accepting the pair. Repeat within a single
readiness budget capped at 120 seconds.

If CMP_WaitNoPendingInstallEvents times out or fails, the rig records
RIG STORAGE and the leg is INCOMPLETE unless an independent check has
failed. If the PnP queue is empty when the budget expires and the marker
has not settled, the step reports its existing mount failure. After a
physical unplug, wait for QueryDosDevice to report the old letter
absent. A letter still mapped at expiry with an idle PnP queue is also
a product failure. The guest stops before attempting another plug
after that failure. It bounds the helper process above the helper's
own watchdog and records a rig error if the process exceeds that bound.

Host checks exercise the readiness and removal results, including the
reported failures for hot-plug, copy and restart, and replay prior
evidence with and without the timing lines.

## Stress liveness and dialog evidence

The measured boot uses the pinned native helper. A dedicated reader
timestamps complete records on both E9 and COM1 with the host monotonic
clock while screen handling runs. Check queued gaps before dispatching
the first resumed marker, and check open silence against the latest
completed scan of both transports. Guest tick gaps from 5 s to under
30 s are warnings. A gap of 30 s or more on either clock fails liveness.
At a live stall, collect screens, CPU registers and IRQ state. XP resumes
workload evidence gathering only if helper traffic returns during the
initial diagnosis. Windows 98 SE and ME retain the 300 s recovery watch.

Record each stall's boot, active step and cycle, classification, duration
and evidence paths. A gap that closed before live diagnosis has UNKNOWN
classification and the timed receipt archive. A recovered stall fails
the measured step as STALL-RECOVERED and preserves the separate workload
result. The judge rejects any helper-stall-recovered row in the counted
boot. The ring-0 and text-mode modal evidence rules still apply.
Archived DOS poller legs keep their original rules.

An active Tree refusal that says the device list changed may be
acknowledged after confirming its caption, message and OK control.
Its recheck protects the stop call in xHCI98's Tree as well. A refusal
fails the outstanding eject check. On 98 SE retain the returned Tree
text from a failed eject alongside its exit code.

Signing and hardware wizard keys retain live caption confirmation.
The 98 SE stress observer gives the active Copying Files caption
precedence over the Explorer menu and address toolbar fingerprint.
A persistent dialog-shaped window with an unknown caption still raises
a rig error. XP hardware wizard keys confirm the active caption strip
and page at the send boundary. After Alt+T the observer reads the page
again before choosing the Enter target. Finish ends the current walk,
so a new wizard starts with its own Internet-search choice. Host replay
covers the copy prompt in front of Explorer, the Internet choice, a
page change after Alt+T, and loss of caption focus.
CrystalDiskMark keys require a live matching active benchmark caption
and screen. Host cases verify both sides of each liveness threshold,
98 SE recovery, and the active, inactive and crash screen decisions.

## XP stop retention and dump evidence

Observe the standard XP STOP and Driver Verifier I/O pages on every
boot, including setup, install and shutdown. Inspect the screen before
classifying any helper stall and again before teardown. The input
guard checks the active target again at the send boundary and before
each typed character. A recognized stop or navy XP text page withholds
input and is retained with the overlay. A stop supersedes heartbeat and
modal classifications. A navy page may become readable while the
observer waits for dump completion.

Require two distinct consecutive captures of the same fully drawn
stop identity and independently read the retained frames. Archived
observer pairs and earlier wizard captures can provide matching
evidence from one boot. Retained dump completion belongs to the boot
and step that supplied the stop. A confirmed stop yields BUGCHECK or
DRIVER VERIFIER only with an attested install and with binding and
variant receipts from the boot that stopped. An unattested
or unconfirmed stop leaves the leg INCOMPLETE. Name any Verifier page
read in the retained screenshots. An unexplained navy page also
leaves the leg INCOMPLETE.

The optional xp-ehci-dump, xp-ehci-verifier and xp-ehci-inbox legs
enable complete dumps with automatic reboot disabled. The measured
boot forwards crash settings, paging-file size, prior dump inventory
and the applicable Verifier query through the pinned Win32 helper's
journal relay. The inbox leg attests Windows' own EHCI binding.
Keep the stopped overlay, wait for the dump and extract dump files
offline. Use kd to derive and verify a minidump when configured.
Use the paging-file header for the stop's code and parameters only
with the measured boot's empty dump inventory and agreement with the
screen glyphs. A Verifier association requires STOP 0x000000C9 and
its first parameter to match the page's error number. Report other
headers separately and preserve the screen reading.

Host fixtures cover both stop layouts, send-boundary changes, reader
silence during a stop, setup and shutdown capture, dump integrity
and association, and missing attestation. Rejudge archived stress
and optional XP evidence with the same judge.

## xHCI98 leg selection and placement

The upgrade gate translates the standalone rig's box3 placement to
remote-tcg. The staged site still supplies the actual queue machine
and the standalone wrapper checks it. The --release-blocking flag sets
queue metadata.
When the standalone definitions are absent, retain the required x98
placeholder. Collection uses the recorded selection, so an older
native-only round leaves the xHCI98 legs incomplete. The xHCI98 disk
checks require the retained challenge.bin and each physical read-back
*.BIN.disk alongside the guest read-back files. Missing bytes leave the
disk check unread.

Host checks cover the box3 translation, default and explicit selection,
and collection of retained native-only stress and upgrade rounds.

## Windows 98 SE native upgrade restart and UAS evidence

The native 9x upgrade watcher recognizes the hardware restart question
before dispatch and answers No. The recipe owns shutdown and the next
cold boot. A saved bind frame exercises this dispatch. The shared
watcher's default still serves callers that need the wizard restart.

For native 9x upgrade only, a stable Add New Hardware wizard can take
Enter when its active title, illustration, painted text and a captured
enabled button appearance match. The captures cover Next with focus on the button
or a page option, and Finish with focus on the button. An unready wizard
clears the consecutive screen history, retains its frame and waits within
the existing phase budget. A failure to retain the frame is a rig error.
Insert Disk, file copy and the explicit No restart answer keep
their dispatch. Replay retained disabled and ready wizard pages and the
separate prompts in host checks.

If a native 9x phase stops before completion, retain observed QMP RESET
and SHUTDOWN events, QEMU exit status and the last host input dispatch
with its acknowledgement state. Record process status separately before
and after host cleanup. The diagnostic receipt has no verdict role.
Audit native shutdown transcripts for the leg's phases and any additional
phases named in its result.

The cached 9x controller INF can name the flattened installation root
when the package member was under 98-me. Accept the existing exact
media projection at the validated root or its validated short alias
for this controller, as well as the existing package projections.
Keep the DriverVer and image identity checks. Host tests use a small
package and installed copy with the same changed field as the reading.

For the native 98 SE UAS leg, retain QEMU USB and device-tree readback
after the handoff attachment and when the live guest probe reads a
started xHCI controller. Keep the USB port and slot trace through disk
and node collection. If the probe reads a started controller with no
present UAS parent, remove the UAS SCSI child and USB device, verify
removal through QMP, and try the same fixture once on the same port.
Record QEMU's electrical attach state at each readback. On the retry,
set that state after adding the LUN, following the xHCI98 fixture
sequence. Receipt the attempt and read back the resulting topology. The watcher
consumes the report once, including unread state or a failed retry, so
the recipe can finish collecting independent guest evidence. Missing or
unread probe evidence cannot trigger a reattach. The previous-install
premise still needs the parent, IOS bridge and disk evidence. Host
checks cover the receipt and single retry. The live sequence needs a
rebuilt probe and seed and a guest reading.
