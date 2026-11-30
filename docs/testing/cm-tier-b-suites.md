# The connection manager's tier B suites

Design record 0017, section 11.2; roadmap task 9.14. Host-only: these are host suites of pure halves of `rdcucm.sys`, which no guest reading can show. Nothing here was read on a machine or in a guest.

## The state-machine suites

The pure halves in `src/wdm/cm` whose comments name a host suite that `tests/host` did not hold: `rdcu_cm_breq.c`, `rdcu_cm_call.c`, `rdcu_cm_eject.c`, `rdcu_cm_irq.c`, `rdcu_cm_iso.c`, `rdcu_cm_marks.c`, `rdcu_cm_noirq.c` and `rdcu_cm_pwrr.c`.

### What arrived

xHCI98's own suites at commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`, by `scripts/arrival-installer/arrival.py make`, each with its row in `tests/host/ARRIVAL.tsv` (written as this lane's fragment) and its plan row in `installer-tree-xhci98.json`:

| Suite | Source | Linked with | What it holds |
|---|---|---|---|
| `test_cm_breq` | `rdcu_cm_breq.c` | | The requirement lists of a hot-added bridge on 2000 and XP: the shapes, the parent's windows, the claims, the ladders, the rewritten lists and their diagnostics |
| `test_cm_call` | `rdcu_cm_call.c` | | The 9x call workers' handoff word: its transitions, the stop, the stale result, the clamp |
| `test_cm_eject` | `rdcu_cm_eject.c` | `rdcu_cm_nvlink.c` | The 9x eject transaction (the ask, its checks, the steps, the result, the vanished child, the claims, the sweeps) and the statement decision |
| `test_cm_irq` | `rdcu_cm_irq.c` | | The interrupt a child filter gives a function hot-added behind a tunnel on 2000's Standard PC HAL: the swizzle, the requirement list's line, the start's strip |
| `test_cm_iso` | `rdcu_cm_iso.c` | | The isolation statement's decision, every input in turn |
| `test_cm_marks` | `rdcu_cm_marks.c` | `cm_ports.c` | The marks answer's table: current entries and tombstones, eviction, the answer's layout, the confirmation |
| `test_cm_noirq` | `rdcu_cm_noirq.c` | | A 98 SE or ME function with no interrupt, started (design record 28 of xHCI98): the window, the rules, the transactions, the journal, the binding flags |
| `test_cm_pwrr` | `rdcu_cm_pwrr.c` | | The system SET_POWER's route and the 9x shutdown with no device IRP |

Each is linked as xHCI98's `test\run-host-tests.cmd` links it at that commit, and `tests/run-host-tests.ps1` stages `src/wdm/cm` as `include\cm` for them. `test_cm_breq` and `test_cm_irq` are built on amd64 too, as xHCI98's runner builds them, since their resource descriptors are larger there.

Changed on arrival, beyond the maps: eight path rules in the plan send the suites' `../src/cm/cm_*.h` includes to `../include/cm/rdcu_cm_*.h`; one permitted region (this lane's fragment of `permitted-differences.json`): `test_cm_noirq.c`'s binding case passes 13, the length of `RDCUXHCI.SYS` with its terminator, where xHCI98's passed 11 for `XHCI98.SYS`, since the map renamed the name and not its length (read first as a failure: `xhci pair, case not significant (got 7, want 15)`); and the dates of two comments, in `test_cm_marks.c` and `test_cm_noirq.c`, removed. `arrival.py check`: 122 files, 1632 permitted regions, 0 differences.

### This project's cases beside them

`tests/host/test_cm_smgap.c`, linked with `rdcu_cm_eject.c` and `rdcu_cm_marks.c`, holds four rules the arrived suites let an altered copy break (below): an eject ask whose unit is its member is malformed; a dword written through the dword-only route only at an offset that is a multiple of 4, and nothing written otherwise; a member's oldest tombstones evicted when its set is full, the 32 newest kept; and the table's generation from `0xFFFFFFFF` to 1, never 0.

### Runs

Built with `-Rebuild` from a copy of `tests/run-host-tests.ps1` that keeps only the `test_cm_*` rows (the same commands, stage and cache), MSVC 6.0 (`cl /nologo /W3 /WX /Za /DXHCI_HOST_TEST`) and, for the amd64 legs, WDK 7.1's amd64 compiler; and with WSL gcc (`gcc -m32 -std=c89 -pedantic -Wall -Wextra -Werror -Wno-unused-parameter`, with `-Wno-unused-function -Wno-unused-but-set-variable`: a static function of `rdcu_cm_noirq.c`, `niGet32`, the harness's `check_impl` and one variable of `test_cm_breq.c` are unused in a build; `test_cm_eject` and `test_cm_smgap` with `-std=c99 -Wno-error`, since `rdcu_linkstate.h` carries `//` comments and file-scope layout assertions gcc does not take as constant). gcc's 64-bit leg is not run: its `long` is 64 bits, which `rdcutypes.h` refuses; WDK 7.1 is the amd64 leg.

| Suite | MSVC 6.0 x86 | WDK 7.1 amd64 | gcc x86 | xHCI98's own at 044021d, MSVC 6.0 |
|---|---|---|---|---|
| `test_cm_breq` | 17188 checks, 0 failures | 17188, 0 | 17188, 0 | 17188, 0 |
| `test_cm_call` | 175, 0 | | 175, 0 | 175, 0 |
| `test_cm_eject` | 708, 0 | | 708, 0 | 708, 0 |
| `test_cm_irq` | 141, 0 | 141, 0 | 141, 0 | 141, 0 |
| `test_cm_iso` | 1037, 0 | | 1037, 0 | 1037, 0 |
| `test_cm_marks` | 253, 0 | | 253, 0 | 253, 0 |
| `test_cm_noirq` | 528, 0 | | 528, 0 | 528, 0 |
| `test_cm_pwrr` | 18, 0 | | 18, 0 | 18, 0 |
| `test_cm_smgap` | 16, 0 | | 16, 0 | |

The last column was built from xHCI98's own tree at that commit with the same compiler and flags: every count is the arrived suite's, so no case was lost and the arrived sources answer as xHCI98's did. `test_cm_ports`, `test_cm_nvlink`, `test_cm_oscp` and `test_cm_oscp_rel` were run in the same pass, unchanged (859, 552, 453 and 453 checks, 0 failures).

### Altered copies

Each altered copy is one change to a copy of the shipped source, built in its place with gcc as above and run under its suite; each compiled. Caught means the suite failed.

| Source | Change | Suite | Result |
|---|---|---|---|
| `rdcu_cm_pwrr.c` | S0 asks D3, the others D0 | `test_cm_pwrr` | 13 failures |
| | the 9x shutdown's detach taken on NT too | | 1 |
| | a client suspended in D0 owes nothing | | 1 |
| | the shutdown's configuration kept on 9x | | 1 |
| `rdcu_cm_iso.c` | a loss's drain not a loss | `test_cm_iso` | 6 |
| | a gone function not told | | 258 |
| | the isolation inverted | | 4 |
| | the domain's start not compared | | 66 |
| `rdcu_cm_call.c` | the stop withdraws a detach call | `test_cm_call` | 5 |
| | a stale result taken | | 3 |
| | the result's length not clamped | | 1 |
| | a claim of a call not submitted | | a nonzero exit with no summary line printed |
| | a second submit over a pending call | | 5 |
| `rdcu_cm_irq.c` | the swizzle without the pin's base | `test_cm_irq` | 6 |
| | line 13 given | | 1 |
| | device 32 on the path | | 2 |
| | a list with its own interrupt keeps the added line | | 1 |
| | the filter adds to a list that has one | | 1 |
| `rdcu_cm_breq.c` | the window length's borrow dropped | `test_cm_breq` | 1 |
| | an I/O window above 64 KB accepted | | 3 |
| | a 64-bit BAR's upper dword read as a BAR | | 2 |
| | a prefetchable BAR not seen | | 1 |
| | the 64-bit prefetchable window read as 32-bit | | 3 |
| `rdcu_cm_marks.c` | a tombstone's generation read as unseen when seen | `test_cm_marks` | 6 |
| | a tombstone found as current | | 20 |
| | an unseen eviction not counted | | 2 |
| | the newest tombstone evicted, not the oldest | `test_cm_marks`: passes; `test_cm_smgap` | 2 |
| | the generation wraps to 0 | `test_cm_marks`: passes; `test_cm_smgap` | 2 |
| `rdcu_cm_noirq.c` | the driver names compared with case | `test_cm_noirq` | 2 |
| | a longer name taken for the driver's | | 1 |
| | the swizzle without the bridges' rotation | | 2 |
| | a port with line 0 classified | | 1 |
| | problem 29 on a started function admitted, not excluded (`niProblem`) | | **passes**: not caught |
| | a devnode replaced under the same handle (another hash, `CR_SUCCESS`) not forgotten by `niGone` | | **passes**: not caught |
| `rdcu_cm_eject.c` | a drive with no channel accepted | `test_cm_eject` | 1 |
| | an event after itself | | 2 |
| | a byte write not read back | | 1 |
| | the sweep's guard acts while busy | | 1 |
| | an ask naming its member as its unit accepted | `test_cm_eject`: passes; `test_cm_smgap` | 1 |
| | a dword written at an offset not a multiple of 4 | `test_cm_eject`: passes; `test_cm_smgap` | 3 |

40 altered copies: 34 fail the arrived suites, 4 more fail only `test_cm_smgap`, and 2 pass every suite. The two of `rdcu_cm_noirq.c` are not shown equivalent: the arrived suite's case "another hash: forgotten" passes with `niGone`'s hash test removed, so another path forgets that entry there, and no case reads a started function with problem 29. They are recorded as cases to write, against the arrived suite's model, not as defects.

Four changes first tried were dropped as equivalent and replaced by others: `CmBreqClaims` raising the memory claim with no prefetchable window (every branch that reaches it has already set the memory claim to yes); `bqStep`'s full-ladder replacement (no ladder asks for a 17th step: the I/O window is at most 64 KB in 4 KB steps, 16 at most, as `test_cm_breq` reads, and the memory ladders halve from at most 4 GB to 1 MB); `CmEjVanishRetryMs`'s cap (2000 ms doubled reaches 64000 ms exactly, the cap); and `CmEjDecideTake`'s test of the reading's own time against the deadline (redundant while a reading is taken no earlier than it is read, which every caller does).

### The IRQL and lock statements

Each file says its functions run at any IRQL, take no lock of their own and make no system call. Read by build: each of the eight sources compiled alone (`gcc -m32 -c -DXHCI_HOST_TEST -fno-pic -fno-stack-protector -fno-builtin`) leaves an object that needs no outside symbol at all (`nm -u` empty, not even `memset` or `memcpy`) and holds no writable file-scope data (no `d`, `b` or `c` symbol). The driver build compiles the same text: the only difference under `XHCI_HOST_TEST` is `rdcu_cm_eject.c`'s include of `ntddk.h`. So each function's own code holds its statement. One function's real IRQL is its caller's to give: `CmEjByteWrite` calls the read and write routines it is handed, and its comment says so; the driver hands it PCI.VXD's routes at `PASSIVE_LEVEL` on a member's call worker (`rdcu_cm_ejectos.c`), which the build reading does not cover.

The statements about each function's callers were read against every call site in `src` (132 exported functions). Every lock and IRQL claim agrees with the code. Comments that do not (comments only, nothing in the code wrong; not changed here, by the lane's rule):

- `rdcu_cm_call.c`, `rdcu_cm_eject.c` and `rdcu_cm_marks.c` file headers: each says every function is called under the one lock (the slot's block lock, the record lock, the registration list's); some are not, as their own function comments say (`CmCallInit` before the thread is made; `CmEjAskDecode`, `CmEjReplyEncode`, `CmEjBusy`, `CmEjSweepPick`, `CmEjSweepGuard`, the `CmEjDecide*` functions and two in `rdcu_cm_nvlinkos.c` with no lock; `CmMarksAnswer` under the query device's lock, `CmMarksReset` from `CmReenumStart` with none).
- "No caller ... (none in src or tests)" in `CmMarksSync`, `CmMarksConfirm`, `CmCallWithdraw`, `CmCallAge`, `CmEjAskEncode` and `CmEjSweepHeld`: true of `src`; the suites that arrived here call each.
- `CmMarksWasSeen` names `CmMarksBuild` as a caller, which is `CmMarksEvict`; `CmBreqShape`, `CmMarksTouch` and `CmMarksFind` leave out callers in their own file (each at the IRQL and under the lock stated).

## The reader suites

`test_cm_snap`, `test_cm_tagid`, `test_cm_query` and `test_cm_qnet` are a separate piece of task 9.14's work, recorded in `cm-tier-b-readers.md`.
