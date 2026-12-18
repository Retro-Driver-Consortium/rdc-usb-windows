# RDCUMSBV.VXD: the registry length check can use a changed register

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

State: open. Found by reading the code and compiler output. No run has shown
either effect. The file is absent from the 0.1.9.0 download.

In `src/vxd/msbv/rdcumsbo.c`, `BhRegText` calls the VMM registry service
`_RegQueryValueEx` by inline `INT 20h`. With the flags in
`scripts/build-msbv-own.ps1`, MSVC 6 keeps `Room` in ECX across the call and
compares the returned length with it (`cmp esi,ecx`). The service can change
ECX.

If ECX comes back smaller than the returned length, BhRegText can refuse a
valid value. The VxD then fails to recognise the controller as the project's
own and leaves it alone. If ECX comes back large, the upper-bound check can
accept any length the service returns. The service itself still limits the
length to the buffer.

Proposed fix: save and restore the general registers around each INT 20h in
the file, capturing the service outputs before restoring the registers. This
is about ten lines, following [design record 0267, section 4.2.3](../design/0267-native-ndis-usb4-networking.md#423-reading-the-version-through-vmm).
