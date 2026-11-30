# The import list of RDCUQUAL.EXE

Roadmap task 13.6. The package carries `tools\rdcuqual\RDCUQUAL.EXE` once `src/wdm/core.commit` names a core that holds the field guide (`rdcuqual-pin.md`). The first whole build with the core pin at `d3a3a823a49d` (`core-pins-d3a3a82.md`) stopped in the import check: `RDCUQUAL.EXE: no import list`. Host-only; not visible in a guest.

## What changed

`scripts/imports/rdcuqual.exe-x86.allow`, one row, `VXD!C321.4DC3 all`, with the note why it is not a call. The program is rdc-usb-core's DOS check of a machine (its `scripts/build-rdcuqual.ps1`), an LE image with a DOS extender's stub, which `scripts/check-imports.ps1` reads as a VxD (a byte scan for `int 20h` and the dword after it). `check-imports.ps1 -Report` on the image from that build prints one match, and the bytes around its file offset, `0x1D3BB`, are a run of the program's software-interrupt stubs (`CD NN C3`, `int N` and `ret`), the stub for `int 20h` followed by `C3 CD 21 C3`: the dword read as device `C321h`, service `4DC3h`. That is the case the README of `scripts/imports` names, a false match listed with its note.

## What was run

| Run | Result |
|---|---|
| `scripts/check-imports.ps1 -Path <that RDCUQUAL.EXE>` | the image (x86): 1 service call, in its list; 1 binary within its list |

## Not read

The image was read by the check only. No DOS machine or guest ran the program; whether the program works is not tested here.
