# `RDCUPFW.SYS` arrives: the arrival check, the build, the comparison and `test_pfw`

Step 7 of design record 0017, section 12 (roadmap task 9.9), on branch `wt/pfwsys`, stacked on `wt/pfwvxd` at `3910382`: xHCI98's `XHCIPFW.SYS` arrived in `src/wdm/pfw` from xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`, and built, with its host suite. A build record, read on the build host: the image was loaded on no machine, guest or emulator.

## The reference

In an export of xHCI98 at that commit: `src\pfw\nt` built by the kit's `build -cZ` as its `build.cmd` runs it, with MSVC 6.0 and the Windows 2000 DDK, `fre` 13,712 bytes and `fre_qemu` 14,149; `test_pfw` with MSVC 6.0, `/W3 /WX /Za`: **569 checks, 0 failures**. Its gate scripts were not run.

## The arrival check

| Check | Result |
|---|---|
| `scripts/arrival-wdm/arrival.py check` | 152 files, 651,726 code tokens, 580 permitted regions (as before), 99 line rules, 0 differences |
| `scripts/arrival-wdm/arrival.py --self-test` | 0 failures |
| `scripts/arrival-installer/arrival.py check` (with `test_pfw.c`) | 103 files, 869 permitted regions, 0 differences |
| `scripts/check-arrival-sha.ps1` | 272 rows of 11 manifests, each SHA-256 its file's |

No region: the six files differ from xHCI98's by rows of the map and six line rules (four version strings, two `!ERROR` texts). `test_pfw.c` has one region, the path of the INF it reads.

## The build

`scripts/build-pfwsys.ps1`: both images passed `check-pfwsys.ps1`, no compiler or linker warning.

| Image | Bytes | Imports |
|---|---|---|
| `out\wdm\x86\release\pfw\rdcupfw.sys` | 13,862 | 30, each listed and each listed one imported |
| `out\wdm\x86\qemu\pfw\rdcupfw.sys` | 14,296 | 31, the debug console's `WRITE_PORT_UCHAR` the one more |

## The code compared with xHCI98's

Each object's functions and named data compared with the reference's, bytes and relocations, in both flavours (the numbers the compiler gives string literals masked):

| Object | Result |
|---|---|
| `rdcu_pfw_scan` (15 symbols), `rdcu_pfw_ntdec` (3) | the same, byte for byte |
| `rdcu_pfw_nt` (35 release, 39 test) | the same symbols and the same relocations; the code differs in the lock tag `RdPf` (two bytes of `PfwAddDevice`) and in the source line number the remove lock's macro passes (one byte in each of `PfwPass`, `PfwPower` and `PfwPnp`, seven lines lower in the file); the data in the stamp and the flavour marker. The strings' text differs by the names |

So the code is xHCI98's and only the names and the version differ.

The remove lock's macros of the Windows 2000 DDK put the source file's full path into the image three times (`__FILE__`), in xHCI98's image as here, and the linker the `.pdb`'s: the images above carried the build folder, and their sizes followed it. Neither is so any more (`docs/build-and-test.md`, "No build path in an image"; question 708): release 13,564 bytes and test 14,060, the same in two folders whose names differ in length, the two images of each flavour differing in 12 bytes alone, the two bytes of each of six fields: the link's times (in the file header, three debug directory entries and the CodeView record) and the checksum.

A fault in the test build's code alone, the release image built and checked first: the build fails and neither flavour's image is left in the output.

## The IRQL and lock statements

Task 9.15 for `src/wdm/pfw`: each of the 23 functions of `rdcu_pfw_nt.c` and the three of `rdcu_pfw_ntdec.c` states its IRQL and locks, checked against the code; before, `PfwStep` stated its IRQL, `rdcu_pfw_ntdec.c` had a statement for the whole file, and no other function had one. Comments alone: the arrival check, which compares tokens, passes with 0 differences, and the objects built before and after are the same in every section but the paths above and the line numbers of `PfwPass`, `PfwPower` and `PfwPnp`. The step's own functions are `src/vxd/pfw`'s and are not covered.

## The host suite

`tests/run-host-tests.ps1 -Rebuild`: 38 suites, 0 failures; **`test_pfw`: 569 checks, 0 failures**, the reference's count (H1). `test_pfw` holds the VxD's id list to `src/wdm/cm/rdcucm.inf`'s `[CmModels]`, both ways.

## A check is shown to stop the build (B4)

In a copy of the tree, each change alone, the build run, then the change taken back. Each stopped the build with no image left in the output:

| Change | Stopped by |
|---|---|
| the row of `ZwClose` made a comment | "import ntoskrnl.exe!ZwClose is not in" the list |
| a row `ZwQueryValueKey`, which the image does not import, added | "is not imported" |
| a write to port `E9h` added to the release image | `WRITE_PORT_UCHAR` not listed for the release, and refused by name |
| the stamp misspelt | "no stamp" |
| the test build's flavour marker in the release image | "flavour markers" |
| a compile fault in `rdcu_pfw_ntdec.c` | the build failed |

## The repository's checks

| Check | Result |
|---|---|
| `scripts/build-wdm.ps1 -Arch x86`, rdc-usb-core at `f32a14b` (`src/wdm/core.commit`) | every x86 image built, `rdcupfw.sys` both flavours the sizes above |
| The import check over `out\wdm`, release and qemu | 4 binaries each within their lists |
| The names check, the two images named | no name of xHCI98's parts left |
| The settings check | 209 settings, each written or listed and documented |
| The text check | 906 files |

`tests/test-checks.ps1` was run for step 6 (`rdcupfw-vxd-arrival.md`) and not again: the checks' scripts are unchanged by this step but for the names check's list of outputs.

## Not run

- The whole build, `scripts/build.ps1`, and the full names scan.
- E3 of design record 0017, section 11.3, step 11's. The image has not been loaded.
- The packages: step 10's.
