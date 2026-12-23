# Setup and a power cut on Windows 98 SE and ME

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

Emulator readings with `tests/guests/installer/cut_9x.py`: the console installer (`/uas /yes`) with its output on COM1, QEMU ended at the line that says a bridge's port driver was copied, the disk written through. The disk is read, Windows is started, the keyboard and the pointer are tried, Setup is run again, the disk is read again, and Windows is started once more. The package is release 0.2.0.0's, with the installer programs under test put in.

| Setup | System | After the cut | Second run |
| --- | --- | --- | --- |
| Release 0.2.0.0 (`6de03297`) | 98 SE | `rdcumsio.pdr` had its size and wrong bytes; `rdcuas` and `rdcumsc` were absent from the install folder's `CLASS` | Exit 4: USB storage left unticked, the damaged file kept as a legacy one |
| This change (`ff40f756`) | 98 SE | Every file Setup had said it copied was there with the package's bytes | Exit 3 (restart), storage driver complete, no side copy left |
| This change (`ff40f756`) | ME | The files in the Windows folders were right. In the install folder, `rdcufin.exe` was still under its `.TMP` name and `CLASS` was absent | Exit 3 (restart), every file complete, no side copy left |

With this change, Windows started, and the keyboard and the pointer worked, after the cut and after the second run on both systems. On ME the last changes to the install folder's own directory can still be lost in a cut; a second run puts them back.

One reading each for ME and the control, repeated on 98 SE. Not read: a cut at another point, a real disk with its own write cache, and Windows 95.
