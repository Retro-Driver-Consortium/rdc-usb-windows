# The give-back at an update: the rule's pure half and the engine's half

What was run for design record 0061's step 4 (sections 6.1 and 6.2; roadmap questions 1436, 1467 to 1472 and 1476 to 1478), and what was observed. Nothing here was read in a guest. The first part is the pure half as first built; "The engine's half" below is what was run once the engine's half was written.

## What was run

| What | Where | Result |
|---|---|---|
| `tests/host/test_stk.c` with `src/installer/rdcu_inst_stk.c` and `rdcu_inst_core.c`, gcc, `-std=c89 -pedantic -Wall -Wextra -Werror` | the build host, under WSL, x86 and amd64 | 735 checks, 0 failures each |
| `tests/host/test_ntinst.c` with `src/installer/rdcu_inst_nt.c`, the same | the same | 318 checks, 0 failures each |
| `tests/host/test_w95.c` with `src/installer/rdcu_inst_w95.c`, `rdcu_inst_stk.c` and `rdcu_inst_core.c`, the same | the same | 210 checks, 0 failures each |
| `test_w95pci` and `test_cls`, which link `rdcu_inst_stk.c` or `rdcu_inst_w95.c` too, the same | the same | 46 and 154 checks, 0 failures each |
| `scripts/build-installer.ps1`, every program, before the plan's note of the three boxes was added | a second build host | exit 0, the ten programs built |
| `scripts/build-installer.ps1 -Arch x86 -Programs RDCUINST.EXE,RDCUSCR.EXE`, after that note | the build host | both built, every unit compiling |
| `scripts/check-imports.ps1` over those images | the build host | 12 binaries within their lists |

As in `coexistence-boxes-one.md`, warnings of the arrived `rdcu_inst_core.c` and of the suites' fixtures under gcc's strict flags (strings longer than C89's 509 characters, `missing-field-initializers`, unused static functions, a `maybe-uninitialized` in `test_stk`'s `test_first`) were suppressed for this run; the files this step changes build with none of them.

## What the suites hold

- **Who asks** (question 1467, `inst_stk_gb_asked`): the untick switch, and the user's untick of a box whose first state was ticked; a box the rule left unticked, a box left ticked and the tick switch ask nothing.
- **One controller on 2000 to 10, 98 SE and ME** (`inst_stk_gb`): this project's controller with a record value put back by it; with none, the record read whole, removed (question 1468); with none and the record not read whole, a stop (question 1469); not working and disabled ones of this project's given back as served ones; another maker's, Windows' own, one with no driver and one not present given nothing; one not read a stop; the handback EHCI's alone.
- **One type** (`inst_stk_gb_type`): each of this project's by its record, another's, another type's and one not present passed over, the counts, the part going with them; nothing when not asked, when the handback is given for xHCI, or when none is this project's; one controller not read, or a record not whole, stopping the type with no act made and the stopping one named.
- **Question 171's handback** (question 1470): made by default where the EHCI line reads Windows' own with a controller of this project's, not when the user keeps it, not with none of this project's, not without Windows' own; `/ehci` taken there whatever the box's acting state, `/noehci` taken, both refused; the line "Windows' own EHCI driver is now installed", within 70 characters for two controllers; the handback given back with no ask, a disabled controller of this project's with it, the EHCI part going.
- **The texts**: a row for each act but none, within 60 characters; the refusal naming the type and saying nothing changed.
- **NT 3.1 to 4.0** (`inst_nt_gb`, question 1471, on the package's own `rdcuehcw.inf`, `rdcuxhcw.inf` and `rdcucmw.inf`): `/nouhci` alone takes `rdcuehci.sys` out (the three as one, question 1435) and leaves `rdcuxhci.sys`, its box ticked, and the connection manager; not installed, nothing; `/noxhci` takes `rdcuxhci.sys` out alone; unticked by the rule with no switch, each left (question 1467), `/noxhci` asking nothing of the three; a type of the three ticked keeps `rdcuehci.sys` in the run; a driver with a host no box names beside an unticked type kept in the run, taken out once the host is gone.
- **Windows 95** (`inst_w95_gb_asked`, `inst_w95_gb`, `inst_w95_gb_inf_goes`, question 1471): `/noohci` asks for the three, `/noxhci` for xHCI alone, no switch for none; this project's controllers of the three removed, xHCI's not asked, another's and one not present nothing, one not read a stop; a stop keeps every INF; the three given back take `rdcuehcw.inf` and its image and leave `rdcuxhcw.inf`; one of this project's of the three not given back keeps `rdcuehcw.inf`; `/noxhci` the other way round; nothing asked, nothing goes; the row within 60 characters.
- **The three boxes as one on Windows 95** (`inst_w95_plan`, question 1435): another driver's UHCI controller holds the three unticked, so neither EHCI controller is installed, the xHCI box its own; this project's EHCI controller there reads "Leave (the RDC driver stays)"; `/uhci` ticks the three, this project's EHCI updated and the free one installed with the controller another driver runs; `/uhci` with `/noehci` refused, both named; `/noehci` alone installs none of the three; `/uhci` beside an OHCI controller that could not be read refused; with nothing holding them the three start ticked, a type with no controller showing no box. The suite's earlier cases of a box per type were changed to these.

## Altered copies

Twenty-four altered copies of the new rule, each a one-line change of `rdcu_inst_stk.c`, `rdcu_inst_nt.c` or `rdcu_inst_w95.c` built with the unchanged suite (gcc, WSL, amd64), each failing it: in `rdcu_inst_stk.c`, a box the rule left unticked asking (1 failure), a controller not read given nothing (3), a missing value with a record not whole taken as no driver (2), a record value not taken (8), the handback given to xHCI (1), a stop not holding the type back (3), the handback not kept to EHCI in the type's give-back (1), the handback with none of this project's (1), `/ehci` refused in the handback's case (1), the handback's line not shown (1), the part going with nothing given back (3); in `rdcu_inst_nt.c`, a host no box names not keeping its driver in (1), only `/noehci` taken for the three (1), a ticked type of the three not keeping the driver in (2), the rule's untick taken as the user's (3), a driver not installed taken out (1); in `rdcu_inst_w95.c`, a type with no controller holding the three unticked (5), a tick of one not held to the other boxes' refusals (1), the three's shared state not used (6), an untick of one not asking for the three (4), a controller not read given nothing (2), an INF going while one of this project's controllers of its types stays (1), this project's controller's row naming another driver (1), a stop not keeping the INFs (1). Twenty-four of twenty-four caught.

## The engine's half

| What | Where | Result |
|---|---|---|
| `test_w95` with the record's two new helpers (`inst_w95_rec_unctl`, `inst_w95_rec_ours_as`), gcc as above | the build host, under WSL, x86 and amd64 | 216 checks, 0 failures each; `test_stk` 735, `test_ntinst` 318, `test_w95pci` 46, `test_cls` 154, 0 failures each |
| `tests/run-host-tests.ps1 -Rebuild`, MSVC 6.0 and WDK 7.1, every suite | a second build host | exit 0: 71 suites, 0 failures (among them `test_stk` 735, `test_ntinst` 318, `test_w95` 216, `test_w95pci` 46 checks) |
| `scripts/build-installer.ps1`, every program | the same | exit 0, the ten programs built |
| `scripts/check-imports.ps1` over those images | the build host | 10 binaries within their lists |
| `scripts/arrival-installer/arrival.py regions --merge` on `rdcu_inst_eng.c`, then `scripts/refresh-arrival-sha.ps1` and `arrival.py check` | the build host | two regions recorded (one joined with the stack detection's region, one new at the run's start); the check: 1506 permitted regions, 0 differences; the guard table 0 differences |

Three more altered copies, of the record's helpers (a file's bytes taken whatever its name: 1 failure; a controller taken out with the count unchanged: 3; the lines after it not moved up: 3), each failing `test_w95`; with the twenty-four above, twenty-seven of twenty-seven caught.

After a code review of this half: on Windows 95 no give-back follows an install of the run that did not end installed (a cancelled or unmatched install is counted as steps, not as failed), and an INF's give-back is marked pending in the record (`PEND`) until its files are taken away, the next run taking it up (`inst_w95_gb_inf_resume`). `test_w95` then held 224 checks, 0 failures, on x86 and amd64 under gcc (the record's `PEND` line written and read back, another INF's name refused, any case; the take-up refused where one of its types is this project's, installed in the run, or not read); four more altered copies (the run's installs not looked at: 1 failure; a controller not read not looked at: 1; the wrong INF's mark read: 1; no mark written: 2) each caught, thirty-one of thirty-one in all. Then on the build host: `scripts/build-installer.ps1`, every program, exit 0, the ten built; `tests/run-host-tests.ps1 -Rebuild`, MSVC 6.0 and WDK 7.1, 71 suites, 0 failures (`test_w95` 224 checks); `scripts/check-imports.ps1`, 10 binaries within their lists.

What no host suite holds: the engine's reads and actions themselves (`rdcu_inst_ntw.c`, `rdcu_inst_w95w.c`, `rdcu_inst_eng.c`'s stop), which call Windows; they were built and their imports checked, not run.

## Not read

No guest. The give-back's readings (one controller given back on an update on each family, the handback on 2000 SP4 and XP SP1, the NT and Windows 95 routes) are listed for the release round only where its minimal smoke set takes them, otherwise named untested, as design record 0061, section 10, step 3 has it.
