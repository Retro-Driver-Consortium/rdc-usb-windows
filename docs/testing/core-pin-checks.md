# rdc-usb-core's pins: the check of the core's checkout, self-tested

Roadmap task 0.6, "rdc-usb-core embedded, and its host tests run by the build", in the form the maintainers decided for now (maintainers: "Long term as git submodule, but for now [we] have sibling checkout until it's pushed to the remote."): a sibling checkout of rdc-usb-core, the build recording the commit of it each folder expects and checking the checkout against that commit. What was run and read here is on the build host only; no guest can show it (host-only; not visible in a guest).

## What the build records and checks

- **The commit each folder expects.** `src/wdm/core.commit`, `src/wdm/ehci/core.commit`, `src/nt/core.commit` and `src/vxd/core.commit` each name one commit of rdc-usb-core, the one that folder's build expects. For `src/wdm` what that commit holds is checked in the folders it stages from (`scripts/common.psm1`, `Get-CoreStageFolders`): `src/xhci`, `candidate/xhci98`, the unadapted candidate of xHCI98's core, while a core has it (it is gone since rdc-usb-core's design record 0051, step 5, its files moved to `src/xhci`), and `src/include`, with the kept transfers' helper in `src/common` and the core's `src/usb4`.
- **The folder's own check.** Each of `scripts/build-wdm.ps1`, `build-ehci.ps1`, `build-nt.ps1` and `build-vxd.ps1` reads its pin file and the checkout's head before any toolchain is called. A checkout at the pin is taken. A checkout at another commit is taken only where the files it builds from are those of the pinned commit (`git diff --quiet <pin> HEAD -- <the paths>`), and the build says so; otherwise the build stops. A change in the checkout's working tree under those paths is warned of and built as it is. A pin file that does not hold one 40-digit commit stops the build.
- **The whole build's checkouts.** `scripts/build.ps1` hands each folder's build the core at that folder's own pin (`scripts/common.psm1`, `Get-PinnedCheckout`; roadmap question 709): the checkout itself where its head is that commit, else a clone of it at that commit under `obj\pins`, made once and held clean.
- **The core's host tests.** `scripts/build.ps1` runs rdc-usb-core's `scripts\test-usb.ps1` on the checkout it is routed to, before any folder is built; a failure stops the build. This was already self-tested (`tests/test-checks.ps1`, the three cases under "rdc-usb-core's host tests are a step of the build"). It tests the routed checkout at its own head, not each pin's commit (`whole-build-at-pins.md`, "Not read").

## What changed

- `tests/test-checks.ps1`: a section "the core's pin (task 0.6)", 19 cases, beside the three cases of the core's host tests. Before it, no case read a folder's pin check or `Get-PinnedCheckout`.
- `scripts/build-wdm.ps1`, `build-ehci.ps1`, `build-nt.ps1` and `build-vxd.ps1`: a pin that names a commit the checkout does not hold now stops the build with that said ("rdc-usb-core at <checkout> holds no commit <pin>, which <pin file> names"), where before Windows PowerShell 5.1 stopped on `git diff`'s native stderr error ("fatal: bad object ...", a `NativeCommandError`) before the script could report that the files differ. `build-wdm.ps1`'s three lines that report the comparison now name the kept transfers' helper, `src/common/rdcukept.c` and `rdcukept.h`, beside the folders, since the comparison has covered them (it said only `src/xhci, candidate/xhci98, src/include`).

## The cases

A core repository of the fixture's own, its files in the folders the builds stage from, at five commits: A, the pin; B, A with its `README.md` changed (outside every folder a build reads); and, each made on B, C with `src/xhci` changed, D with `src/common` changed, E with `src/usb4` changed. Each folder script runs on a scratch tree that holds what the script reads before its kits, with no kit or with stand-in kit files it only looks for, so a core it accepts takes it to the next stop after the check (named below) and a core it refuses stops it before.

| Script | Core at | Expected and read |
|---|---|---|
| `build-wdm.ps1` | A (the pin) | taken, no comparison line, on to the kit ("x86: no kit at ...") |
| `build-wdm.ps1` | B | "rdc-usb-core is at B; its files under src/xhci, candidate/xhci98, src/include, src/common/rdcukept.c, src/common/rdcukept.h are those of A", on to the kit |
| `build-wdm.ps1` | C | stops: those files "differ from those of A", before the kit |
| `build-wdm.ps1` | D | stops the same way (the kept transfers' helper) |
| `build-wdm.ps1` | E | stops: "whose files under src/usb4 differ from those of A" (the check of the core's `src/usb4`, later in the script, still before any kit) |
| `build-wdm.ps1` | A, a file of `src/xhci` changed in the working tree | warned: "WARNING: rdc-usb-core has 1 changed file(s) under ...", on to the kit |
| `build-wdm.ps1` | pin file naming two commits | stops: "src\wdm\core.commit holds no single 40-digit commit" |
| `build-wdm.ps1` | pin naming a commit the core does not hold | stops: "holds no commit ..., which src\wdm\core.commit names" |
| `build-ehci.ps1` | C (no file it builds from changed) | taken, its comparison line, then its next stop, "has no src/ehci" (the fixture's core has none) |
| `build-ehci.ps1` | D | stops: "differ from those of A" |
| `build-ehci.ps1` | pin naming a commit the core does not hold | stops: "holds no commit ..., which src\wdm\ehci\core.commit names" |
| `build-nt.ps1` | C (`src/xhci` is no folder it builds from) | taken, its comparison line, then its next stop, the fixture's class pin ("src\nt\class.commit holds no single 40-digit commit") |
| `build-nt.ps1` | D | stops before its class pin: "differ from those of A" |
| `build-nt.ps1` | pin naming a commit the core does not hold | stops: "holds no commit ..., which src\nt\core.commit names" |
| `build.ps1` | B; both pins B | each of src/vxd's and src/nt's builds (stand-ins that print what they were given) given the checkout itself; no `obj\pins` |
| `build.ps1` | B; src/vxd pinned at A, src/nt at C | each given a clone at its own pin, `obj\pins\pin-core-<A>` and `obj\pins\pin-core-<C>`, the line "... is at B; built from its commit A, which ...\src\vxd\core.commit names, in ..." printed; BUILD PASSED; the checkout still at B after it (a case of its own) |
| `build.ps1` | the same, a file of the A clone changed | stops: "... is not a clean checkout of A: remove it. The build stops here.", before src/vxd's build |
| `build.ps1` | src/vxd pinned at a commit the core does not hold | stops before any folder; the settings check is the first step to read the pin ("src/vxd/core.commit: the check reads rdc-usb-core's headers ... holds no commit ...") |

Not covered by a case: `build-vxd.ps1`'s own check (its kit and Python checks come first, and a fixture would need stand-ins for Open Watcom 2, NASM, the Windows 98 DDK and Python on the path; the check is the same as `build-nt.ps1`'s, with `src\vxd\core.commit`), and `Get-PinnedCheckout`'s own refusal of a pin the checkout does not hold, which the settings check meets first in the whole build.

## The runs

This repository's branch `wt/next13`, from `dev` `c3481506`, the section run on its own on the build host, Windows PowerShell 5.1 (a copy of the script's preamble, this section and its result section, the copy made in a scratch folder):

| Run | Result |
|---|---|
| The section, with the changed scripts | 20 cases (the 19 and the script's own check of `-WorkDir`), all passed |
| The section with the four build scripts as `dev` has them | 7 of 20 failed: the seven that read the new or changed lines (B, C, D and the working-tree warning of `build-wdm.ps1`; the three pins naming a commit the core does not hold) |
| The section with two faults planted: `Get-PinnedCheckout` returning the checkout whatever its head, and `build-wdm.ps1` comparing the pin with itself | 4 of 20 failed: `build-wdm.ps1` at C and at D; the two clones; the clone no longer clean |
| The section with `build-ehci.ps1`'s stop after a differing core taken out (its `exit 1`), the script going on | 1 of 20 failed: `build-ehci.ps1` at D, whose output then also held the accepted line |

The whole `tests/test-checks.ps1`, with the section in it, ran as the first step of the whole build below.

## The whole build

`scripts\build.ps1 -CoreDir <core>` run once on the second machine, on clones of this branch at `982b5f38`, of rdc-usb-core's `dev` at `2794b8d` and of rdc-usb-class-drivers' `dev` at `bfe659d`, with the kits that machine holds: exit 0, BUILD PASSED, 1,085 s. Its first step, `tests\test-checks.ps1`, ended "All 301 cases passed", where the last whole build of `dev` before this branch, batch 3's, ended "All 282 cases passed" (the 19 here are the difference). The core's checkout was at none of the four pins, so each folder was built from a clone under `obj\pins`, as the build's lines say: `src/vxd` and `src/nt` at `c14f4fa`, `src/wdm` at `6e960ad`, `src/wdm/ehci` at `46435a5`; the class drivers likewise at `427c03e` (`src/nt`) and `334f105` (`src/wdm`). rdc-usb-core's host tests ran as a step of it on the checkout at `2794b8d`. The log is kept with the branch's working notes, not tracked.
