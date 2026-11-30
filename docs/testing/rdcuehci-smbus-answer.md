# rdcuehci.sys answers RdcUsbAmdSmbusRev: build, checks and host tests

`rdcuehci.sys` with `src/wdm/ehci/core.commit` at rdc-usb-core `9d85f66bcd8b1d2895d5fe334d352e86b67dc5b1` (its record 0040) and the answer to the EHCI core's `RdcUsbAmdSmbusRev` (design record 0015, section 3.5; roadmap questions 265 and 266). Nothing here was read on a guest or on a machine: the build, the checks and the host suites only.

## Answer

**Built in both flavours with no warning, its imports as before, and the answer held by the host suite `test_ehci` with MSVC 6.0: present, absent and unknown.** No SB600 or SB700 machine, and no guest, has run this image; the core asks the name only at the start of a 1002:4396, which QEMU does not model, so on its guests the name is never asked and no scan is made.

## What was read

This repository's branch `wt/smbusrev`, its working tree as committed with this record; rdc-usb-core at `9d85f66`, the commit `core.commit` names, with no change in its working tree under `src/include`, `src/common` and `src/ehci`. The Windows 2000 DDK and MSVC 6.0 as `docs/build-and-test.md` names them; WDK 7.1 for the one amd64 leg of the host suites.

| Step | Command | Result |
|---|---|---|
| Build | `scripts\build-ehci.ps1 -CoreDir <rdc-usb-core> -Ddk <Windows 2000 DDK>` | release and qemu built, 14 units each, 0 compiler or linker warning lines; the INF's line rules passed |
| Imports | `scripts\check-imports.ps1 -Flavour release`, then `-Flavour qemu` | 42 and 44 imports, each in `rdcuehci.sys-x86.allow`: the same set as before the change (the answer reads through `HalGetBusData`, already imported) |
| Settings | `scripts\check-settings.ps1 -CoreDir <rdc-usb-core>\candidate\xhci98` | passed, its self-tests with it: 130 settings, each written or listed and documented; `RdcUsbAmdSmbusRev` held by its `host-answered` row (no registry read of it in `src/wdm/ehci`, every spelling in `rdcu_ehci_os.c`, documented on `settings-ehci.md`). Before the row the check failed on the name (written by no INF, not documented), as it should |
| Text | `scripts\check-text.ps1` | passed: every tracked file ASCII with CRLF endings |
| Host suites | `tests\run-host-tests.ps1 -CoreDir <rdc-usb-core>\candidate\xhci98` | 29 legs, 0 failures; `test_ehci` 355 checks, 0 failures |

| File | SHA-256 |
|---|---|
| `out\ehci\x86\release\rdcuehci.sys` (76,991 bytes) | `abd6d6e74ec7f9f9ee53426a31aded7ba236b9f3e191b84cdb494e72b80d8e0d` |
| `out\ehci\x86\qemu\rdcuehci.sys` (77,281 bytes) | `6b61e93e248f3ed5b12dc7e04d8ba2527e949967056145a974f67fd636ebdb1e` |

## The host tests

`tests/host/test_ehci.c`, `test_smbus`, 20 checks of `RdcuEhciSmbusRev` (`src/wdm/ehci/rdcu_ehci_pure.c`) on a model of `HalGetBusData`'s answers: a bus not there reads 0 bytes, an empty slot 2 bytes of FFh, a function its header.

- **Present:** an SB700 board (its EHCI at 00:12.2 behind a multi-function function 0, the SMBus at 00:14.0 with revision 3Bh, a card on bus 1) answers 3Bh; revisions 40h and 0 are answered as read; a function 3 behind a multi-function function 0 is found; of two such functions, the one on bus 0 answers before the one on bus 3; a function on bus 5 is found past buses 1 to 4 not there, each of which costs one read.
- **Absent:** an ICH9 board answers 0, with 39 reads on bus 0 (each device's function 0, and functions 1 to 7 of the one multi-function device) and one on each other bus; a function behind a single-function function 0, behind no function 0, or behind a function 0 reading identity 0 is passed over and 0 answered, as the core's scan passes it over; a function past the bus asked for, 0; bus 0 with nothing on it, 0.
- **Unknown:** bus 0 not readable answers `RDCU_EHCI_SMBUS_UNKNOWN` after one read, with or without bus 1; the function found with 4 bytes read, its revision not read, answers it too; that value is above FFh, so not an answer to the core.

The checks were first run under gcc in WSL, as iteration only; the results recorded are MSVC 6.0's. Two changes made by hand to a copy of the scan were each caught: answering 0 instead of unknown when bus 0 cannot be read (2 failures), and dropping the header type's bit 7 from the rule for a device's other functions (3 failures).

`EhciSmbusAnswer` in `rdcu_ehci_os.c`, which calls the scan through the HAL, keeps its result for the run and returns the core's default for the unknown value, is kernel code and is not reached by the host tests; it is read in a guest with the next EHCI readings.

## Not read

- A machine with a 1002:4396, where the answer decides the fix: none is held.
- The image on any guest. On QEMU's machines the core never asks the name, so the guest readings of `rdcuehci-first-image.md` are expected to read as before but for the stop of the `usb-ehci` controller, whose `CONFIGFLAG` the core now keeps at 1 (rdc-usb-core record 0040, section 2); that is to be read again.
