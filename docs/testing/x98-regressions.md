# Regression tests of xHCI98's installer fixes

What was run to hold, in the installer's pure rules (`src/installer/rdcu_inst_core.c`), fixes xHCI98 made after problems its issue pages record (xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`, `docs/issues/`). The rules arrived with the installer (`src/installer/ARRIVAL.tsv`); xHCI98's own `test_inst`, which held them, did not (`src/installer/README.md`). The installer suite is host-only. A test note under the light process for host tests (no change to driver or installer code).

## The suite

`test_x98_inst` (`tests/host/test_x98_inst.c`, with `rdcu_inst_core.c`; a row of `tests/run-host-tests.ps1`):

| Rule | What it holds | xHCI98 issue |
|---|---|---|
| `inst_uas_absent_runs` | A devnode not present now that runs `rdcuas` is updated on 2000 to 7 when its driver is older than the package's, or equal or newer with `/force`; never on 98 SE and ME, on 8 to 10, with the UAS driver out of the run, with its group's verdict not OK, for a present devnode, another service or no service, or a version not read | 23 (an update left the UAS disk driver at the earlier version when no UAS disk was plugged in) |
| `inst_uas_here` | 98 SE to 7 take `rdcuas`; 8 to 10 take none, Windows' own UAS driver serving UAS disks through the bus | 23 |
| `inst_di_nocopy` | A job whose files were placed first copies nothing, so 98 SE does not ask for its own CD at a second copying job | 23 (on 98 SE an update with a UAS disk plugged in asked for the Windows CD) |
| `inst_psw_propose`, `inst_psw_write_now` | The Intel port switchover is proposed only for a newly listed controller with no value of it read set, the machine-wide value unset and the scan read; written only after an install that succeeded, unanswered, not listing, not cancelled and with its take not stopped | 27 (HP 7-series laptops: the blue ports reach the xHCI only with the switchover on) |

These are the rules alone; where `src/installer/rdcu_inst_eng.c` calls them is not held by this suite.

## What was run

- GCC 15.2 (32-bit, `-std=gnu89`), with `rdcu_inst_core.c` staged as the runner stages it: 32 checks, 0 failures.
- Altered copies of `rdcu_inst_core.c`, built in its place, each of which must fail the suite: six, six caught (the absent update never owed; owed on 8 to 10; `rdcuas` taken on every system; a placed job copying again; the switchover proposed over a value already set; written after a failed install).
- MSVC 6.0 (`/W3 /WX /Za /DXHCI_HOST_TEST`) and Open Watcom 2 (`-w3 -bt=nt`), with the sources `tests/run-host-tests.ps1` gives the suite, staged as it stages them (the compilers called directly, not through the runner): 32 checks, 0 failures, exit 0 under both; no warning under MSVC 6.0; under Open Watcom 2, three W202 warnings for functions defined and not called (`check_eq_impl` in `test_harness.h`, `inst_has_bytes` and `inst_le_byte` in `rdcu_inst_core.c`).

## The guest rig

`tests/guests/x98reg` (its `README.md`): five legs on the exit matrix's machinery (`tests/guests/matrix`, imported), each the trigger of a problem xHCI98 fixed, set up by the qemu flavour's test values, and a judge (`run_x98reg.py check`) that holds each leg's start trace (port 0xE9) and the matrix's own checks: `x11e460` (issue 11: the Sunrise Point USB 3 speed table, `RdcUsbQemuPsiE460`, a stick at SuperSpeed), `x12busy` (issue 12: the command engine busy at the first enumeration, `RdcUsbQemuStartHold`, a keyboard attached at power-on), `x12dead` (issue 12: a line interrupt that never fires, `RdcUsbQemuDeadLine`), `x31ring` (issue 31: a controller below xHCI 1.0 asked for the large event ring, `RdcUsbQemuHciVersion` and `RdcUsbXhciEventRingTrbs`) and `x30aud` (issue 30: Windows 2000's `usbaudio.sys` SELECT_INTERFACE with a URB header of 0, the tone played and the malformed-URB counter read as 0). Several of the driver's own notes for these paths go only to its log ring, not to port 0xE9; the README says, leg by leg, what the judge can and cannot see. `python -I tests/guests/x98reg/selftest.py`: 167 checks, 0 failed, on made-up traces and records. All five legs passed in one Windows XP SP3 emulator run with the qemu-flavour package. The [post-split xHCI record](post-split-xhci.md#xhci98-issue-cases-and-controller-coexistence) gives the verdicts and package evidence for `x98i-x98reg-xp-r2-ps2`.
