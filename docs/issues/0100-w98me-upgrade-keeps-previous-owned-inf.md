# Windows 98 SE and Me, an update keeps the previous release's INF bound for serial, MIDI and gamepad

Copyright (c) 2026 Retro Driver Consortium. Contributors: ages2001 and yeokm1. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

State: open, for the next release. 0.1.8.0 ships with it; the devices work after an update.

## What was observed

The release gate upgrade leg `98se-upg` (0.1.7.0 to the 0.1.8.0 signed download, emulator) failed its `old-drivers-replaced` check. Every driver image in the guest after the update was the candidate's: the hashes matched the signed download. For the serial, MIDI and gamepad devices, the INF still bound in `INF\OTHER` (`RETROD~2.INF` to `RETROD~4.INF`) was the previous release's, with `DriverVer` 0.1.6.0 against the candidate's 0.1.8.0. The checks `devices-work-after` and `no-leftover-bindings` passed.

## Cause

On 98 and Me, Setup finds the device's owned INF (`rdcuser: ... uses the owned INF RETROD~4.INF` in `CAND.LOG`) and queues the new image in `WININIT.INI`, but does not replace the owned INF (`fn_apply_inf_9x` and `fn_apply_visit_9x` in `src/installer/rdcu_inst_eng.c`). That code is unchanged since 0.1.7.0. The leg shows it now because it gets this far for the first time (0.1.7.0 recorded it owed) and function drivers 0.1.8.0 changed the INFs' `DriverVer`. The gate's judge accepts a kept previous INF only on 2000 and XP.

## Next

Setup on 98 and Me replaces the INF it owns when it updates the image, and the leg is read again. The maintainers decided to ship 0.1.8.0 with this open.
