# The rig evaluators' self-tests

The guest rigs under `tests/guests/` each end in a step that reads what the
guest left behind - a log, a screen, a `result.json`, a report or a trace -
and decides a verdict from it: per item `read working`, `read failing` or
`not read`, or a whole-run `PASS`, `FAIL` or `NOT READ`, or an exit code. A
wrong evaluator gives a false pass or a false fail in the release round, so
each is covered by a host self-test that feeds it small synthetic inputs
(never real guest logs, never keys) and checks its verdicts, its failure
branches, and that a missing or truncated input fails rather than passes.

This table lists the files that decide a verdict and the tests that cover
them. Some runners delegate the verdict and some decide it themselves.

| File | What it decides | Test file | Reason if left out |
|---|---|---|---|
| `evaluate_e0.py` | Reading E0: each item (controller start, keyboard, mouse, stick, composite audio, disable-enable-remove-scan) `read working`/`read failing`/`not read`, from `result.json` and the split logs, into `summary.txt` | `test_e0_eval.py` (this lane) | |
| `cmrig/cm_eval.py` | The connection manager legs' `PASS`/`FAIL`/`INCOMPLETE` from the ring log, serial report and plug record | `cmrig/test_cm_eval.py` | |
| `installer/tb_eval.py` | The Thunderbolt and USB4 readings' checks from the legs' files and lines | `installer/test_tb_eval.py` | |
| `installer/upg_eval.py` | The upgrade readings' checks from the legs' files and lines | `installer/test_upg_eval.py` | |
| `hlpr/hl_check.py` | The x86 helper's timer verdict from the report's counters and the start record | `hlpr/selftest.py` | |
| `f6install/ustor_check.py` | Design record 0058's trace judges: `PASS`/`FAIL`/`NOT READ` from the port 0xE9 trace | `f6install/selftest.py` | |
| `matrix/legs.py` | The exit matrix's leg verdicts from the leg files and lines | `matrix/test_legs.py`, `matrix/test_rigparsers.py` | |
| `matrix/pairverdict.py` | The paired verdict of a control reading: both pass, ours only fails, both fail, xHCI98 only fails, not decided, from two records of the same leg | `matrix/test_pairverdict.py` | |
| `detect/condense.py` | One row per controller and the detection rule's answer from an RDDET report | `detect/fixtures/check.py` | |
| `cmdline/cl_check.py` | The command-line leg's items from the Tree's list, the script installer's listing and the other texts | `cmdline/selftest.py` | |
| `ctlown/ol_check.py` | The own-driver-against-served readings' checks | `ctlown/selftest.py` | |
| `instlog/il_check.py` | The install-log place readings' checks | `instlog/selftest.py` | |
| `tray/tray_check.py` | The tray leg's items from the COM1 lines and the pixel counts | `tray/selftest.py` | |
| `byhand/byhand.py` | The by-hand install and update readings' checks | `byhand/selftest.py` | |
| `ss/run_ss.py`, `ss/ss_cases.py` | UAS send-back, refusal and timeout, same-handle interrupted I/O, and matched TD Size boot verdicts from devnodes, COM1, disk read-back and model traces | `ss/selftest.py` | |
| `s5-handback/s5_eval.py` | Windows 9x shutdown, DOS exit and completion fault verdicts from COM1, live notes, the model trace and PCI samples | `s5-handback/test_s5_eval.py` | |
| `rdcu-nt/run_rdcu.py` | XP Renesas start verdict from the controller and root hub devnodes, per-boot driver ring and cold-boot power-off | `rdcu-nt/test_rdcu_renesas.py` | |
| `nt/class/fatcheck.py` | A FAT16 stick image on the host: the FAT copies, every chain, no cross-link, no lost cluster, the clean flags, files against references; exit 0 when clean | `nt/class/selftest.py` (this lane) | |
| `nt/usbnt-baseline/summary.py` | One row per baseline run (driver, controllers, mode, mouse, keyboard, stick, write, restart, hub, audio, hot plug, restart, shutdown) from `run.log` and the floppy files | `nt/usbnt-baseline/selftest.py` (this lane) | |
| `nt/setupkbd/oemcheck.py` | `src/nt/TXTSETUP.OEM`'s `[Config.rdcuusb]` against `src/nt/rdcuusb.reg`'s values, and the disk's files named; exit 0 when they agree | `nt/setupkbd/selftest.py` (this lane) | |
| `nt/checkexports.py` | Each import of a PE image held to the exports of each system's own files; exit 1 on any import not exported | none | Its input is the system's own PE files read by `scripts/gap/pe.py`, and a host test would have to build PE images in the test; the four evaluators of the smoke-set rigs above took this lane's slots. |

The four untested ones this lane covered are the evaluators of the rigs the
release round's minimal smoke set uses (one install-and-use reading per
system family, an xHCI controller, on the release candidates): reading E0's
verdict (`evaluate_e0.py`, the parity baseline the smoke compares against),
the NT class-cores reading's stick check (`fatcheck.py`, run at the end of
every `ntclass.py` reading), the WINUSB 1.4 NT baseline's summary
(`summary.py`), and the NT text-mode Setup keyboard's driver-disk agreement
(`oemcheck.py`). Each test's inputs are synthetic: built in the test, never
taken from a real guest log or a key.

Each self-test runs with the standard library alone:

```
python -I tests\guests\test_e0_eval.py
python -I tests\guests\nt\class\selftest.py
python -I tests\guests\nt\usbnt-baseline\selftest.py
python -I tests\guests\nt\setupkbd\selftest.py
python -I tests\guests\ss\selftest.py
python -B tests\guests\s5-handback\test_s5_eval.py
python -B tests\guests\rdcu-nt\test_rdcu_renesas.py
```

The SuperSpeed self-test feeds synthetic result folders to the saved-result
evaluator and checks both verdicts for all six cases. It checks duplicate
devnodes, missing and truncated evidence, and the runner exit for a malformed
result. The timeout fixtures require a driver-triggered re-arm and a second
SuperSpeed enumeration. The recovery fixtures exercise the host's idle,
suspend and COM2 confirmation sequence with simulated monitor and guest
responses. These are host tests. Guest readings for 5.4-R, 5.5-R and 18.6-R
are still owed. Model 5298ce6 cannot supply the timeout reading because its
hold blocks RxDetect re-arm and its monitor release connects the drive at
High Speed.

The S5 and XP Renesas suites passed 9 and 4 host tests. The S5 suite
caught altered copies that expected the wrong stock EHCI outcome or
accepted a late hand-back. The Renesas suite caught copies that accepted
the install boot's note as cold-boot evidence, ignored an install-boot
note in the ready control, or treated a successful host quit as a
clean guest power-off.

An altered copy of each evaluator (one decision edited: a condition flipped,
a required line dropped, an exit code swapped) must be caught by its test;
the unaltered baseline passes first. The altered copies live in the lane's
scratch, not here.
