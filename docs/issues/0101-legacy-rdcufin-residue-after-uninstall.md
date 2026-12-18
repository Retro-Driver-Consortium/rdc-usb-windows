# Windows 2000, uninstall can leave the LEGACY_RDCUFIN registry key (intermittent)

Copyright (c) 2026 Retro Driver Consortium. Contributors: ages2001 and yeokm1. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

State: fixed in the next release (design record 0269); all eleven `x98-2000-present` emulator readings on builds with the ten-minute wait passed with no residue (six on the commit before the helper-route change, four on a later build, and one on the final build). The host and guest readings are in `docs/testing/installer-inf-refresh-and-finisher-node.md`.

## What was observed

The release gate upgrade leg `x98-2000-present` (Windows 2000, emulator) failed its uninstall check in the 0.1.8.0 round: `uninstall FAIL exit 3 ... residue root\legacy_rdcufin\0000 (registry only) = rdcufin`. Its rerun on the same signed download passed. The same residue line appears in earlier rounds (rc1-upg, rc24-upg, and a 0.1.6.0-era round whose rerun passed); other rounds failed this check with other residue. `rdcufin.c` has not changed since 0.1.7.0.

## Reading

`docs/testing/uninstall-single-run.md` records the key as removed at the close, after the service is retired; that removal evidently loses a race sometimes. Issue 0078 notes `LEGACY_RDCUFIN` in intermediate readings.

## Cause

The residue was not a lost race between the node's creation and its removal. At the restart after an uninstall, Windows 2000 shows Found New Hardware windows for the devices whose drivers were just removed. The finishing service waited only one minute for Windows' own installs (`nothing_pending` in `src/installer/rdcu_inst_eng.c`, called at the unattended uninstall's start); on a slow machine the windows were still open, the run gave up ("removal incomplete, will retry at the next start") and the service, its journal key and the node Windows makes at every service start stayed until the next restart. The gate printed only the node because its residue line reads the device node ahead of the services.

## Fix

The finisher service waits ten minutes for Windows' own installs before its first change. A hand-started finisher and Setup each wait one minute. A restart during the wait spends one of the three resume attempts. The service's retirement waits for a late node. After SCM stops the service, an immediate removal pass runs if the service waited for the node or the run ended with a nonzero exit code. The host checks are recorded in `docs/testing/installer-inf-refresh-and-finisher-node.md`.
