# The first three moves of the split

What was run and read for the first three moves of `src/wdm`'s split into rdc-usb-core (`roadmap.md`, task 2.11; `design/notes-wdm-split-survey.md`, sections 10 and 10.1): strict mode's check (`rdcu_hcd_strict.c`), the reset request's reason record (`hcdSvcRecordRecLocked` of `rdcu_hcd_svc.c`) and the trace of a counter block (`hcdCountersTrace` of `rdcu_hcd_log.c`), each moved into rdc-usb-core's `candidate/xhci98`. Each move was built and checked before the next. The guest reading is an emulator reading, in QEMU, and single. Nothing here was read on a real machine.

## The commits

| Move | rdc-usb-core (branch `wt/split-1`) | This repository (branch `wt/split-1`) |
|---|---|---|
| Before | `3fb7ce0b7a8da8f2a1546847d92d726b9daccc99` (`candidate/xhci98` as `src/wdm/core.commit` pinned it) | `b9aa39a` |
| 1, strict mode's check | `b6a17e7a024c2f722c5dde59c7b5b4fc7bf1bee9` | `adcb48a` |
| 2, the reason record | `c63577eef907468d0148281673405e86ea83bed5` | `f377f3e` |
| 3, the counter trace | `d79d004d68af20cb6398f7212f91a04eb242213e`, and `65226052770f77882480275e2fb57e78aff3662f`, which adds only the provenance row of the moved files | `3f01cce` (its `core.commit` names `6522605`, whose `candidate/xhci98` is `d79d004`'s) |

Each commit here sets `src/wdm/core.commit` to the rdc-usb-core commit of its move. The source is xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`.

## The checks, after each move

| Check | Move 1 | Move 2 | Move 3 |
|---|---|---|---|
| rdc-usb-core `scripts/arrival/strip_compare.py` (116 files, 592,731 code tokens) | 0 differences | 0 differences | 0 differences |
| rdc-usb-core `scripts/arrival-usbnt/ranges.py check --map scripts/arrival/hcd-ranges.json` | 2 sources, 6 ranges, 36 edits; 0 differences | 3 sources, 9 ranges, 38 edits, 1 new file; 0 differences | 4 sources, 12 ranges, 40 edits, 2 new files; 0 differences |
| rdc-usb-core `ranges.py check` with its own map (WINUSB 1.4's, `ranges.json`), unchanged | 0 failures | 0 failures | 0 failures |
| rdc-usb-core self-tests: `strip_compare.py` (51 checks), `ranges.py`, `apply_renames.py` (33), `find_citations.py` (42), `arrival-usbnt/arrival.py` | 0 failures each | 0 failures each | 0 failures each |
| rdc-usb-core host suites, `candidate\xhci98\test\run-host-tests.cmd` (MSVC 6.0 and WDK 7.1, xHCI98's `tools\MSVC600` and `tools\WinDDK71`) | 38 suites, 0 failures | 38 suites, 0 failures | 38 suites, 0 failures |
| This repository's `scripts/arrival-wdm/arrival.py check` | 52 files, 0 differences | 52 files, 0 differences | 52 files, 0 differences |
| `arrival.py --self-test` | 0 failures | 0 failures | 0 failures |
| The four images, `scripts\build-wdm.ps1 -CoreDir` the core's worktree (Windows 2000 DDK with MSVC 6.0 for x86, WDK 7.1 for amd64) | built | built | built |
| `scripts\check-imports.ps1 -Flavour release` and `-Flavour qemu` | pass | pass | pass |
| The imports of each image, by `-Report`, against the image built before the moves | the same | the same | the same |
| `scripts\imports\` | unchanged | unchanged | unchanged |
| `scripts\check-settings.ps1 -CoreDir` | exit 0, 90 settings | exit 0, 90 settings | exit 0, 90 settings |
| `tests\test-checks.ps1` | 118 cases passed | 118 cases passed | 118 cases passed |
| `scripts\check-text.ps1` | pass | pass | pass |

No suite of xHCI98's tests the moved code: its `test_strict.c` tests the table (`xhci_strict.c`), already among the 38, and no suite reached `hcd_strict.c`, `hcd_svc.c` or `hcd_log.c`. Each moved file was compiled alone as the host suites compile the core, MSVC 6.0 `cl /c /W3 /WX /Za /DXHCI_HOST_TEST`, once as is and once with `DBG=1` and `XHCI_DBG_LIVE` so that the trace channel is in: no warning, no error, no kit header.

## The images

Bytes. The x86 images carry, after their sections, debug records that hold the path of the tree built, so their size follows the length of that path: the figures from the main checkout (`431,372` and `525,662`) are 15 bytes more than those from this worktree, whose path is 15 characters shorter. Built in this worktree:

| Image | Before | Move 1 | Move 2 | Move 3 |
|---|---|---|---|---|
| x86 release | 431,357 | 431,389 | 431,421 | 431,421 |
| x86 qemu | 525,647 | 525,647 | 525,615 | 525,615 |
| amd64 release | 488,960 | 488,960 | 488,960 | 488,960 |
| amd64 qemu | 977,920 | 977,920 | 977,920 | 977,920 |

The code section, `.text`, its virtual size, against the tree before the moves built again at a path as long as this worktree's (its four files had the sizes of the "Before" column above); no other section changed:

| Image | Before | After move 1 (the same after moves 2 and 3) |
|---|---|---|
| x86 release | 377,826 | 377,858 (+32) |
| x86 qemu | 463,610 | 463,612 (+2) |
| amd64 release | 456,002 | 455,826 (-176) |
| amd64 qemu | 933,908 | 933,940 (+32) |

Why the code changed: the first move gives strict mode's functions their own state, `XHCI_STRICT_RUN`, in place of `HCD_CONTROLLER`; they now reach the extension and the counter block through two pointers instead of as fields of the controller, `HcdStrictStart` stores the two, and the six call sites pass the state's address. The compiler's code for that differs by the bytes above, smaller where the fields' offsets inside the small structure take shorter encodings than their offsets inside the controller. The second and third moves moved functions unchanged into files of their own and changed no section's size. The x86 file sizes moved further between moves 1 and 2 with no section changing: the debug records after the sections (frame-pointer-omission records and the like) follow the object files the linker is given, and move 2 added one. No behaviour was changed by any move.

## The guest reading

Read once, on Windows 2000 Professional SP4, x86 (xHCI98's image, SHA-256 `6c77e4f02bcdd251b25f2551646a62a5db8cd6f0b6173b15f29838037ccf32df`, through a qcow2 overlay; the base was only read), in QEMU 11.1.0 (`-machine pc,acpi=off -cpu pentium3,-apic -m 512`, `qemu-xhci` with four USB 2 and four USB 3 ports), with the qemu flavour of the last move's build: `x86\rdcuxhci.sys` SHA-256 `2e60282bed19a947d4f648490224ff682a4b41c0a3ac988599fde37c7cb9375f`, 525,615 bytes (rebuilt with `core.commit` at `6522605`, the image differed only in its time stamps), with its `rdcuxhci.inf` (`c6074ca7870a507adfe65d6632299ff7d2cc81062b2629b573f9ad4e1e479221`). The method and scripts are those of the first reading of this driver on the NT family (`tests/guests/rdcu-nt/` on branch `wt/guests-nt`, commit `1d8d8d0`), copied unchanged and run from a scratch folder, with the device tool built from them; the package made by their `make-package.ps1`.

| Item | Read |
|---|---|
| Install | Have Disk (`rdcudev havedisk`) exit 0; `rdcuhlpr.sys` skipped by setup as in that reading |
| The driver loads, the controller starts | After a cold start: service `rdcuxhci` running (state 4), `System32\drivers\rdcuxhci.sys` version 0.1.0.0, 525,615 bytes; the controller "USB 3 Controller (Red Hat QEMU xHCI) (RDC)" and the root hub "USB 3 Root Hub (RDC)" problem 0 |
| Keyboard | The token typed through the USB keyboard arrived (`K635064`, after 20 s) |
| Mouse, tablet | QEMU's `info mice` named the USB mouse, then the tablet, as the active pointer, and the screen changed where each moved (620 pixels each) |
| Stick at SuperSpeed (5,000 Mbit/s) | Drive E: after 5 s; a 1 MiB file written and compared in the guest, the stick's own file compared: both passed; read back from the stick image on the host, `RAND1.BIN` SHA-256 `6634ae1c0691dcdccfcf2b802a5a0737c98c1f0f0bfd2ddeff61715b4d3cac6a`, equal to the source's |
| Stick at High Speed (480 Mbit/s, the next start with no USB 3 ports) | Drive E:; written and compared in the guest: passed; the file was not on the stick image afterwards, as in the first reading on Windows 2000 (its note 10), so its hash was not compared on the host. Corrected by later readings, this cell as first written kept: the loss is Windows 2000's own delayed write of the directory entry and FAT, with the stick unplugged before it (`w2k-highspeed-stick-directory-loss.md`); with the volume flushed and 20 s let pass before the unplug, the file was on the image with a matching hash on Windows 2000 in both flavours (`rdcuxhci-nt-followup.md`; a later build of `src/wdm` than this record's, so not a reading of these moves' images) |
| The test build's trace (port 0xE9) | 217, 625 and 357 lines over the three starts after the install, all the driver's; the counter block's trace, the moved `hcdCountersTrace`, among them (`devices addressed`, `slots enabled`, ...); the lines the scripts flag are counter labels holding "refused" or "failed" with the value 0, no error; no `strict.` line, so strict mode found nothing to report |
| Uninstall | The device removed and its OEM INF deleted; switched off |

The run took 811 s and ended at its last phase. QEMU was started by the script and ended by it: each process it listed in `pids.txt` (four) was gone afterwards; no other QEMU process was touched.

## Not read

- The other moves of task 2.11; the 64-bit guests; the release flavour on a guest; a repeat of the reading.
- XP SP3 and 7 SP1, 32-bit: this project's 32-bit package does not install on XP, Vista, 7 or 8.1 because its INF names the helper image `rdcuhlpr.sys`, which the build does not make yet (design record 0001, F5), as the first reading of the driver on the NT family records (`rdcuxhci-first-reading-nt-family.md` on branch `wt/guests-nt`, answer 2): unrelated to the moves, so not chased; Windows 2000, whose setup skips the missing file, was read instead.
