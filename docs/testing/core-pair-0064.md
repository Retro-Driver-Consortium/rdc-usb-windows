# Rdc-usb-core's record 0064 pair change: the status record's builder and the SMBIOS half from the core

rdc-usb-core's design record 0064, section 7 (its question 1327) asks this repository, once its pin is past that record, to drop its copies of the connection manager's status record's builder and of the SMBIOS half of `cm_oscp` and to take the core's (question 1501). Both pins name rdc-usb-core `e83c301f1f6c9d9a67bf50791630c83a7eea4b4f` since `core-pins-e83c301.md`; this change is made on that. Host-only; not visible in a guest: the code the images run is the same (below).

## What changed

- **Gone**: `src/include/rdcu_cm_status.h`, `src/wdm/cm/rdcu_cm_status.c` and `src/wdm/cm/rdcu_cm_statb.h`, with their rows, their plan entries, their rename rows (`cm_status.h`, `cm_status.c`, `cm_statb.h` and the two include guards, and the installer's extension of the first to C strings) and the two regions that pointed `cm_qryb.h` and `cm_statb.h` at `../cm_status.h`.
- **In their place**: the core's `src/usb4/cm_status.c`, `cm_statb.h` and `cm_status.h`. `src/wdm/cm/sources` lists `cm_status.c`, which `scripts/build-wdm.ps1` stages into the connection manager's `cm` folder with the rest of the core's `src/usb4`, as before; `rdcu_cm.h` includes `cm_statb.h` and `rdcu_cm_qryb.h` `cm_status.h`, xHCI98's own lines again. The installer (`rdcu_inst_ej9x.c`, `rdcu_inst_eng.c`), the USB Tree (`rdcu_tr_core.c`, `rdcu_tr_core.h`, `rdcu_tr_red.c`, `rdcutree.c`), the mark service's pure half (`src/wdm/rdcu_mark_core.c`) and three host suites (`test_ej9x.c`, `test_tr.c`, `test_trred.c`) include `../include/cm_status.h`, which `scripts/build-programs.psm1` stages from the core's `src/usb4` (question 1514); the installer's arrival maps xHCI98's `../src/cm/cm_status.h` to it by a path rule.
- **`cm_oscp.c` and `cm_oscp.h`** keep the NT route (the WMI node's reader with its own `cmOscpIn` and `cmOscpGet32`, the members, the read route, ECAM, the boot guard). The SMBIOS half left them: `CM_OSCP_STR_MAX`, the profiles, `CmOscpHash`, `cmOscpString`, `cmOscpSetShort`, `CmOscpSmbios` and `CmOscpMatch`, with the reasons, `CM_OSCP_SMBIOS`, `CM_OSCP_PCI`, `CM_OSCP_PROFILE` and their declarations, now the core's `cm_oscs.c` and `cm_oscs.h`, which `cm_oscp.h` includes. `src/wdm/cm/sources` lists `cm_oscs.c` after `cm_oscp.c`; the installer compiles it beside `cm_oscp.c` with the same two defines; `test_cm_oscp` and `test_cm_oscp_rel` link it. What left is six regions of the wdm arrival and a line rule for `sources` (the lane's fragment of `scripts/arrival-wdm/permitted-differences.json`).
- **`tests/host/test_cm_oscp.c`** keeps the NT cases; its three cases of the SMBIOS half (`test_smbios`, `test_smbios2`, `test_match`), 38 checks, are the core's `tests/xhci98/test_cm_oscs.c`, as record 0064, section 7 has it: five regions of the installer's arrival (the lane's fragment of `scripts/arrival-installer/permitted-differences.json`).
- **Not taken now**: `rdcutbv.c` and the connection manager's settings table at version 2, which section 7 ties to a unit that links `rdcutbt.c`; none here does (question 1513).
- Sixteen manifest rows refreshed by `scripts/refresh-arrival-sha.ps1` into the lane's fragments; the import lists are unchanged: neither core unit calls the system.

## The comparison, before the copies left

Each old copy (this repository at `a0bb28a1`: `rdcu_cm_status.c` `069404420e170532ba431c75115d2cc457d15eb8a5547059212bb59513ee8a16` with `rdcu_cm_statb.h` `fe312e1671537d062744eff4f4406442fa53a22cd82ae673db0dc030ecc40e9a` and `rdcu_cm_status.h` `a53ba0105278ea9e185d49f2dc361eb919460f2b400b7b5f4daa17ea6b68dace`; `cm_oscp.c` `de3fa66db5afb0152fece2e672c63b10763ba857a0e6c625ac1277ed4cc88c9e` with `cm_oscp.h` `b621bddf3cb15702fbbcd6cdf990b42b8cc9b159a7482f4c51eff3b92fe2c240`) against the core's unit at `e83c301` (`cm_status.c` `453c3004c269b8d6d72060a5b6e1bb88ca81f93c4e6426290262f822f143d90c`, `cm_statb.h` `d5b3baa708e6967f1a6b50024b0b8222dfcef21e39971402103dad5f6bee8664`, `cm_status.h` `35cf77d523b18c02648db653b109b4670c579064f27fd5cfe329d62f356e8b0c`; `cm_oscs.c` `910105ae0f7bb8ae076f6b0666b0838ef1267c5b4f35a17ca480a177fbc11c5b`, `cm_oscs.h` `226c07863523538bde485bcaa6c1ae3bbf7d73c0daee977026b4c4b620d57431`), all as checked out with CRLF. The program is not tracked (question 1515); what it did:

- **The text.** With comments and white space taken out, `rdcu_cm_status.c` and `cm_status.c` differ in one line, the include of the builder's header by its name; the layouts differ in comments and include guards alone; the builders' headers also change the layout's include from `../rdcu_cm_status.h` to `cm_status.h`. The lines that left `cm_oscp.c` are `cm_oscs.c`'s but its include and its own copy of `cmOscpIn`, the same four lines `cm_oscp.c` keeps.
- **The same inputs to both.** Each old copy compiled with its exported names changed by defines (`CmStatusBuild` to `OldCmStatusBuild` and so on, the profiles too) and linked into one program beside the core's unit; GCC 15.2 as a 32-bit C89 program, under each of the four sets of defines the copies are built under: `XHCI_HOST_TEST` (the host suites), `XHCI_HOST_TEST` with `CM_OSCP_RELEASE` (the installer), `XHCI_FLAVOUR_QEMU` and `XHCI_FLAVOUR_RELEASE` (the driver's two flavours). For each set, 200,000 cases of each function from one xorshift generator (seed `0x2545F491`), each answer and every byte written compared:
  - `CmStatusBuild`: `CM_STATUS_IN`, `TBT_ICM`, `TBT_U4CM` and `XHCI_TBT_BINDS` filled with bytes half 0, a quarter 0 to 3 and a quarter any value, under each kind of connection manager (none; the firmware's; the software one with and without the bindings; both given with the kind as filled); the record and the whole buffer around it compared;
  - `CmStatusChanged` over the record just built against a copy with one byte changed or not, at lengths equal or not; `CmStatusStamp` over the same buffer with four random words;
  - `CmStatusPciPath` over a made-up configuration space (functions present by a hash, a read refused one time in 64, header types and bus numbers from the hash), up to nine elements of room, the path, its count, the answer and the sequence of reads compared;
  - `CmOscpHash` over strings with spaces at either end; `CmOscpSmbios` over tables of one to four structures (types 0 and 2 and others, short and long formatted areas, string sets with empty, long, 64- and 65-byte strings, a few bytes changed, some cut short) and over random bytes, the answer and the identity compared; `CmOscpMatch` over each profile's identity, changed in one bit or not, and over random identities, the answer and the data byte compared; and the profiles, count and bytes, compared.

  Result: 0 differences in every set (2 profiles under `XHCI_HOST_TEST` and `XHCI_FLAVOUR_QEMU`, 1 under the other two).
- **Its reach.** Under `XHCI_HOST_TEST`, with 20,000 cases each, the comparison runs 95.86% of `cm_status.c`'s 338 lines and 99.05% of `cm_oscs.c`'s 105 (GCC's line coverage). Seven copies of the old side, each changed in one place, were run through it with 2,000 cases each, and each was caught: the approval word of a device approved at boot (580 differences), a kept tunnel's state (1,264), a device's depth masked to 7 bits (458), the function scan's first-function test (906), the hash's multiplier (2,102), the trailing-space trim (549) and the bounds test `cmOscpIn` (237).
- **The core's suites over both.** `tests/xhci98/test_cm_status.c` (`70b98fd201b132d5c73d5524c839b781892a6cbc1627d571f73f9dbf6da8028d`) and `test_cm_oscs.c` (`92985c810ab79d8bdcf75c435d1edf6ecf2fc2a86f4899613bc5908efa47cb29`), each built over the old copy and over the core's unit, with `XHCI_HOST_TEST` and with `CM_OSCP_RELEASE` too: 149 checks, 0 failures and 38 checks, 0 failures every time.
- **The code generated.** Microsoft Visual C++ 6.0, `cl /c /O2 /W3`, no debug information, with `XHCI_FLAVOUR_RELEASE` and with `XHCI_FLAVOUR_QEMU`: `dumpbin /disasm` of `rdcu_cm_status.c` and of `cm_status.c` is the same, line for line (1,616 lines but the file's name); of `cm_oscp.c` and `cm_oscs.c`, the six functions both hold (`CmOscpHash`, `cmOscpIn`, `cmOscpString`, `cmOscpSetShort`, `CmOscpSmbios`, `CmOscpMatch`) are the same instruction for instruction.

## What was run on the branch

On the build host, single readings, `-CoreDir` or `--core` a detached checkout of `e83c301`, the kits linked into the worktree's `tools`:

| Check | Result |
|---|---|
| `scripts/arrival-wdm/arrival.py check`, `--source-repo` xHCI98 at `044021d` | 160 files, 579054 code tokens compared, 571 permitted regions in 71 files, 136 line rules, 0 differences |
| the same with `--plan net-xhci98.json` | 21 files, 22405 code tokens, 2 permitted regions, 136 line rules, 0 differences |
| `scripts/arrival-wdm/arrival.py --self-test` | 0 failures |
| `scripts/arrival-installer/arrival.py check` | 114 files, 950448 code tokens compared, 1511 permitted regions, 3 line rules, 0 differences; guard table 0 differences |
| `scripts/check-arrival-sha.ps1`, `scripts/check-lists.ps1`, `scripts/gather-fragments.py check` | 312 rows, each its file's; 36 ticked tasks; the fragments gather |
| `tests/run-host-tests.ps1 -Rebuild`, MSVC 6.0 and WDK 7.1 | exit 0, 75 suites each 0 failures |
| the same at `a0bb28a1`, before the change | exit 0, 75 suites each 0 failures; every suite's count the same but `test_cm_oscp` and `test_cm_oscp_rel`, 491 checks each there and 453 here: the 38 of the three cases now the core's |
| `scripts/build-wdm.ps1`, both architectures, both flavours | exit 0: `rdcuxhci.sys` x86 release 527,581 bytes, x86 qemu 624,749, amd64 release 579,584, amd64 qemu 1,133,056, each as `core-pins-e83c301.md` gives it; `rdcucm.sys` x86 release 663,067, x86 qemu 665,051, amd64 release 713,216, amd64 qemu 1,187,328, its warning lines 0, 0, 0 and 2 (both `rdcu_cm_filt.c`'s); with them `rdcuhlpr.sys`, `rdcunet.sys`, `rdcunet6.sys`, `rdcupfw.sys` and the mark service, whose self-test gave 239 checks, 0 failures |
| `scripts/build-installer.ps1 -Programs` the eight that compile `cm_oscp.c` (x86 and amd64) | exit 0: `RDCUINST.EXE` 831,488 bytes, `RDCUSCR.EXE` 811,008, `RDCUFIN.EXE` 401,408, `RDCUWIZ.EXE` 905,216, `RDCUIN64.EXE` 1,246,208, `RDCUSC64.EXE` 1,216,000, `RDCUFN64.EXE` 589,312, `RDCUWZ64.EXE` 1,341,440 |
| `scripts/build-tree.ps1` | exit 0: `RDCUTR32.EXE` 712,704 bytes, `RDCUTR64.EXE` 973,824 |
| `scripts/check-imports.ps1`, and with `-Flavour qemu` | 22 binaries within their lists, each run |

## The altered copies

Each a copy of the host suites' stage the branch's run made (`out/tests/host`) with one fault in the pair change's wiring, built with GCC as a 32-bit C89 program with `XHCI_HOST_TEST`. Unaltered, `test_cm_oscp` gives 453 checks, 0 failures, `test_mark` 240 checks, 0 failures, and the installer's board code (`rdcu_inst_board.c` with `rdcu_inst_core.c`, `cm_oscp.c` and `cm_oscs.c`, `CM_OSCP_RELEASE`) links with no undefined reference.

| Copy | Fault | Result |
|---|---|---|
| a1 | `cm_oscp.h` without its include of `cm_oscs.h` | `test_cm_oscp` does not build |
| a2 | `cm_oscs.c` and `cm_oscs.h` not staged as `include/cm` | `test_cm_oscp` does not build |
| a3 | the core's `rdcutypes.h` not staged beside them | `test_cm_oscp` does not build |
| a4 | the board code linked without `cm_oscs.c` | 2 undefined references |
| a5 | the core's `cm_status.h` not staged in `include` | `test_mark` does not build |

The seven changed copies of the old side in the comparison (above) are the altered copies of the comparison itself.

`rdcuxhci.sys` compiles none of the files changed; its sizes are inferred to show that, no object comparison made. `rdcucm.sys` was not built at `a0bb28a1` here.

## Not run here

No guest: the code the images run is the same (the comparison above), so a guest would show nothing of the change; the release round's smoke of install and use covers the images as they are.
