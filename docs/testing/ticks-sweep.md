# Task 15.1 read on dev, tasks 0.1 and 8.1 left open

Copyright (c) 2026 Retro Driver Consortium. Contributors: ages2001 and yeokm1. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

What was read to tick roadmap task 15.1 and to leave tasks 0.1 and 8.1 open: `dev` at `d3b417e3`, on the tree of a branch made from it that changes documents only. Each clause is read in the files and records as they stand. Nothing was built or run for this record, and no guest was read (host-only; not visible in a guest): the tasks are documents and an arrival already made. The whole build that the first task cites is `whole-build-at-pins.md`'s, not run again. The repository's own check scripts were not run for this record: the harness refused their run, so the text and lists checks of the branch are not read here.

## Task 0.1: `build-and-test.md`, not ticked

`docs/build-and-test.md` still said that nothing in the repository builds and that there was nothing to build yet. It was brought to the build as it is (the intro, the folder table with its `src/ntwdm` row, the scripts row, the build table, the entry point's order, the import check's VxD reader, and the five checks it did not list: lists, arrival manifest, platform, path and key), each sentence taken from `scripts/README.md` and the order of steps in `scripts/build.ps1` (the core's host tests run before any folder's build).

| Clause of task 0.1 | Where it is met |
|---|---|
| The toolchain of each folder | `docs/build-and-test.md`, "Toolchain of each folder" (`src/wdm`, `src/vxd`, `src/nt`, `src/ntwdm`, `src/installer`, `src/tree`, `tests`, `scripts`) and "The rule" (the maintainers' stated departure, MSVC 6.0 and the NT 4.0 DDK; Open Watcom 2 pinned to the installed snapshot) |
| Where to fetch it: filename, version, SHA-256, URL | "Where each toolchain is fetched" and `tools/README.md`, the same values (MSVC600.zip, WIN2KDDK.EXE, GRMWDK_EN_7600_1.ISO, win98se_ddk.exe, the NT 4.0 DDK image, NASM 3.02, Open Watcom 2 by commit); Python 3, QEMU and 7-Zip by version, with no hash, as the tables say |
| How to build from a fresh clone | "Setting up a build host" and "Building"; a fresh clone built whole is read in `whole-build-at-pins.md` (two runs, at its merge commit `7add28d`; the record itself says which parts of it were not read, among them that no single run both ran the self-tests and built every folder) |

Closed afterwards: `toolchain-files.md` records the filename, size, SHA-256 and URL of each tool and task 0.1 is ticked on it. As read for this record: the task asks for each tool's filename, version, SHA-256 and URL, and the tables give Python 3, QEMU and 7-Zip by version only, with no filename or hash, and NASM's archive name and download as unconfirmed. Not read here: the hashes of the tools were not recomputed (they are the maintainers' recorded values, as `tools/README.md` says); the versions of Python 3, QEMU and 7-Zip are as `tools/README.md` records them. `AGENTS.md`'s "Status" paragraph was not read for the same staleness.

## Task 15.1: the arrival of WINUSB 1.4's code

| Clause of task 15.1 | Where it is met |
|---|---|
| Its placement written down | `src/nt/README.md`, "The selection" (what comes here, what is held back, with a reason for each) and design record 0006, "Where code lives" |
| Its controller logic to rdc-usb-core, core by core after the comparison recorded there | rdc-usb-core's design records 0002 (xHCI), 0003 (UHCI, OHCI, EHCI), 0004 (USB4) and 0005 (the common layer and contract) are the comparisons; `src/nt` builds against that repository's cores at `src/nt/core.commit` (`scripts/build-nt.ps1`). The comparisons were named, not re-read, here |
| Its NT side here | `src/nt`: `ntos.c`, `ntmain.c`, `ntdrv.h`, `usbntioc.h`, `ntctl.c`, `ntscsi.c`, `ntinput.c`, `ntkeys.c` and the tools `rdculog`, `rdcumon`, with `src/nt/ARRIVAL.tsv` (16 rows, each naming the source path, WINUSB 1.4 commit `bf571d257a2d3527edfa154f171f9290072ec799`, blob and SHA-256 here, the notices and what changed on arrival) |
| Its class code to rdc-usb-class-drivers | `src/nt/README.md`, "The selection" puts the class drivers there; `src/nt` takes only the operating-system side of the storage and HID cores (`ntscsi.c`, `ntinput.c`, `ntkeys.c`), pinned by `src/nt/class.commit`; design record 0006 |
| Its parts for devices that are not USB left out | `docs/roadmap.md`, "Learned from WINUSB and WINUSB 1.4": PS/2, I2C and SMBus, NVMe and SD card readers on PCI "left out of the RDC USB repositories (maintainers)"; none is among the `src/nt` files above |
| Its provenance recorded, under this repository's licence by the author's recorded grant | `docs/legal-provenance.md` ("The sources", the WINUSB 1.4 row at `bf571d25...`, and the 1.4-pre row) |
| What was read, read again after WINUSB 1.4's next update | `docs/legal-provenance.md`, "Read again": read again at WINUSB 1.4-pre, the row above it. The standing rule to read again at each later update stays in that section |
| The limits its documents state, for the parts taken, in `docs/issues/` | `docs/issues/0027-winusb-stated-controller-limits.md` and `0028-winusb-stated-host-limits.md`, each limit with the section it cites and the task it bears on |

What is not read here: the files of `src/nt` were not compared with WINUSB 1.4's sources again (the manifest's hashes are checked by the build's arrival manifest check, not run here); the 1.4-pre reading is the provenance record's statement, not re-derived. Question 493 retires the host controller driver built from these files (task 15.2); the arrival of the code is a separate fact and stands.

## Task 8.1: not ticked

Left open, as the earlier reading of this task also left it: the task's text, "each holds what its Windows installs and nothing for another", is met for the files this repository builds, but the roadmap's own line for the folders says the class drivers' WDM binaries are not in them yet (task 8.9, which remains open; the test-set `rdcuuac1.sys` is already built, as `installer-class-inf-readings.md` records). The roadmap line for 8.1 states this and was left as it is.
