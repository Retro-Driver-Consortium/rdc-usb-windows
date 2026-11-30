# 0018 - One staging of rdc-usb-core's files, and the Windows-meaning files from its candidate

**Status: Agreed under the maintainers' decision in roadmap question 2029 for steps 0 and 1.** The merge at `1fe6fbf3` records independent agreement on roadmap questions 390 to 392. Question 720 records the later candidate move. Questions 390 to 392 took their recommended options under the standing instruction (maintainers: "If agent raises a question or you need to make a decision, you may take the recommended option and consult [an independent review] with it."). The words in brackets stand in for a name in the instruction as given.

**Roadmap tasks:** this repository's half of rdc-usb-core's tasks 4.1 and 4.2, steps 0 and 1 of rdc-usb-core's design record 0048 (the xHCI candidate placed and moved into `src/xhci`; its section 4).

**Source read:** rdc-usb-core's record 0048 at that repository's `dev`, commit `8ce8962`; this repository at its `dev`; xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`.

## 1. What this record settles

rdc-usb-core moves the xHCI files of its candidate (`candidate/xhci98`) into `src/xhci` in eight steps, each a pure move, and sends the Windows-meaning files it still holds, `xhci_msi` and `xhci_hlpr` with the suite `test_msi`, here (its record 0048, sections 3 and 4; its question 6: the Windows-meaning files "Stay in rdc-usb-windows"). Its step 0 asks of this repository one staging of the core's files that every build taking them uses, so that a file's move from the candidate to `src/xhci` changes no build here; its step 1 asks this repository to take the five files by its own arrival from xHCI98 at the same commit. This record says how, and what each step's checks are.

## 2. Where the core's files were read from before

Three builds read the core's files, each its own way:

- `scripts/build-wdm.ps1` (the bus driver and the x86 helper): every top-level `.c` and `.h` of `-CoreDir`, the candidate folder, and `rdcuhost.h` and `rdcutypes.h` two folders up, staged flat beside `src/wdm`'s files.
- `scripts/build-programs.psm1`, `New-ProgramStage` (the installer's, the Tree's and the host suites' stage: `scripts/build-installer.ps1`, `scripts/build-tree.ps1`, `tests/run-host-tests.ps1`): the same top-level files of the candidate folder and `rdcutypes.h`, flat into the stage's `include`, and the candidate's `cm` as `include\cm`.
- `scripts/build-ehci.ps1` (the EHCI driver): `-CoreDir` the core's root; `src/include`, `src/common`, `src/ehci`, and four files named by their candidate paths (`xhci_func.c`, `xhci_func.h`, `xhci_hub.h`, `xhci_compat.h`).

Once rdc-usb-core's step 3 makes `xhci_compat.h` include `src/xhci/xhci_types.h`, and its step 4 takes `xhci_psw.c` and `xhci_pirq.c` (which the installer and the Tree compile) out of the candidate, the first two would miss files, and the third's paths would name files that are gone.

## 3. One staging (rdc-usb-core record 0048, step 0)

`scripts/common.psm1` gains `Get-CoreStageFiles`: from the core's checkout, its root, the C files and headers of `src/xhci`, then of `candidate/xhci98` (its top level), then of `src/include`, in that order and flat; a name found in two of those folders stops the build, since the core keeps one copy of each file; a missing folder stops it too; the file this repository's `src/include` replaces (`rdcu_streams.h`, `Get-SupersededCoreFiles`) is left out as before. With `-Names` it gives only the files named, each of which must be found. `Get-CoreStageFolders` names the three folders, and the pin check of each build that stages them diffs those folders.

- `build-wdm.ps1` stages `Get-CoreStageFiles` in place of the candidate's top level with `rdcuhost.h` and `rdcutypes.h`: the same files, and `src/include`'s three others (`rdcustream.h`, `usbnt.h`, `usbos.h`) beside them, which no unit of `sources` names or includes. Its pin check diffs `src/xhci`, `candidate/xhci98` and `src/include` (before: the candidate folder and the two headers).
- `New-ProgramStage` stages `Get-CoreStageFiles` into `include`, a name already there from this repository's `src/include` a stop as before; `cm` is staged from `candidate\xhci98\cm` as `include\cm`, as now. `tests/run-host-tests.ps1`'s `coreinc` reads the core's `src/include` from the root.
- `build-ehci.ps1` finds its four files by name through `Get-CoreStageFiles -Names`, wherever the core holds them; its pin check diffs its three folders and the paths the staging found.
- `-CoreDir` is the core's checkout, its root, in `build-wdm.ps1`, `build-installer.ps1`, `build-tree.ps1` and `tests/run-host-tests.ps1` as it already is in `build-ehci.ps1`, `build-nt.ps1` and `build-vxd.ps1`. Not given, it is found by `Resolve-CoreRoot` (Q1): the environment variable `RDCU_CORE_ROOT`, else the checkout of `RDCU_CORE_DIR`, two folders up, since `RDCU_CORE_DIR` names the core's candidate folder for `scripts/build.ps1` and `scripts/check-settings.ps1`, else `..\rdc-usb-core` beside the tree. A candidate folder given where the root is wanted is named as such in the error. `scripts/build.ps1` keeps its own `-CoreDir`, the candidate folder its settings check reads, and passes its checkout's root to the builds that stage the core's files.

Nothing a compiler reads changes: at step 0 `src/xhci` holds only its `README.md`, so the files staged are the files staged before. The images' code and data are the same (section 5).

## 4. The Windows-meaning files (rdc-usb-core record 0048, step 1)

`xhci_msi.c`, `xhci_msi.h`, `xhci_hlpr.c`, `xhci_hlpr.h` and the suite `test_msi.c` leave rdc-usb-core's candidate in its step 1 and arrive here from xHCI98 at commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`, as the other Windows-meaning files did by design record 0001 (section 7.1: the operating system's own message-signalled interrupts on Vista and later, and the x86 helper's channel, carried).

- **Where, and their names** (Q2): `src/wdm/xhci_msi.c`, `xhci_msi.h`, `xhci_hlpr.c`, `xhci_hlpr.h`, under the names they have in the core and in xHCI98, rows of `scripts/arrival-wdm/wdm-xhci98.json` and `src/wdm/ARRIVAL.tsv`. Their text is the core's at its step-1 parent, comments included: the same text at the same commit, whose comments the core's arrival already rewrote where they cited xHCI98's own work. The bus driver's `sources` and the helper's `sources` name them as before, and `build-wdm.ps1` stages them from `src/wdm` (the helper's two from there too) where it took them from the core. Their includes of the core's headers (`xhci_poll.h`, `xhci_compat.h`) are found in the same flat stage.
- **The suite** (Q3): `tests/host/test_msi.c`, a row of `scripts/arrival-installer/installer-tree-xhci98.json`'s `tests/host` folder and `tests/host/ARRIVAL.tsv`, with two path rules beside those of `xhci_silent.h` and `xhci_msg4.h`: xHCI98's `../src/xhci_msi.h` and `../src/xhci_hlpr.h` are `../wdm/xhci_msi.h` and `../wdm/xhci_hlpr.h` here; `../src/xhci_poll.h` is the core's, `../include/` by the plan's rule. `New-ProgramStage` stages the four files into the stage's `wdm` folder beside `rdcu_msg4.c`, and `tests/run-host-tests.ps1` builds `test_msi` as xHCI98's runner and the core's did: `cl /W3 /WX /Za /DXHCI_HOST_TEST`, with `test_msi.c`, `xhci_msi.c` and `xhci_hlpr.c`, and the stage's `include` on the include path for the core's headers.
- `docs/legal-provenance.md` gains the rows; the reasons of `scripts/arrival-wdm/permitted-differences.json` that name the helper's file as the core's are reworded.

## 5. How each step is tested

At each step, with rdc-usb-core's worktree of the same step, its commit pinned in `src/wdm/core.commit`:

- `scripts/arrival-wdm/arrival.py check --core <core>` at the pin, and its `--self-test`; at step 1, `scripts/arrival-installer/arrival.py check` for the suite.
- The four images of `src/wdm` (x86 and amd64, release and qemu) with the x86 helper, the EHCI driver (both flavours, against a core checkout at the commit `src/wdm/ehci/core.commit` pins, which neither step moves), the installer's programs and the Tree's, each built over the new staging, and **each image's sections compared byte for byte with the build before the step**, the debug directory's time stamps and the CodeView record (which name the link, not the code) masked. Identical sections are the step's pass; a difference stops it and is read, as rdc-usb-core's record 0048, section 9 says.
- `tests/run-host-tests.ps1`, `tests/test-checks.ps1`, `scripts/check-settings.ps1` and `scripts/check-text.ps1`.

No guest reading: neither step changes a line any compiler reads into an image (rdc-usb-core record 0048, section 9's table, steps 0 and 1).

## 6. Questions

**Q1 (roadmap question 390): where a build finds the core's checkout when `-CoreDir` is not given.**
- (a) `RDCU_CORE_ROOT`, else the checkout of `RDCU_CORE_DIR` two folders up, else `..\rdc-usb-core`; `RDCU_CORE_DIR` keeps naming the candidate folder for `scripts/build.ps1` and the settings check (recommended: no variable changes its meaning; one variable still serves a worktree's whole build).
- (b) `RDCU_CORE_DIR` names the root from now on, for every script.
- (c) No environment variable for the staging builds; `-CoreDir` or the sibling checkout only.

**Q2 (roadmap question 391): where the four files go and what they are called.**
- (a) `src/wdm`, under their present names, their text the core's (recommended: the bus driver's and the helper's `sources` and every `#include` stay as they are, so step 1 is a pure move and the images' sections stay the same; the names are source file names, not output names, which carry the prefix `rdcu`).
- (b) `src/wdm` as `rdcu_msi.c` and the rest, renamed as design record 0001 renamed the other Windows-meaning files, the includes and `sources` lines edited with them.
- (c) A folder of their own, `src/wdm/msi`.

**Q3 (roadmap question 392): where `test_msi` goes and how it is run.**
- (a) `tests/host`, by the installer and Tree plan that holds the other suites from xHCI98's `test/`, its files staged into the stage's `wdm` and run by `tests/run-host-tests.ps1` (recommended: one runner of this repository's host suites; the path rules follow the pattern of `test_msg4`).
- (b) A runner of its own beside the files in `src/wdm`.
