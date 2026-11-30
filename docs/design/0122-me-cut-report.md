# 0122 - Windows Me cut reporting through the guest batch

Status: Implementation. Roadmap task: [11.30-R](../roadmap.md).

The r10c helper could not open COM1 (error 5) and its batch reported
the failure. Both r10d cuts went silent after E0 CUT launch. Both r12
cuts did so again at the 1050 s deadline, with the helper already
changed to return on either staging result. The exact r12 batch
invoked the x86 console helper directly with DOS stdout redirection.
One hypothesis consistent with the r12 trace is a stall before
the helper's wait loop, during launch, CreateProcess or the console
hand-off with DOS standard handles. The batch could report only after
the helper invocation returned. The serial trace ends before evidence
of helper entry, suspension, staging or return to COMMAND.COM. Both
r12 end screens are black at 720 by 400, one with a text cursor. The guest must
distinguish a helper stall from a DOS launch, wait or console
hand-off stall.
See the [emulator reading record](../testing/installer-function-drivers-emulator.md).

This replaces the Me cut transport in records 0118 and 0119.
`START /m` launches the helper asynchronously so COMMAND.COM can poll disk
and send COM1 evidence while the helper and Setup are still alive.
The helper opens FDCUT.TXT as a read-shareable stdout target for
Setup. It publishes disk checkpoints for helper entry, Setup resume
and both sides of the suspend and verification step. The batch
echoes a checkpoint at most once for each of the four disk markers,
in the order IN, RUN, STP and VER. If no result is published, the batch
reports a cut-error after 240 seconds once START returns.

After suspending Setup and rechecking Intent and Selection, the
helper stages the framed log, Summary and marker in FDCUT.PRT.
Both inputs must be readable and nonempty. The helper closes the
staged report before publishing the success flag. The batch sends
FDCUT.PRT on COM1 only when it sees that flag, with a serial checkpoint
before transmission. The suspend count survives helper exit.
On failure, the helper closes FDCUT.ERR before
publishing its failure flag so the batch can send cut-error and any
available installer log before powering off. On timeout, stale
output or a failure flag without a diagnostic file, the batch sends
the reason, attempts to send FDCUT.ERR in the same cut-error block
if the file exists, and sends FDCUT.LOG if present. FDCUT.ERR records
the watch arm and child launch. If opening the diagnostic stream
fails after the file was created, the helper closes its descriptor
and tries to remove the empty file before publishing failure.

On Windows 2000 and XP the helper sends the same report directly on
COM1. It waits with Setup suspended after sending the marker. If the
report fails, it writes the diagnostic to stderr, which the NT batch
redirects to FDCUT.ERR. The helper returns nonzero with Setup still
suspended so the batch can report the failure and power off. The
durable Intent, absent Selection and reboot recovery checks from
records 0118 and 0119 still apply.

Check framing, empty input diagnostics, the helper's batch-mode
success and failure publication, diagnostic open failures, stdout
sharing and the NT cut exit with an empty input using stubbed Win32
calls in scripts/check-fdsnap.ps1.
Run tests/guests/fdset/selftest.py for the asynchronous batch routing,
bounded wait, named stale-file guards and failure evidence. The owed
Me emulator reading must show the launch, helper checkpoints and
nonempty Summary and log
while Setup is still suspended, then durable Intent and recovery on
the same overlay. A failure needs the last serial checkpoint and
cut-error when the batch can still run. A failed input read records
the path and Win32 code, including sharing violation 32. A readable
zero-byte input yields an `empty <path>` line in cut-error.

## Windows Me resume after the cut

The single r13 emulator attempt reached E0 CUT UAS INTENT and ended
the cut boot with QEMU exit 0 at 383 s. On resume Windows Me showed
New Hardware Found for the staged RDC xHCI controller, then System
Settings Change from resume-w003 through resume-w108. The usual
pre-batch wizard Escape left the restart question open, and resume
sent no serial markers in 1050 s. The existing restart title
detector matches these saved screens. The r10d Me untick and r10d2
Me update emulator runs answered Yes during bind and started the
next boot on the same disk, as did the 98 SE bind runs.

During Me recovery resume, allow the pre-batch watcher to answer
Yes to the recognized restart question while there are no E0 serial
markers. Keep Escape for the ordinary pre-batch wizard. Allow one
more resume boot on the same interrupted overlay and within the
same phase deadline, only after the recognized answer and a zero
QEMU exit before cleanup. Retain the restart boot's artifacts, and
use the completed attempt for resume evidence. A second restart,
an exit without the recognized answer, a nonzero exit, or an exit
after batch activity cannot count as the optional restart. The
completed attempt still has to show durable Intent without
Selection before recovery, recovery before planning, and the final
live UAS binding. This handles Windows Me finishing PnP setup of
the staged controller.

Host replay checks the restart question and ordinary wizard,
same-overlay resume, and rejection of unexpected exits, repeat
restarts and restart after batch activity. The next Me emulator
reading must record the restart if Windows requests it and the
full resume and final device evidence on that overlay.
