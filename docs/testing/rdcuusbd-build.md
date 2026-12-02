# rdcuusbd.sys: the first build, and its host suite

The image and the host suite of this project's `usbd.sys` (design record 0024, sections 6, 10 and 11; roadmap task 25.3), at `e774189` with the wrapping length refused after it (the commit of this line). Build-host readings only: no guest, no machine; nothing loads the file yet (the record's section 7), and its provisional choices wait for the reference reading of section 12.1.

## The image

`scripts/build-usbd.ps1`: MSVC 6.0 (`cl` 12.00.8804) and the NT 4.0 DDK. `out/usbd/x86/rdcuusbd.sys`, 6,144 bytes; its bytes differ from one build to the next by the linker's time stamp, so no hash is given. Every check of the script passed:

| Check | Read |
|---|---|
| `rdcu_usbd.h` against the headers of the Windows 98 SE DDK, the Windows 2000 DDK (as it is, and with `OSR21_COMPAT`) and WDK 7.1 (x86 and amd64) | Compiles in all five |
| Section and file alignment | 0x200, 0x200 |
| Subsystem | Native, 3.10 |
| Relocations present; not marked a DLL; no writable data section | So |
| Export directory | `USBD.SYS`, the twelve names of the record's section 3.1 and no other, each at its routine's address |
| Argument bytes | As the x86 `usbd.lib` of the 98, 2000 and WDK 7.1 (XP) kits |
| Version resource | 0.1.0.0; company, internal name and original name as the installer is to know them |

`scripts/check-imports.ps1`: two imports, `ntoskrnl.exe!ExAllocatePool` and `ntoskrnl.exe!ExFreePool`, each in its list.

## The host suite

`test_usbd`, with rdc-usb-core's `xhci_pipe.c` linked by the runner for the xHCI driver's walk of the URB:

| Compiler | Checks | Failures |
|---|---|---|
| MSVC 6.0, x86 (`tests/run-host-tests.ps1`, `RDCU_REBUILD=1`) | 32,599 | 0 |
| WDK 7.1, amd64 (the same) | 30,557 | 0 |
| Open Watcom 2, x86, `-za99 -wx`, without `xhci_pipe.c` | 32,225 | 0 |
| gcc under WSL, 64-bit, `-Wall -Wextra -fsanitize=undefined`, without `xhci_pipe.c` | 30,221 | 0 |

The counts differ by the sizes a 64-bit build meets and by the xHCI walk's checks. The run of `tests/run-host-tests.ps1` ended 0, every suite passing.

## The mutants

`tests/usbd/mutants.py`, MSVC 6.0 and the build: 81 changes, 67 of the routines held to the suite and 14 of the exports, the version resource, the layouts and the data held to the build; all 81 killed. An earlier run left six of 79 alive. Three were gaps of the suite, closed: the sizes taken from the header under test, a start before the buffer with the largest length (since the wrapping length is refused, the start's own test alone is no mutant, and the two are changed together), an alternate setting found before setting 0. Three were changes that made the same program, two of them replaced by others and one (`bLength` 0) dropped; one of the replacements lived once, until the suite had interface numbers one apart.

## Matching the stage link name

The MSVC 6.0 link under the command audit matched the export file's module
name by staging usbd.sys, then published rdcuusbd.sys. The five header
probes and the image build ran with zero warnings. Compared with the
base build at 0aa52a47, the 6,144-byte image differed only at the COFF
timestamp, the export-directory timestamp and the PE checksum. The
entry RVA stayed 0835h. After clearing those fields in memory, both
images had SHA-256
cef8ab6fed14c9e0a967b28f83007fed8a4a41628f03af33e4d20c877d8617b4.
The twelve export names and both imported kernel routines passed
their checks.
