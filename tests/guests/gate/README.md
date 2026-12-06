# Guest release gates

The shared engine plans inputs, stages jobs through guestq and re-judges
retained evidence. Use the entry point in [stress](../stress/) or
[upgrade](../upgrade/), or call `python tests/guests/gate/gate.py <suite>
<mode> [options]`. The PowerShell entry points forward the same arguments.

Suite entry points insert `tests/guests/gate` on `sys.path` and pass their
own directory as `HERE`:

```python
from gate import main
sys.exit(main(HERE, sys.argv[1:]))
```

The engine uses schema 1 of `suite.json`. A suite can instead provide
`suite_load.py` with `load_suite(suite_dir)` returning that schema as a
dictionary. A leg can name its own `judge` module by a path relative to the
suite. A leg with `placeholder: true` and a `reason` has an INCOMPLETE
verdict and does not enter the queue.

## Modes

All modes take `--out <dir>`.

| Mode | Options and output |
|---|---|
| `plan` | Takes `--candidate <zip-or-build-folder>`, `--previous <zip>` when a selected leg needs it, and optional `--legs <id,id>` and `--place <id=placement,id=placement>`. Prints the selected legs and writes `plan.json`. |
| `submit` | Takes the plan options plus `--candidate-commit <40-hex-commit>`, `--unsigned-payload <zip-or-folder>` (optional for an unsigned base-download folder candidate), `--site <json>`, `--queue <dir>` and `--round <name>`. Optional flags are `--owner` (default `relgates`), `--priority` (default 5), and `--release-blocking`. Stages the inputs, dry-runs the whole batch through guestq, submits it and keeps `submitted.json`. |
| `collect` | Takes `--queue <dir>`. Reads the receipt and the queue, copies the evidence and writes `verdict.json` and `verdict.txt`. Repeat collection as jobs finish. |
| `judge` | Takes `--evidence <dir>`. Retain the collected `gate-inputs.json` and each leg folder with its `result.json`, raw evidence and wrapper log. For standalone fixtures, supply `--candidate` and any needed `--previous`, or use an output directory with an existing plan. |
| `run` | Takes the submit options and optional `--max-hours` (default 12). Submits, polls at intervals of at most 60 seconds and collects when the jobs finish or the wait expires, then reruns a stalled Windows ME leg once (below). `--no-rerun` turns the rerun off. |

A Windows ME leg whose only failure is the power-off stall of
[issue 0074](../../../docs/issues/0074-me-post-install-power-off-hang.md)
is run once more by `run` mode (roadmap task 11.59, `rigcore/rerun.py`). The
leg qualifies when its guest is Windows ME, its verdict is INCOMPLETE, no check
is False, no flake is recorded, its rig error is exactly "<boot>: Windows did
not shut down cleanly" and every register dump it kept
(`*shutdown-*registers*.txt`) shows the stall: EBX `c2920074`, ring 0, not
halted, EIP in the low system code (`c0000000` to `c00fffff`) and in
`c0013000` to `c0013fff` at one sample at least. The rerun is a second round,
`<round>-r2`, of those legs only: new queue jobs, so a new stage and fresh
overlays, with the evidence under `<out>/rerun`. `verdict.json` then carries,
for each rerun leg, `attempts` (both runs, each with its verdict, reason,
evidence folder and whether it was a stall) and `first_evidence`, and a
`reruns` map; the suite verdict is worked out again from the final leg
verdicts. A second stall fails the leg. A rerun that cannot be submitted
leaves the first verdict and says why in the leg's reason.

Use a fresh round name and output directory for each submission. The
output directory holds the submission lock. Before staging any leg,
the gate creates `<round>.lock` under the local `stage_root`, including
for rounds with only remote placements. The marker records the output path and is kept.
An existing marker refuses the round. Use a new name after a refusal.
Round and owner names start with a letter or digit and use up to 40 ASCII
letters, digits, underscores or hyphens. Guestq's batch interface records IDs as
`<round>.<owner>.<leg>`. Without
`--release-blocking`, guestq may defer jobs until its operator releases them.
A partial selection leaves the omitted required legs INCOMPLETE.
Stress includes the required Windows 98 SE load with Safely Remove
(`98se-load-clean`) by default. The forced-removal leg (`98se-load`)
requires explicit selection and its verdict does not affect the suite.
A diagnostic-only run leaves the suite INCOMPLETE.

Upgrade defaults to the required xHCI98 bridge legs. Its optional native
legs require `--previous` when selected.
A standalone judge with no saved metadata uses the default selection
when `--previous` is omitted. Supply both archives to judge native
standalone evidence.

Use `--place xp-xhci=box2,xp-ehci=box2` to move individual selected legs.
Each selected runnable leg can appear once in the override list.
TCG-only guests prefer `remote-tcg` (box3). Use `--place 98se-xhci=box2`
to run that leg on box2 under TCG. If the site omits `remote-tcg` and
supplies `box2`, legs for TCG-only guests assigned to `remote-tcg` fall
back to box2. An explicit override takes precedence. Use `plan --site`
to preview site-dependent placement. Local placement runs TCG-only
guests under TCG (gated by local CPU load). On box2 the supported XP x86, Vista x86, 7, 8.x and 10 profiles
use WHPX. The guest lists are in [placement.json](../placement.json).

For a ZIP the candidate hash covers its bytes. For a build folder it covers
UTF-8 lines sorted by relative path, each made of the slash-separated path,
NUL, the file's lowercase SHA-256 and LF. Staging packs a build folder into
a ZIP and verifies the archive's member listing against that folder hash.
In the staged `inputs.json`, `candidate.sha256` identifies the original
input and `candidate.zip_sha256` identifies the staged ZIP bytes. Wrappers
verify the staged bytes against `candidate_sha256` and `previous_sha256`
at the top level. The judge checks the staged ZIP hash against evidence.
The `previous` record is null when omitted.

Submit and run require `--candidate-commit <40-hex-commit>` and an unsigned
base-download ZIP or folder via `--unsigned-payload <zip-or-folder>`.
If the candidate is itself an unsigned base-download out folder, omit
`--unsigned-payload` to compute the payload hash from that folder. The
payload hash covers lines in ordinal path order with the file's lowercase
SHA-256, two spaces, its slash-separated relative path and CRLF. The root
`SHA256.TXT` inventory itself is excluded.

## Site settings

Copy [site.example.json](site.example.json) outside the repository and
fill the placeholders for the legs you run. Omit unused settings. The
placements are `local` for local WHPX (TCG for TCG-only guests), `remote-tcg` for remote TCG,
and `box2` for remote WHPX or TCG, depending on the guest. Under
`machines`, set
`queue_machine` to the guestq machine name and supply `stage_root`,
`python`, `qemu` (directory), and `bases` (directory) for each placement
used by the suite. Every submission also needs `machines.local.stage_root` for its
round marker. Add `run_root` and suite-specific tool or media paths as
needed. Omit the optional `accel` field for a placement that serves
both WHPX and TCG guests. If supplied, it must match the accelerator
resolved for every leg using that placement.
Use `--stage-tool TOOL=PATH` on submit or run to stage a local tool on
each selected machine and override that tool's path from the site.
Values under `tools` are paths available on that machine. An optional
`stage_tools` map names local files or folders to copy into the stage,
with each copied path put under the same key in the staged `tools` map.
The queue must allow the selected owner's wrapper path under `stage_root`.

For both remote placements, give `stage_command` and `fetch_command` as command lines
or arrays of arguments. In each command, `{src}` and `{dst}` are replaced
with the source and destination respectively. Stage transfers a local
directory to the remote stage and verifies its files. Fetch brings back
the remote run directory and a separate call brings back its sibling log.
The commands report failure via a nonzero exit.

Each stage holds the suite under `suite/`, its declared shared paths under
`guests/`, the package ZIPs and inventory under `inputs/`, and a
`site.json` with the placement and the machine's settings. The wrappers write per-job
evidence under `runs/`. Each remote placement has its own local stage
copy at `<out>/stage-<placement>/<round>`.

## Verdicts and exit codes

Schema 1 of `verdict.json` names the suite, round and input paths with
their hashes. Each row in `legs` reports the system, controller, required
flag, verdict, checks, flakes, reason, evidence path and available queue
state and exit code. `counts` tallies all legs by verdict. `counts.flakes`
is the number of legs judged FLAKE-PASS.

| Exit | Meaning |
|---|---|
| 0 | Plan or submit succeeded, or all required legs passed. |
| 1 | A required leg failed a product check. |
| 2 | Evidence for a required leg is incomplete. |
| 3 | Invalid arguments or input, unreachable queue, or submission or staging failure. |

FLAKE-PASS means a known allowed flake occurred and all required checks
passed. Optional legs appear in the report and counts. Required legs decide
the suite. See the [release checklist](../../../docs/build-and-test.md#the-release-gates).

Run the engine self-tests with `python -B -I tests/guests/gate/test_gate.py`.
