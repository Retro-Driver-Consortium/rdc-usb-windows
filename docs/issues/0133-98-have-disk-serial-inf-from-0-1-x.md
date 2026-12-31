# 0133 - Windows 98 SE and ME: an update from 0.1.x says "Not everything is done"

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

**State.** Found in a guest, twice of two. Changed for 0.2.4.0 and read there.

## What was seen

Windows 98 SE, 0.1.9.0 updated to 0.2.3.0. Setup ended with exit code 2 and "Not everything is done". Its log: `C:\RDCUSB\USBDRV\serial\98-me\rdcuser9.inf could not be put in place (error 183)`, "The Have Disk copy in C:\RDCUSB is incomplete. Run INSTALL.BAT again." The controller drivers and the other parts were installed. Running Setup 0.2.3.0 again ends the same way (read): the file is by then in no list, and Setup says that it "is in the install folder, and Setup did not put it there: cannot continue". After the restart the controllers work, but the driver files for Have Disk in `C:\RDCUSB\USBDRV` are not complete.

## Cause

Since 0.2.0.0 this INF is also written for the hardware wizard at the same place, with other bytes. The removal of the earlier Have Disk copy therefore leaves the serial INF alone unless its recorded hash is a release's. The list of those hashes began with 0.2.0.0, so the one of 0.1.9.0 stayed, and the new one could not be moved to its name.

The releases from 0.1.2.0 to 0.1.9.0 write that list, so all of them are taken to have the fault. Read with 0.1.9.0 only.

## What was done

Setup knows the serial INF of 0.1.2.0 to 0.1.9.0 by its bytes (`serial_inf_older`, `src/installer/rdcu_inst_eng.c`) and replaces it, also where an earlier update stopped at it. An INF of other bytes stays and stops the copy, as before.

Read on 98 SE, each once, on a kit of 0.2.3.0 with the changed Setup: 0.1.9.0 updated directly, and 0.1.9.0 after two failed runs of 0.2.3.0. Both ended with "Done", the log has "Copied 27 function-driver files for Have Disk", and after the restart no controller had a problem code. A test build of the 0.2.4.0 package, 0.1.9.0 updated directly on 98 SE and on ME, once each: the same, with 23 files on ME.

`test_ext_eng` holds the three cases; the two that replace fail without the change.
