# The Tree's readers over the drivers' own answer builders: five host suites

xHCI98's suites (3.6.0.0, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`) of the USB Tree's readers that link the connection manager's answer builders, `test_trrst`, `test_trlog`, `test_trpci`, `test_tracpi` and `test_trnet`, arrived in `tests/host` and run by `tests\run-host-tests.ps1` with MSVC 6.0 (x86), rdc-usb-core at `9940f4ba5f5deb0ffaadf1314b49ee73ba49e3c4`, the commit `src/wdm/core.commit` names. These are host readings; **nothing here was read on a guest or a machine**.

## Answer

The five suites pass, beside the 37 other runs of the runner (42 of 42, each built with `-Rebuild`).

| Suite | Checks here | Checks in xHCI98, the same compiler |
|---|---|---|
| `test_trrst` | 297 | 297 |
| `test_trlog` | 482 | 442 |
| `test_trpci` | 271 | 271 |
| `test_tracpi` | 10,606 | 10,594 |
| `test_trnet` | 105 | 105 |

`test_trlog` has 40 more, one per counter word the core added. `test_tracpi` has 12 more, not traced.

## What the first runs found

- `test_trlog` failed on the number of counter names: the Tree's list had xHCI98's 326 words and the structure has 366, rdc-usb-core's record 0034, step 1, having appended 40. The Tree showed those words by number. Both its lists now name them (roadmap question 610), and the suite's case of a word past the table moves from word 330 to 370.
- `test_trlog` failed on the snapshot header's size, 152 bytes in xHCI98's schema 5 and 104 in the schema 6 the Tree reads (`src/tree/README.md`, "The driver's layouts"): the case follows.
- `test_trrst` failed in 20 cases: 19 whose expected texts name the controller or the hub by xHCI98's names inside longer or split literals, which the maps do not reach, or that measure such a text, and one whose service name is in capitals. Each follows, as a permitted region of the arrival. No line of the Tree's restart code changed.
- `test_trpci`, `test_tracpi` and `test_trnet` passed as they arrived.

## The built programs

`scripts\build-tree.ps1` built `RDCUTREE.EXE` (x86, MSVC 6.0) and `RDCUTR64.EXE` (amd64, WDK 7.1). Each run as `/snaptest -selftest-counters` on the build machine exited 0; all 366 names it printed stand at the word `rdcu_tr_hcctr.h` gives them, and the two words past the table came out as `counter 366` and `counter 367`.

`scripts\arrival-installer\arrival.py check`: 107 files, 899 permitted regions, 0 differences.

## Not covered

`test_inst` and `test_trset`, which still need files that are not here; xHCI98's amd64 leg of the suites; any reading of the Tree on a guest, which is in `tree-guest-readings.md`.
