# usbd.sys: Windows 7's four names, against Windows 7's file and on NT 4.0

Copyright (c) 2026 Retro Driver Consortium. Contributors: ages2001 and yeokm1. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

What was run for design record 0024, section 3.4 (release 0.1.6.0): `USBD_ValidateConfigurationDescriptor`, `USBD_GetRegistryKeyValue`, `USBD_QueryBusTime` and `USBD_GetPdoRegistryParameter` in this project's `usbd.sys` (`rdcuusbd.sys`). A host comparison and one emulator reading, single.

## Host: against Windows 7's own file

Windows 7's x86 `usbd.sys`, file version 6.1.7600.16385, SHA-256 `b4ebfed3fbb1e6d82a77f93ea3bc761152c7b0c2b1b02b898b81a92f4d1f1e8b` (not tracked), mapped in a 32-bit Linux process by a scratch harness (GCC 15.2 `-m32`, never tracked), beside `src/wdm/usbd/rdcu_usbd.c` built in the same process; the cases and what is compared are the record's section 11.1. Runs: 200,000 configurations under AddressSanitizer and 2,000,000 without, seed 1208, the made cases and the registry grid each time. Every answer the same: status, `*Offset`, allocations and frees, `Data`, the query's length and count, the key's open and close. The kept cases, with Windows 7's answers, are `tests/host/usbd_w7_vectors.h` (344 configuration and 228 registry cases).

## Host: the suite and the mutants

- `test_usbd` (MSVC 6.0 x86 and WDK 7.1 amd64, `tests/run-host-tests.ps1`): 0 failures, every case of the vector file passing; it does not build on the code before section 3.4, which lacks the four.
- `tests/usbd/mutants.py`: 132 mutants (49 new suite mutants of the four, two new build mutants), all killed.
- `scripts/build-usbd.ps1`: 16 names exported, each at its routine, argument bytes as WDK 7.1's `win7` library has them, 0 warnings; `scripts/check-imports.ps1`: six imports, each in `rdcuusbd.sys-x86.allow`, every row answered by rdc-winwdm on the systems of `systems-winwdm.list`.

## Guest: NT 4.0 SP1 under WDMHOST.SYS (emulator reading, single)

`tests/guests/winwdm-usbd/run_wwusbd.py nt --system nt40 --leg four`: the file installed as `System32\drivers\usbd.sys`, the test driver `rdcuusb4.sys` (`rdcuusbt.c` built with `RDCU_UT_FOUR`) hosted by `WDMHOST.SYS` on QEMU's `pci-testdev`, `rdcuxhci.sys` beside it. Package SHA-256: `rdcuusbd.sys` `a1f20b253751cf283df597261655919886eeefc241723b93703b15e279837e72`, `rdcuusb4.sys` `c7c517c42f12afdfa95331be7438634724770b074bdb1691f586b3b0bc79631a`, `WDMHOST.SYS` `55ca18499321907bf51863b0672d8d565a23fbdc570dc4b67493493ac958e085`, `HOSTCTL.EXE` `1b2096e24948a6e85a32949065b4014095dd7cfa2a94d5551ad09c72b3ab3ba3` (rdc-winwdm 1.2), `rdcuxhci.sys` `6659adc536545b4757733f9c392f6f96e90f69b4ff5df7c223ab821e811c84e8`; base `433b8135de12e9e717a23c75768c57a5adb09ab1049972fc24070d7cd7196010`.

Passed, all 18 checks of the leg, live and when the run folder was checked again (`run_wwusbd.py check nt four`): the installed `usbd.sys` the package's byte for byte (`FCMP.TXT`: `FC: no differences encountered`), `usbd.sys` mapped from its file, no `usbd.sys` name unresolved, no host table answer, the test device started, no `FAIL` line, and the driver's lines on the debug console:

```
rdcuusb4: QueryBusTime PASS c00000bb
rdcuusb4: ValidateConfigurationDescriptor good PASS 00000000
rdcuusb4: ValidateConfigurationDescriptor short PASS c0003000
rdcuusb4: ValidateConfigurationDescriptor twice PASS c0100009
rdcuusb4: GetRegistryKeyValue PASS 00000000
rdcuusb4: AddDevice 00000000
rdcuusb4: driver key written 00000000
rdcuusb4: GetPdoRegistryParameter PASS 00000000
```

`GetRegistryKeyValue` read a value the driver wrote under its service key, `GetPdoRegistryParameter` one it wrote under the device's driver key through `WDMHOST.SYS`'s `IoOpenDeviceRegistryKey`. An earlier run of the same `rdcuusbd.sys` under the rig before its file comparison passed the 15 checks it had then. Not read: Windows 95 (`WINWDM.386`), NT 3.1 to 3.51, and a driver written by others importing the four (none is known).
