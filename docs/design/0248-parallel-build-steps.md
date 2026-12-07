# 0248 - The build runs independent steps at the same time

**State.** Proposed. Requested by the maintainers: a whole build runs about
thirty steps one after another although most of them touch nothing the others
touch. The change is `build.ps1 -Jobs N` and its scheduler `scripts/stepsched.ps1`;
`-Jobs 1` is the build as it was, in the same process, with no scheduler.

## 1. What was read

Every step's script, for what it writes (output folders, stages, temporary
files), what it reads of another step's output, and what it does to shared
state. The full table is in the build guide ("Steps on several processes");
the findings that decide the design are these.

| What | Finding | Consequence |
|---|---|---|
| Output folders | Each folder's build writes under a root of its own (`out\vxd`, `out\wdm`, `out\ehci`, `out\usbd`, `out\installer`, `out\tree`, `out\ntwdm`, `out\class`, `obj\bootconv`) and stages beneath it. The release cut already runs these builds side by side. | the builds are parallel |
| `TMP`, `TEMP`, `TMPDIR` | One folder today; the MSVC 6.0 linker keeps fixed-name files there. | each step has its own, in its environment from its first instruction |
| Working folder | Open Watcom's `wcl386` writes `__wcl__.lnk` in its working folder, and the text check lists untracked files. | each step starts in a folder of its own; relative inputs of the caller are made whole first |
| Kits' `setenv.bat` | The Windows 2000 DDK's rewrites the kit's `dirs` files on every run; WDK 7.1's runs `Makedirs.exe` the first time, when its root has no `dirs` file. The WDM build (x86 reaches both kits through the helper and the NDIS 6 driver), the EHCI build and the class builds run them; `build-ntwdm.ps1` sets its environment itself and runs neither. | the steps that run one name one lock for it (`w2kddk`, `wdk71`), take every lock they need together, and never overlap; the release targets hold one lock for each kit they run, in one order, by canonical folder |
| Pinned checkouts | `Get-PinnedCheckout` makes a clone beside a `.<pid>` name and moves it into place; two steps naming one pin at once race on the move. | the barrier step makes the pins and publishes the resolved folders in a file; a later step reads it and never makes a clone, and a pin that cannot be made fails the barrier, so no builder starts |
| Source checks and the core's host tests | They read only. A builder that starts before they have passed may change `out\` for nothing. | a serial barrier after them, before every builder (the checks' self-tests run on beside the builders) |
| Packages | They read every builder's output; the import, names, path and key checks read theirs. | the packages are serial; those checks follow them |

## 2. The change

A step is serial (S: it starts when every step before it has ended) or
parallel (P: it starts when the last serial step before it has ended). The plan
in `build.ps1` gives each step its kind; a folder the plan does not know, and a
folder that holds no source, are serial. A step that names a lock waits while
another step with that lock runs.

Each parallel step is `build.ps1 -RunStep n`, a process created suspended and
put in a job object the scheduler owns, then let run; the job ends every
process in it when its last handle closes, and on a failure, on Ctrl+C and on
any other way out it is ended and waited for before the scratch folder is
removed. Standard output and error go to one file and standard input is NUL. The
build's own process writes each file whole, in the order of the steps, when the
step and every step before it have ended, and ends on the first failing step of
the order with that step's exit code; a step is not started after a failure
before it.

`-Jobs 1` runs the plan in this process, step after step, with no barrier step
and no scheduler. The log and the exit code are those of the build before this
change, except that a folder's content is read when the plan is made and an error
in reading it is raised at the folder's own step. `-Jobs 0` or no `-Jobs` is half
the processors, at least 1, at most 8. The altered copies of a host suite keep
their own workers (`-AlterJobs`, default half the processors, at most 8). The
release cut runs the build's source checks with `-Jobs 1`.

## 3. Verification

`tests/test-stepsched.ps1` (a case of the checks' self-tests; the cases that
overlap steps need six workers and are left out below that): the scheduler on
stand-in steps (the log for one process and for four, the first failing step,
the steps ended at a failure, a failed barrier, serial waits, the cap, the order
of starting, locks, the environment and working folder of a step, a UTF-8 log, an
uncaught error, a descendant left running, a stop with the calling shell alive, the
processes ended with the build's); the build's plan, including an unknown folder;
the default of `-AlterJobs`. `tests/test-checks.ps1` runs the real `build.ps1` on
scratch trees with `-Jobs 1` and `-Jobs` of its `-Workers` allowance and holds the
two logs and exit codes equal, for a passing build, a failing core test and a failing
source check. `tests/test-release-cut.py` holds the worker budget (peak weight at
budgets 1, 2, 5, 16 and 64, a report that fails) and the kit locks (the matrix of
targets and kits, first use of a kit, targets that name no kit).

## 4. Logs, teardown and the release cut

A step's process renders what it writes to a log file as UTF-8 with one line feed
to a line: a line that ends in a carriage return and a line feed is written without
the carriage return, as a program's lines reach PowerShell in a build one step after
another. An error the step does not catch is written
beside the log and ends the build with exit code 1 and no failure line. Each step
has a job object of its own: the step has ended when its program has and nothing it
started is left; what is left ten seconds after is ended, and a step whose tree
cannot be ended has failed. On any way out every step's job is ended and waited
for, and the build's temporary folder stays when a program could not be ended.

The release cut gives its workers one budget (`worker_budget` in
`scripts/release-cut.py`): the build's pool, the host suites' pool (passed to the
runner), the check shards (each run with `-Workers 1`), a phase for the scheduler
fixtures and the other jobs each have a weight, and the jobs that run together never
weigh more than the budget; a job heavier than the budget runs alone.

## 5. Limits

The log is written in the console's code page by the build's own process and read
back as UTF-8 only for what a step process wrote through its log; the build
runs a step's programs with the error preference of the worker (`Continue`) so that
a program's standard error is output, not a failure. A pin that cannot be made is
reported by the barrier, not by the step that would have used it. The audio builder of
the pinned function-drivers checkout makes a `subst` drive mapping for its own compile. The
scheduler, which outlives the step's process, records the mappings there are when such a step
starts; when every program of the step has ended (including a step ended because an earlier
step failed, or by Ctrl+C) it removes the mappings that were not there before and are aimed
under the step's own scratch folder, writes the letter and target, and checks them gone. A
mapping that was there before, or aimed elsewhere, is not removed.

**Agreement.** This record is Proposed. It needs the maintainers' agreement before it
is relied on.
