# The drivers' start check beside WINUSB's NT driver: host suite, altered copies and builds

What was run for design record 0061, step 5 (section 12; roadmap questions 1437 and 1457 to 1460), and what was observed. Host-only so far: nothing here was read in a guest, and no system with WINUSB's NT driver and this project's drivers both installed has been run.

## What was run

| What | Where | Result |
|---|---|---|
| `tests/host/test_coex.c` with `src/wdm/rdcu_coex.c`, GCC, `-std=c89 -Wall -Wextra -pedantic -Werror`, address and undefined behaviour sanitizers | the build host, under WSL | 108 checks, 0 failures; no warning |
| `tests/run-host-tests.ps1 -Rebuild` with MSVC 6.0, rdc-usb-core at `src/wdm/core.commit` | the build host | exit 0; `test_coex: 108 checks, 0 failures`; 70 suite runs (amd64 legs included), each reporting 0 failures (`test_ehci`, which reads `ehci/rdcu_ehci_pnp.c`, 1837 checks) |
| `scripts/build-ehci.ps1`, rdc-usb-core at `src/wdm/ehci/core.commit` | the build host | exit 0: `rdcuehci.sys` x86 release 177,869 bytes, qemu 179,533 bytes, 0 compiler or linker warning lines each |
| `scripts/build-wdm.ps1`, rdc-usb-core at `src/wdm/core.commit` | the build host | exit 0: `rdcuxhci.sys` x86 release 526,317 bytes and qemu 623,453 bytes (291 and 293 warning lines, none in `rdcu_coex.c`, `rdcu_coexk.c` or `rdcu_hcd_pnp.c`), amd64 release 578,560 bytes (0) and qemu 1,131,008 bytes (8, none in those files); the connection manager, network, helper, `RDCUPFW.SYS` and mark images built as well |
| `scripts/check-imports.ps1` over `out\` | the build host | exit 0: "13 binaries within their lists"; no list changed (`rdcuehci.sys` x86 68 imports, `rdcuxhci.sys` x86 76, amd64 66) |
| `scripts/arrival-wdm/arrival.py check` | the build host | 162 files, 566 permitted regions, 134 line rules; 0 differences (the two regions of `rdcu_hcd_pnp.c` and the line rule of `sources` added by this step) |
| `scripts/check-text.ps1`, `check-lists.ps1`, `check-platform.ps1`, `check-arrival-sha.ps1` | the build host | each OK |

## What the suite holds

The major version from the text of `CurrentVersion`: "3.1", "3.5", "3.51", "4.0", "5.0", "5.1" with no terminating zero counted, "6.3", "10" with and without its zero, three digits; refused: four digits, an empty text, no characters, a period first, a letter first, a space, a comma or a letter after the digits, no text, one byte; an odd byte count read as its whole characters; a character above 0xFF whose low byte is a digit or a period not taken as one. Whether the opens are made: not on VMM or an unsure answer (with or without a version), NT 3.x and 4.0 asked, 5, 6 and 10 not, a version not read asked whatever the major says, every major below 16 against 2000's. Each open's answer: `STATUS_OBJECT_NAME_NOT_FOUND` absent; 0 and another success code found; access denied, `STATUS_OBJECT_PATH_NOT_FOUND`, an invalid parameter, a warning code and the codes on either side of the name not found present. The verdict: not asked (whatever the opens would say), neither name, `\Device\WinUsbDev` opened or failing otherwise (the older name then not read), `\Device\UsbNtDev` opened or failing otherwise after the newer is not found; whether the start goes on for each, a kind not known left; the log sentence of each verdict, and every sentence printable ASCII.

## Altered copies

Fifteen altered copies of `rdcu_coex.c`, each built with the unchanged suite (GCC, WSL), each failing it: 2000 asked (3 failures); a version not read not asked (2); VMM asked (2); the path not found taken as absent (3); any failure taken as absent (16); only 0 taken as a success (1); the earlier name never read (8); the newer name's other failure taken as absent (6); the newer name found and named as the earlier (4); an unsure verdict taking the controller (3); four digits read (1); anything after the digits taken (4); a character's low byte read (1); the byte count read as characters (1); the earlier name's other failure taken as found (3). Fifteen of fifteen caught.

## Not read

No guest. What a guest would show: on NT 3.1 to 4.0 under `WDMHOST.SYS` with WINUSB 1.4's NT driver installed and loaded, each controller's start refused with the note or the log line, and taken with WINUSB removed; on 2000 and XP with WINUSB installed beside this project's drivers, nothing asked. Both need a rig with WINUSB 1.4's NT driver installed, which the release round's minimal smoke set does not take; they are named here as untested. The Windows 95 half is not built (design record 0061, section 12).
