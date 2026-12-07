# The core pin moved to the commit that holds RDCUQUAL's field guide, and the package check of its two files

Roadmap task 13.6, on branch `wt/qual136`, from windows `dev` `eeb24ec6`. Host-only; not visible in a guest.

## What changed

- `src/wdm/core.commit` names rdc-usb-core `f1e310481432ddd5bb1ea8ce5678ae526746bbec`, in place of `687bc2f29cb8c0e73b5db684651f3af344d59ab3`. It is the first commit of the core's dev that holds `rdcuqual/hardware-testing.md` (the merge of the core's batch 12, which brought in the commit that adds the guide); the core's `scripts/build-rdcuqual.ps1` is there too. The other pins (`src/nt`, `src/vxd`, `src/wdm/ehci`) are not moved.
- Between the two pins the core's `src/xhci`, `candidate/xhci98`, `src/usb4` and `src/common/rdcukept.*` are the same (`git diff --stat` over them is empty); `src/include` differs in five files (`README.md`, `rdcucore.h`, `rdcuhost.h`, `usbhsvc.h`, `usbnt.h`): documentation and comments, contract-only fields and declarations, and new seam macros `HsSleepB`, `HsPollAfter` and `HsGetConfig`. No file under `src` of this repository uses those macros or names `RDCU_ON_CONTRACT` (searched). The images were not built here (the whole build does that).
- `scripts/make-packages.ps1`: when the commit `src\wdm\core.commit` names holds the field guide, `tools\rdcuqual\RDCUQUAL.EXE` and `RDCUQUAL.TXT` must be in the package and not empty, else the packaging stops. The guide is looked up in the pinned commit with `git ls-tree`: an empty answer lets the folder be left out, a failed one (a commit the core does not hold, a core checkout that is not there) stops the packaging. Before, a core checkout whose working tree lacked the guide printed "is not made" and passed.
- `scripts/make-packages.ps1` also ships `tools\rdcuqual\QUALREP.BAT`, the field-report batch file the guide tells a user to run (maintainers). It is read from the pinned commit (`git ls-tree`, then `git show`), not from the core's working tree, and written with DOS CRLF line ends (the core's commit holds it with LF). A pinned commit that holds the guide but lacks `rdcuqual/QUALREP.BAT`, or holds it empty, stops the packaging, and so does a package without it. The core's `1PROBE.BAT` to `5XDEV.BAT` are not shipped. Host-only: the check cases of `tests/test-checks.ps1` (the file present with CRLF, a pin without it, an empty one).
- `tests/test-checks.ps1`: four cases: "a core whose working tree lacks the guide its pinned commit holds stops the packaging", "a pin whose commit the core cannot read does not let the package go without RDCUQUAL", "a core checkout that is not there, with a valid pin, does not let the package go without RDCUQUAL" and "an RDCUQUAL program of no bytes stops the packaging". The first clean case, "RDCUQUAL and its field guide go to tools\rdcuqual once the core carries the guide", already reads both files present.
- `docs/roadmap.md`, task 13.6's line.

## What was run

| Run | Result |
|---|---|
| `scripts/arrival-wdm/arrival.py check`, `--core` a checkout of `f1e3104` | 162 files, 0 differences |
| the same with `--plan net-xhci98.json` | 21 files, 0 differences |
| `scripts/arrival-nt/arrival.py check`, with `ehci-usbnt.json` too | 16 files, and 1 file, 0 differences |
| `scripts/arrival-installer/arrival.py check` | 115 files, 0 differences; guard table 0 differences |
| `scripts/refresh-arrival-sha.ps1` | 315 rows read, 0 refreshed: no hash-bearing file of this repository changed |
| `scripts/check-arrival-sha.ps1` | 16 manifests, 315 rows, each SHA-256 its file's |
| the package cases of `tests/test-checks.ps1` (its packaging section alone, 49 cases, in a copy of the script holding its preamble, that section and its result; the whole script was not run to its end) | all 49 passed, the four new cases among them |
| `tests/run-host-tests.ps1`, `-CoreDir` a checkout of `f1e3104`, MSVC 6.0 (WDK 7.1 for the amd64 suites) | 68 suites, each "0 failures" |

The field guide in a checkout of `f1e3104` is 41,261 bytes, SHA-256 `1a5c29b4df67f1711413e4f7f539a79fefca55278168421d930a73b3063174c7`; the package's `RDCUQUAL.TXT` is that file copied and compared. `RDCUQUAL.EXE` is built by the whole build and its hash is not recorded here.

Not run here: the whole build, with its comparison of the images and the packaging line of both files (the batch's).
