# 0084 - XP upgrade from 0.1.2.0 ends with Setup exit 4

**State.** Installer fix prepared for 0.1.3.0.

## What was seen

The release guest gate for the upgrade from 0.1.2.0 on Windows XP
completed every step. All drivers reported 0.1.3.0 and were started.
Setup nevertheless exited 4 ("Not everything is done ... restart
Windows") instead of 3 (restart needed). The log recorded, after
"rdcupad: ... package applied.", the line "oem2.inf is used by a
device: it is kept in the driver store".

## Cause

Setup reads every device's INF binding once, before it changes
anything. After the gamepad driver had been rebound to the new package
(and the new binding verified in the registry), the retirement of the
old 0.1.2.0 package still compared against that earlier reading. The
reading named the old INF, so Setup kept the old package, counted it
as an unfinished step and returned exit 4. The same gap existed in the
shared rebind for the other NT driver images. The INF-only refresh
already updated its reading after a verified rebind.

## What changed

After a verified rebind (not one pending a restart), Setup records the
new INF name for that device before the old package is retired. A
device still bound to the old package, present or not, keeps it and
still ends the run with exit 4, as before.

## Tests

Host tests in `tests/host/test_ext_eng.c`: a verified rebind with a
stale reading retires the old package and exits 3; a present device
still bound to the old package stays at exit 4; a device that still
references the old package keeps it. The upgrade on Windows XP is read
again by the release guest gate.
