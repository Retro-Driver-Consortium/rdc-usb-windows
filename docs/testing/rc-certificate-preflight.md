# Release candidate certificate preflight host check

Scope: roadmap task 13.7. A single host run under
Windows PowerShell 5.1; certificate commands were mocked in child processes.
No real certificate was created and no whole build or guest run was made.

Command: powershell -NoProfile -ExecutionPolicy Bypass -File tests/test-rc-preflight.ps1

Result: 11 of 11 cases passed. The cases checked matching certificate
creation parameters and successful CA/My cleanup, a certificate held by My with
no copy in CA (the absent copy is not removed and the run passes), creation refusal, store
access refusal, enumeration failing only after successful creation with
removal of the returned thumbprint still attempted in both stores, CA cleanup
refusal with My/private-key cleanup still attempted, My cleanup refusal,
detection of certificates remaining after cleanup, creation throws after
creating the certificate with both removals still made, a creation error with
a refused removal (both named), and another run's certificate made meanwhile
(kept). An actual interruption (Ctrl+C) was not tested.
Failure cases exited 1 with one cause-and-interactive-session message;
success exited 0 before resolving a deliberately missing root or kit.

Cheap checks:

- scripts/check-text.ps1: 1493 files passed, ASCII with CRLF endings.
- scripts/check-lists.ps1: 148 ticked tasks, all summary sentences agree;
  5 fragments of 4 shared lists gather.
- scripts/check-paths.ps1: detector self-test passed; 0 images scanned,
  0 paths let through. No build images were present for this check.
- git diff --check: no whitespace errors.

Task 13.7 remains unticked. These are host checks of the preflight, not a
reading of the release candidate collection or its package signing.

## Release candidate rig collection host-only check

Scope: tasks 13.8 to 13.10, with task 13.7 read against design record 0070,
the collection script and the runbook. A single host-only run under Windows
PowerShell 5.1 used mocked certificate commands; no real certificate was made.

Command: powershell -NoProfile -ExecutionPolicy Bypass -File tests/test-rc-preflight.ps1

Result: 12 of 12 cases passed. The eleven certificate cases above still
passed. The added case passed a mocked certificate preflight and MSVC check,
then stopped with exit 1 naming the missing NT 4.0 DDK's
lib\i386\free\USER32.LIB, before rig builds or collection output changes.
No kit was needed for this case.

Code inspection confirmed RDCUMSG.EXE follows E0CM.EXE: its output folder
under out\test is removed before building, its batch file receives MSVC 6.0,
the NT 4.0 DDK and out\test\rdcumsg, its executable is required after the
build, and step 2 copies that folder to out\rc\test\rdcumsg. Step 4 lists
every file recursively under out\rc except MANIFEST.txt itself, so a collected
RDCUMSG.EXE is included. This was not a generated-manifest reading.

The whole build and -Rc collection were not run: no kits were available.
There was no guest reading. Task 13.7's preflight and interactive-session
runbook instructions were already present; neither needed a change.
