# The connection manager's move in rdc-usb-core, read here step by step

rdc-usb-core's design record 0051 moves tiers A and P of the connection manager out of its `candidate/xhci98/cm` and `net` into its `src/usb4` in steps, each a commit pair: the core's commit, then this repository's pinning it in `src/wdm/core.commit`. A step that changes no code the images build is checked here by the images' sections compared under masks with the build before the step (record 0051, section 8); the core's own checks are its `docs/testing/cm-move-steps.md`.

**How the sections are compared.** `scripts/compare-sections.py`, record 0051, section 8's method: both builds made by `scripts/build-wdm.ps1` in the same worktree, so the stage folders and the PDBs' paths are the same strings; each image's sections by name and order, their raw bytes, after masking each debug directory entry's `TimeDateStamp` and, where the CodeView record lies in a section, its signature and age, the masks located from the image itself, checked to be the same list in both builds and each inside its structure; the CodeView records, in a section or not, must differ in nothing but signature and age. On amd64, and in the x86 helper `rdcuhlpr.sys` (built with WDK 7.1's `WXP` environment), the debug directory and its `RSDS` record lie in `.rdata`: two masks, the time stamp and the record's signature and age. In the x86 images of `rdcuxhci.sys` and `rdcucm.sys`, built with the Windows 2000 DDK, the directory lies in `.text`, where xHCI98's `sources` merges `.rdata`, and its three entries' data (the misc, FPO and `NB10` records) after the last section, so only the three time stamps are masked there and the `NB10` records are compared apart. The header's time stamp and checksum are not section data and are not compared. `rdcucm.sys` carries no build stamp. The images: `rdcucm.sys` and `rdcuxhci.sys` for x86 and amd64, release and qemu, and the x86 helper `rdcuhlpr.sys`, release and qemu: 10 images.

Kits: the Windows 2000 DDK with MSVC 6.0 (x86), WDK 7.1 (amd64 and the helper's `WXP` environment), each from a folder whose path names no part of xHCI98's (a kit under a folder named after xHCI98 puts that name into the qemu images' assertion paths, which the names check refuses).

**How this repository's checks are run at a step.** `scripts/build.ps1` with `-CoreDir` the branch's core runs the self-tests of the checks, the text check and the settings check, then stops at `src/vxd`, whose own pin (`src/vxd/core.commit`, and `src/nt/core.commit`, rdc-usb-core `c14f4fa`) the core's `dev` has already left behind in `src/include` and `src/common`, as it does for this repository's `dev`; one `-CoreDir` serves every folder. So the folders' builds are then run one by one, each against the core its own pin names: `build-vxd.ps1` and `build-nt.ps1` at `c14f4fa`, `build-ehci.ps1` at `b999a79` (`src/wdm/ehci/core.commit`), `build-ntwdm.ps1`, and `build-wdm.ps1`, `build-installer.ps1` and `build-tree.ps1` at the step's core commit; then the import check for each flavour and the names check, as `build.ps1` runs them. None of the folders record 0051 does not touch reads a file the step changes.

## The control

The build before the first step: this repository's `dev` at `e1b6b61` with `src/wdm/core.commit` set, in the working tree only, to rdc-usb-core's `dev` at `e9f0adc` (`dev`'s own pin, `416d577`, differs from it in `src/include/usbnt.h`, which no image here includes), built twice in this worktree.

| Comparison | Read |
|---|---|
| The two builds of the one commit | 10 images, 0 differing: every section the same under the masks; the masks the same list in both, two per amd64 image and per `rdcuhlpr.sys` image (`.rdata`, the time stamp and the `RSDS` record's signature and age), three per x86 image of `rdcuxhci.sys` and `rdcucm.sys` (`.text`, the three time stamps) |
| The first build against a copy of it with one byte changed in the middle of each image's first section, outside the masks (`compare-sections.py plant`) | 10 images, 10 differing, each at the planted byte |

## Step 0: the tools (branch `wt/cmstep01`; rdc-usb-core `4e8a0cf`)

What changed: `scripts/build-wdm.ps1` stages rdc-usb-core's `src/usb4`, where tiers A and P go as they move, into the connection manager's `cm\` beside the core's `candidate\xhci98\cm` and `src\wdm\cm`, a name found in two of them a stop, and holds `src/usb4` to `src/wdm/core.commit` as it holds the folders it stages flat; `src/wdm/core.commit` pins `4e8a0cf`, whose only changes are the core's tools and suites. `src/usb4` holds only its `README.md` at this commit, so nothing more is staged. With a copy of `candidate/xhci98/cm/tbt_regs.h` planted in the core's `src/usb4`, the build stops: "tbt_regs.h is in both ...\candidate\xhci98\cm and ...\src\usb4".

| Comparison | Read |
|---|---|
| The images against the build before | 10 images, 0 differing: a pure step, no reading |

| Check | Read |
|---|---|
| `scripts/build.ps1 -CoreDir` the core at `4e8a0cf`: the self-tests (`tests/test-checks.ps1`), the text check, the settings check | all 203 cases pass; 851 files, ASCII with CRLF endings; 183 settings; then the stop at `src/vxd`'s pin, above |
| The folders' builds, each against its pin (above) | every build exits 0: `RDCUHCD.VXD`, the NT image, `rdcuwdm.sys` with its test driver and program, `rdcuxhci.sys` and `rdcucm.sys` in four flavours with `rdcuhlpr.sys`, `rdcuehci.sys`, the installer's eight programs and the Tree's two (the Tree's first run stopped at an internal compiler error of MSVC 6.0 in `rdcutree.c`, line 13534, under the load of other builds; run again alone, both programs built) |
| `scripts/check-imports.ps1`, release and qemu | 20 binaries each, every one within its list |
| `scripts/check-names.ps1` | passes |
| `scripts/arrival-wdm/arrival.py --self-test`; `check --core` the core at `4e8a0cf` | 0 failures; 132 files, 630,653 code tokens compared, 542 permitted regions in 46 files, 93 line rules, 0 differences; the moves into rdc-usb-core 9 sources, 139 ranges |
| `scripts/arrival-installer/arrival.py check` | 101 files in 5 folders, 0 differences; the guard table 0 differences |
| `tests/run-host-tests.ps1 -Rebuild`, the core at `4e8a0cf` | 34 suites, each with 0 failures |

## Step 1: the includes and the types (branch `wt/cmstep01`; rdc-usb-core `5c54fc3`)

What changed in the core: `rdcutypes.h` gains `WCHAR` and `PCWSTR`, `xhci_compat.h` loses its own two, the 13 headers of tiers A and P include `"rdcutypes.h"` in place of `"../xhci_compat.h"`, and `cm_rirq.h` includes the core's new `src/usb4/cm_rirqw.h` (the ring interrupt word's block of `cm_query.h`) in place of `cm_query.h`. Here: `src/wdm/core.commit` pins `5c54fc3`, and the connection manager's stage puts the core's `rdcutypes.h` into `cm\` too, since the headers there now include it by bare name and `src\wdm\cm\sources` searches only the kit's folders (the stage's top keeps its copy for the files there; the same file). `cm_rirqw.h` reaches `cm\` by step 0's staging of `src/usb4`. `rdcu_cm_rirqos.c`, which includes `cm_rirq.h` and `rdcu_cm_query.h`, meets the 28 definitions twice, token for token the same: no warning in any of the four builds.

**What was read before the step settled.** As the record first wrote it, `rdcutypes.h` asserted `WCHAR`'s width after its `_NTDEF_` guard, where every unit that includes `ntddk.h` first meets it as one name more. Built so, at rdc-usb-core `f0ad504`, the x86 release images of `rdcuxhci.sys` and `rdcucm.sys` differed from the build before under the masks (310 bytes of `rdcucm.sys`'s `.text` and 5 of its `.reloc`; `rdcuxhci.sys`'s `.text` from offset 0x5a8c on); the other eight images were the same, and a second build of that commit gave the same images, so the difference was the code's, not the build's. The objects compared without their debug sections: two differed, `rdcu_hcd_ctl.obj` and `rdcu_cm_rirqos.obj`; their disassembly, with the compiler's numbering of string and label symbols set aside, the same instructions in another order and other registers in three functions (`rdcu_hcd_ctl.c`'s `hcdReadValues` and `HcdStopController`, `rdcu_cm_rirqos.c`'s `cmRirqSleep1`). Why is a hypothesis, not read in the compiler: that MSVC 6.0's optimizer orders its choices by tables of its own that the added name changes; what was read is that the added name alone makes the difference, and taking it out of those units takes the difference away. With the assertion taken out, `rdcuxhci.sys` was the same and `rdcucm.sys` differed in 4 bytes: `tbt_u4cm.obj`, two independent loads in swapped order. With the assertion inside the guard, where only a unit without a kit header meets it (rdc-usb-core's question 401), every image is the same, below.

| Comparison | Read |
|---|---|
| The images against the build before | 10 images, 0 differing: a pure step, no reading |

| Check | Read |
|---|---|
| The settings and text checks | 183 settings; 851 files, ASCII with CRLF endings |
| The folders' builds, each against its pin (above), the core at `5c54fc3` | every build exits 0; `rdcucm.sys` with no warning but the amd64 qemu build's two, as before; the images of this second build of the step compared with the build before: 10 images, 0 differing |
| `scripts/check-imports.ps1`, release and qemu; `scripts/check-names.ps1` | 20 binaries each, every one within its list; the names check passes |
| `scripts/arrival-wdm/arrival.py check --core` the core at `5c54fc3`; `scripts/arrival-installer/arrival.py check` | 132 files, 0 differences; 101 files, 0 differences |
| `tests/run-host-tests.ps1 -Rebuild`, the core at `5c54fc3` | 34 suites, each with 0 failures |

## Step 2: the move (branch `wt/cmstep01`; rdc-usb-core `32f6d3a`)

What changed in the core: the 32 files of tiers A and P moved by `git mv` from `candidate/xhci98/cm` and `net` into `src/usb4`, each with its content unchanged; the candidate's `cm` keeps tier B's four files and `cm_query.h`, and its `net` is gone. Here: `src/wdm/core.commit` pins `32f6d3a`, and the connection manager's stage takes the candidate's `net\` only while the core has one: `net_frame.c` and `net_frame.h`, which no file of the image includes or compiles, now reach `cm\` with the rest of `src/usb4`. The stage's `cm\` holds 96 C files and headers: the 94 of step 1, tiers A and P among them now taken from the core's `src/usb4`, and those two.

| Comparison | Read |
|---|---|
| The images against the build before | 10 images, 0 differing: a pure step, no reading |

| Check | Read |
|---|---|
| `tests/test-checks.ps1`; the settings and text checks | all 203 cases pass; 183 settings; 851 files, ASCII with CRLF endings |
| The folders' builds, each against its pin (above), the core at `32f6d3a` | every build exits 0; the images of this second build of the step compared with the build before: 10 images, 0 differing |
| `scripts/check-imports.ps1`, release and qemu; `scripts/check-names.ps1` | 20 binaries each, every one within its list; the names check passes |
| `scripts/arrival-wdm/arrival.py check --core` the core at `32f6d3a`; `scripts/arrival-installer/arrival.py check` | 132 files, 0 differences; 101 files, 0 differences |
| `tests/run-host-tests.ps1 -Rebuild`, the core at `32f6d3a` | 34 suites, each with 0 failures |

## After the merge of `dev` at `d8c3bee` (executor move step 6; rdc-usb-core `9e5fe2a`)

The merge `9fa396b`: `src/wdm/core.commit` pins rdc-usb-core `9e5fe2a`, the merge of its `dev` at `5339dbb` into its `wt/cmstep01`; `build-wdm.ps1` merged without conflict. The build before is this repository's `dev` at `d8c3bee` with the core at `5339dbb`, the commit it pins, built in this worktree; the build after is the merge with the core at `9e5fe2a`.

| Comparison or check | Read |
|---|---|
| The images of the merge against those of `dev` | 10 images, 0 differing: the three steps still pure over executor move step 6 |
| A copy of `dev`'s images with a byte planted outside the masks | 10 images, 10 differing |
| `scripts/check-arrival-sha.ps1`; `scripts/refresh-arrival-sha.ps1` | 9 manifests, 250 rows, each SHA-256 its file's; nothing to refresh |
| The folders' builds, each against its pin (`src/vxd` and `src/nt` at rdc-usb-core `c14f4fa`, `src/wdm/ehci` at `e5884ef`, the rest at `9e5fe2a`) | every build exits 0; the images of this second build of the merge the same as `dev`'s under the masks |
| `scripts/check-imports.ps1`, release and qemu; `scripts/check-names.ps1` | 24 binaries each, every one within its list; the names check passes |
| `scripts/arrival-wdm/arrival.py check --core` the core at `9e5fe2a`; `scripts/arrival-installer/arrival.py check` | 132 files, 598 permitted regions in 48 files, 0 differences; 101 files, 0 differences |
| `tests/run-host-tests.ps1 -Rebuild`, the core at `9e5fe2a` | 35 suites, each with 0 failures |
| `scripts/check-text.ps1` | 864 files, ASCII with CRLF endings |

## Step 4: tier B leaves the core (branch `wt/cmstep35`; rdc-usb-core `9940f4b`)

What changed in the core: `candidate/xhci98/cm/cm_oscp.c`, `cm_oscp.h`, `cm_ports.c`, `cm_ports.h` and `cm_query.h` and `candidate/xhci98/test/test_cm_oscp.c` deleted, with their rows and plan entries; the candidate's `cm` folder is gone. Here (questions 571 to 573): `src/wdm/core.commit` pins `9940f4b`; `src/wdm/cm/cm_oscp.c`, `cm_oscp.h`, `cm_ports.c` and `cm_ports.h` arrive from xHCI98 at the same commit, their bytes the core's at `89a0caa` (each row's SHA-256 the core's row's), rows of `wdm-xhci98.json` naming `src/wdm/cm/ARRIVAL.tsv`, `CM_TID_ID_CHARS` 26 a region of `scripts/arrival-wdm/permitted-differences.json`; `tests/host/test_cm_oscp.c` by the installer and Tree plan, the core's text but its include of `cm_oscp.h` (`../include/cm/cm_oscp.h`, the plan's existing path rule), run twice by `tests/run-host-tests.ps1`. The connection manager's stage stages the core's `cm` folder only while a core has one, and substitutes nothing: the core holds no `cm_query.h`, whose one copy is `src/include/rdcu_cm_query.h`, and no file of the image includes that name since the core's step 1. The programs' stage takes `include\cm` from `src\wdm\cm`'s four files, a stop if the core still holds them; the installer's console and window are built wherever `src\wdm\cm\cm_oscp.c` is. The stage's `cm\` holds 95 C files and headers: step 2's 96 less `cm_query.h`, the four of tier B now this folder's.

| Comparison | Read |
|---|---|
| The images against the build before (this repository's `dev` at `5fefc08`, the core at `89a0caa`, the control's first build) | 10 images, 0 differing: a pure step, no reading |
| The control at `dev`: a second build of the same commit; a copy of the first with a byte planted outside the masks | 10 images, 0 differing; 10 images, 10 differing, each at the planted byte |

| Check | Read |
|---|---|
| `scripts/build.ps1 -CoreDir` the core at `9940f4b`: the self-tests (`tests/test-checks.ps1`), the text check, the settings check, the arrival manifests | all 236 cases pass; 869 files, ASCII with CRLF endings; the 9 manifests' 255 rows each SHA-256 its file's; then the stop at `src/vxd`'s pin, as at the earlier steps |
| The folders' builds, each against its pin (`src/vxd` and `src/nt` at rdc-usb-core `c14f4fa`, `src/nt`'s class cores at rdc-usb-class-drivers `427c03e`, `src/wdm/ehci` at `e5884ef`, the rest at `9940f4b`) | every build exits 0: the installer's eight programs, the console, the window and the script installer among them with `cm_oscp.c` from `src\wdm\cm`, and the Tree's two; the images of a second build of the step compared with the build before: 10 images, 0 differing |
| `scripts/check-imports.ps1`, release and qemu; `scripts/check-names.ps1` | 24 binaries each, every one within its list; the names check passes |
| `scripts/arrival-wdm/arrival.py --self-test`; `check --core` the core at `9940f4b` | 0 failures; 136 files (132 and the four of tier B), 599 permitted regions in 49 files (598 and `CM_TID_ID_CHARS`'s), 93 line rules, 0 differences; the moves into rdc-usb-core 9 sources, 144 ranges |
| `scripts/arrival-installer/arrival.py check` | 102 files in 5 folders (101 and `test_cm_oscp.c`), 0 differences; the guard table 0 differences |
| `tests/run-host-tests.ps1 -Rebuild`, the core at `9940f4b` | 37 suites, each with 0 failures: `test_cm_oscp` and `test_cm_oscp_rel` 491 checks each, as rdc-usb-core's runner counted them at `89a0caa` |
| `scripts/check-arrival-sha.ps1` | 9 manifests, 255 rows, each SHA-256 its file's |
| `scripts/check-text.ps1` | 869 files, ASCII with CRLF endings (before this record was added) |

## Step 5: `xhci_compat.h` arrives and rdc-usb-core's candidate empties (rdc-usb-core `6e960ad`, branch `wt/suites`)

What changed in the core: `xhci_compat.h` deleted, `candidate/xhci98` gone. Here: `src/wdm/core.commit`; `src/wdm/xhci_compat.h` by this repository's own arrival, its code as the core held it, a row of `wdm-xhci98.json` and `src/wdm/ARRIVAL.tsv` and a region of `permitted-differences.json` (question 721), staged by `build-wdm.ps1` and the programs' stage where the core's copy was; the one staging reading `candidate/xhci98` only while a core has it, as `src/wdm/ehci`'s pin does; `-CoreDir` of `build.ps1` and of the settings check the core's root (question 720), the settings check reading the core's `src/xhci` at the pin, its self-test's cases with it (the case of a header moved from the candidate is the first case now).

| Comparison | Read |
|---|---|
| The images against the build before (`dev` at `d15e54a`, the core at `6e13f16`; `xhci-move-staging.md`, step 6, with its control) | 22 images, 0 differing: a pure step, no reading |

| Check | Read |
|---|---|
| `scripts/arrival-wdm/arrival.py --self-test`; `check --core` the core at `6e960ad` | 0 failures; 137 files (136 and `xhci_compat.h`), 591 permitted regions in 58 files, 93 line rules, 0 differences; the moves into rdc-usb-core 9 sources, 164 ranges |
| `scripts/arrival-installer/arrival.py check` | 102 files in 5 folders, 0 differences; the guard table 0 differences |
| `scripts/check-arrival-sha.ps1`; `scripts/check-text.ps1` | 9 manifests, 256 rows, each SHA-256 its file's; 875 files, ASCII with CRLF endings |
| `scripts/check-settings.ps1`, `-CoreDir` the core's root | 184 settings, each written and documented |
| `scripts/check-imports.ps1`, release and qemu; `scripts/check-names.ps1` | 16 binaries each, every one within its list (`out\vxd`, `out\nt` and `out\ntwdm` not built: no file they read changed); the names check passes |
| `tests/run-host-tests.ps1 -Rebuild`, the core at `6e960ad` | 37 suites, each with 0 failures |
| `tests/test-checks.ps1` | all 236 cases passed |
| `scripts/build.ps1` with `RDCU_CORE_DIR` set, and with a `-CoreDir` that holds no `src\include` | each a stop at once, exit 1, naming the core's root |

Not run: `scripts/build.ps1` whole, which stops where one core checkout meets a folder pinned at another commit (`src/vxd`, `src/nt` and `src/wdm/ehci`, each from before rdc-usb-core's record 0048, step 2).

## Steps 3 and 5 read again at `dev`, for task 9.1 (this repository's `dev` at `e683401a`; rdc-usb-core `4fc6603c`)

The roadmap's task 9.1 said that record 0051's steps 3 and 5 wait for rdc-usb-core's record 0048's steps 6 and 3. Both are built and merged on both sides: in the core, record 0048's step 3 is `8f3f19da` and its step 6 with record 0051's step 3 is `cf3eb0ae`, each an ancestor of the pin `4fc6603c` and of the core's `dev` (`git merge-base --is-ancestor`); here, step 3 is `f0a31170` (the pin alone; `xhci-move-staging.md`, step 6) and step 5 is `a11bc17f` (the section above), both merged by `4c9e0088`. This section reads the result again at the tree's `dev`, with no change to any file the builds read. Between the pin and the core's `dev` at `54834443` nothing under the core's `src` differs (`git diff --stat`), so the pin's images are also those of the core's `dev`.

What the connection manager's stage holds: in each of its four stages (x86 and amd64, release and qemu) `cm\` holds 108 C files and headers, the 44 of the core's `src/usb4`, the core's `rdcutypes.h` and the 63 of `src/wdm/cm`, the list the same as those three folders' lists, no name twice; the core has no `candidate/xhci98` at the pin, so nothing is staged from it. The 44 staged files of each stage are byte for byte the core's at the pin (176 files compared with `cmp`, 0 differing).

| Comparison | Read |
|---|---|
| Two builds of `dev` by `scripts/build-wdm.ps1` in one worktree, the core at `4fc6603c`, compared by `scripts/compare-sections.py compare` | 22 images, 0 differing: `rdcucm.sys`, `rdcunet.sys`, `rdcunet6.sys` and `rdcuxhci.sys` for x86 and amd64, release and qemu, the x86 `rdcuhlpr.sys` and `RDCUPFW.SYS` in both flavours, `RDCUMARK.EXE` and `RDCUMK64.EXE` |
| The first build against a copy of it with one byte planted outside the masks (`compare-sections.py plant`) | 22 images, 22 differing |

| Check | Read |
|---|---|
| `scripts/build-wdm.ps1`, twice | each exits 0, 28 `OK` lines; `rdcucm.sys` 0 compiler or linker warning lines but the amd64 qemu build's 2, as before |
| `scripts/arrival-wdm/arrival.py check --core` the core at `4fc6603c` | 160 files, 580,110 code tokens compared, 1,331 permitted regions in 71 files, 137 line rules, 0 differences |
| `tests/run-host-tests.ps1 -Rebuild`, the core at `4fc6603c` | 103 suite runs, 167,405 checks, 0 failures; `test_cm_ports` 859 checks, `test_cm_oscp` and `test_cm_oscp_rel` 453 each, and the 16 other `test_cm_` runs each with 0 failures |

Not run: `scripts/build.ps1` whole, the installer's and the Tree's builds, `scripts/check-imports.ps1` and `scripts/check-names.ps1`: no file they read changed, and the batch's whole build runs them. Host-only; not visible in a guest. Task 9.1's code is complete with this: record 0017's steps 4 to 9 and F1 (task 9.15) are done, and step 10's packaging code is in place; its catalogs and test signature have not been made (`cm-packages.md`: `scripts/sign-test.ps1` makes them when run, not read yet); its step 11 (E1 to E7) and step 12 (U1 to U9) are readings, not read yet in a guest.
