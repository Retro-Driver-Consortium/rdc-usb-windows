# 0037 - Windows 98 SE: the upgrade from xHCI98 finishes with the journal "rolling back" and a failed rollback

**State:** open; emulator; cause not established from the logs read. Two legs of the final round tested the upgrade from xHCI98 to `rdcuxhci.sys`. The Windows 7 x64 leg is a rig fault (the staged package had no `nt-x64` folder, and the installer refused it), not a product fault. The Windows 98 SE leg shows a product behaviour of the upgrade's finish path: the upgrade ran and bound the controller to `rdcuxhci`, but the finish left the journal in the "rolling back" state with a failed rollback and the finish marker not cleared.

## Seen

- Windows 7 x64: `x98-install` exit 2, `upgrade` exit 1, the device still bound to `xhci98`. The installer refused because the staged package held no `nt-x64` folder (its message: "A package file is missing or cannot be read", naming `nt-x64\rdcuxhci.inf`; exit 1), so the upgrade never ran and every stage-1 and finish check that wanted the new binding failed. A rig fault (the wrong package staged for the x64 leg). The `x98-install` exit 2 was a separate staging failure of unknown cause ("xhciuas.inf could not be staged (error 0x000000FF)") that did not by itself stop the leg.
- Windows 98 SE: the upgrade ran (exit 3, the expected success), committed (journal state "committed"), set its marker and trigger, and switched the controller and its root hub to `rdcuxhci` (controller started, problem 0; "USB 3 Root Hub (RDC)" started, problem 0); the keyboard and the stick worked at every phase. The finish did not complete cleanly: at the first finish the marker was still present (fin1-marker-gone FAIL) and the journal state was "rolling back" (fin1-journal-checked FAIL); the last finish state read "stopped after 3 attempts; state rollback failed; left: no counts of the removals".

## Diagnosis

For the 98 SE leg the logs show a product behaviour, not a rig fault: the driver is bound and working while the finish path ends "rolling back" with a failed rollback and the marker not cleared. Why the finish entered "rolling back" is not shown by the lines read; the installer's own log sits on the run's machine and was not read here, so the cause is not established. For the 7 x64 leg the logs show a rig fault (a package without its `nt-x64` folder), so nothing of it is recorded as a product issue.

## Not known

Why the 98 SE finish entered "rolling back" and why its rollback failed after three attempts; whether the finish would reach a clean end on a rerun. The installer's log (and its "Result" line) would say; not read.
