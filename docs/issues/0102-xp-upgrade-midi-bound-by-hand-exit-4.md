# Windows XP, an update over a device bound by hand to the previous MIDI package ends with Setup exit 4

Copyright (c) 2026 Retro Driver Consortium. Contributors: ages2001 and yeokm1. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

State: closed by the fix in the next release, 0.1.9.0 (maintainer decision); `xp-upg` (Windows XP SP3, WHPX, emulator) read exit 3 and passed in two of two readings on builds up to 879cacdf6 and once more on the head commit 480e17700. 0.1.8.0 ships with the defect.

## What was observed

The release gate upgrade leg `xp-upg` (0.1.7.0 to the 0.1.8.0 signed download, Windows XP SP3, emulator, WHPX) now establishes its premise: the previous release is installed and its MIDI, CDC and gamepad packages are bound by hand, as the leg's recipe does. The candidate Setup then finished with exit 4 ("Not everything is done: follow the steps above first, then restart Windows"), and the leg failed its `candidate-setup-exit` check, which accepts exit 0 or 3. Setup's log shows every driver replaced, including `rdcumidi.sys`, and one line for the MIDI package: `oem3.inf is used by a device: it is kept in the driver store, with rdcumidi.inf's folder.` The USB Attached SCSI update also reported "restart needed". The same leg read exit 3 ("Done. Please restart Windows now.") on 0.1.3.0 over 0.1.2.0, where the MIDI package differed between the releases and was replaced.

## Cause

Setup keeps a previous owned INF that a device still uses and counts it as a step left undone (`other_inf_named` and `flagSteps` in `src/installer/rdcu_inst_eng.c`), as the 0.1.3.0 release notes describe for a device still bound to the old package. The MIDI INF differs between 0.1.7.0 and 0.1.8.0 (SHA-256 `444d723a...` against `90c9aed2...`), and the device the leg bound by hand to the old package stays on it, so the old INF is in use at update time. On 0.1.3.0 over 0.1.2.0 the same leg replaced it. Whether a user whose MIDI device Windows binds by itself reaches this is not read.

## Fix

The earlier build read exit 4 in two of two `xp-upg` readings.
Newdev moved the CDC and gamepad devices but returned
ERROR_NO_DRIVER_SELECTED (0xE0000203) for MIDI. The XP MIDI models section lists only RDCUMIDI_BY_HAND.
The hand-bound device exposes no matching hardware or compatible ID,
so Newdev cannot select the model and the old OEM INF stays in use.

The by-hand fallback was added after those readings. Setup uses a
single-INF class list for an earlier verified RDC binding when the
package offers only a by-hand model or compatible selection finds no
driver. It selects the by-hand hardware ID
from the current package and checks the RDC provider before installing
on the same device. Setup reads back the live binding before dropping
the old reference and retiring the old OEM copy and receipt. A failed
selection, install or readback leaves a step owed. The final build
read exit 3 and passed in two of two `xp-upg` readings (Windows XP SP3,
WHPX, emulator).
See [design record 0269](../design/0269-installer-owned-inf-and-finisher-cleanup.md#issue-0102)
and the [test record](../testing/installer-inf-refresh-and-finisher-node.md).
