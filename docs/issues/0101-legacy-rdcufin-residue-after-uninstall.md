# Windows 2000, uninstall can leave the LEGACY_RDCUFIN registry key (intermittent)

Copyright (c) 2026 Retro Driver Consortium. Contributors: ages2001 and yeokm1. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

State: open, intermittent, for the next release.

## What was observed

The release gate upgrade leg `x98-2000-present` (Windows 2000, emulator) failed its uninstall check in the 0.1.8.0 round: `uninstall FAIL exit 3 ... residue root\legacy_rdcufin\0000 (registry only) = rdcufin`. Its rerun on the same signed download passed. The same residue line appears in earlier rounds (rc1-upg, rc24-upg, and a 0.1.6.0-era round whose rerun passed); other rounds failed this check with other residue. `rdcufin.c` has not changed since 0.1.7.0.

## Reading

`docs/testing/uninstall-single-run.md` records the key as removed at the close, after the service is retired; that removal evidently loses a race sometimes. Issue 0078 notes `LEGACY_RDCUFIN` in intermediate readings.

## Next

Find the order in which the service's legacy key appears and is removed, and make the close wait for it or remove it at the next start.
