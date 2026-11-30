# rdc-usb-core's xHCI move: this repository's builds at each step

Design record 0018 and rdc-usb-core's design record 0048, section 9: at each step of the core's move of its xHCI files into `src/xhci`, the pin moved to the core's commit of that step, every build here that takes the core's files run over the one staging, and each image's sections compared byte for byte with the build before the step. Read on the build host; no guest. rdc-usb-core's own checks of each step are in its `docs/testing/xhci-move-steps.md`.

**How the sections are compared.** Each PE image's sections, by name and in order, their raw bytes compared; masked first, since they name the link and not the code: the debug directory's time stamps and its CodeView record (the PDB's signature and age), and in the Tree's images the `__DATE__ " " __TIME__` build stamp (`rdcu_tr_snap.c`'s `XHCISNAP_BUILT`, 20 bytes), which differs between any two builds. The header's time stamp and checksum are not section data. `RDCUDI.EXE`, a 16-bit program, is compared whole. The "before" build is this repository's `dev` at `abcb03c` with rdc-usb-core's `dev` at `8ce8962` (the commit's candidate files are those `src/wdm/core.commit` then accepted); the EHCI driver both times against a core checkout at `9d85f66`, the commit `src/wdm/ehci/core.commit` pins, which neither step moves.

Kits: the Windows 2000 DDK with MSVC 6.0 (x86), WDK 7.1 (amd64 and the helper's WXP environment), MSVC 6.0 and WDK 7.1's amd64 compiler for the programs, Open Watcom 2 with the Windows 98 SE DDK's four members for `RDCUDI.EXE`.

## Step 0: one staging (branch `wt/xstep01`; rdc-usb-core `79c3f6f`)

| Image | Sections | Read |
|---|---|---|
| `wdm\x86\release\rdcuxhci.sys`, `wdm\x86\qemu\rdcuxhci.sys` | `.text .data INIT .rsrc .reloc` | identical; 512,045 and 608,287 bytes, as before |
| `wdm\amd64\release\rdcuxhci.sys`, `wdm\amd64\qemu\rdcuxhci.sys` | `.text .rdata .data .pdata INIT .rsrc .reloc` | identical; 566,784 and 1,103,872 bytes |
| `wdm\x86\release\rdcuhlpr.sys`, `wdm\x86\qemu\rdcuhlpr.sys` | `.text .rdata .data PAGE INIT .rsrc .reloc` | identical; 13,696 and 13,952 bytes |
| `ehci\x86\release\rdcuehci.sys`, `ehci\x86\qemu\rdcuehci.sys` | `.text .data INIT .rsrc .reloc` | identical; 110,814 and 111,008 bytes |
| `installer\x86\RDCUINST.EXE`, `RDCUWIZ.EXE`, `RDCUSCR.EXE`, `SETUP.EXE` | `.text .rdata .data .rsrc` | identical |
| `installer\amd64\RDCUIN64.EXE`, `RDCUWZ64.EXE`, `RDCUSC64.EXE` | `.text .rdata .data .pdata .rsrc` | identical |
| `installer\win16\RDCUDI.EXE` | whole file, 17,422 bytes | identical |
| `tree\x86\RDCUTREE.EXE`, `tree\amd64\RDCUTR64.EXE` | as the installer's | identical with the build stamp masked; unmasked, the stamp's time of day the only difference |

18 images, 0 differing: a pure step, no guest reading.

| Check | Read |
|---|---|
| `scripts/arrival-wdm/arrival.py --self-test` | passed |
| `scripts/arrival-wdm/arrival.py check --core <core at 79c3f6f>` | 63 files, 320,250 code tokens compared, 414 permitted regions in 27 files, 60 line rules; 0 differences; the moves into rdc-usb-core: 9 sources, 1 moved whole, 135 ranges |
| `scripts/arrival-installer/arrival.py check` | 100 files in 5 folders, 784,815 code tokens compared; 0 differences |
| `tests/run-host-tests.ps1 -Rebuild` | 33 legs (32 suites and `test_streams_map`'s amd64 leg), each with 0 failures |
| `scripts/check-settings.ps1`, `-CoreDir` the core's candidate folder | 130 settings, each written by its driver's installation file or listed as written by the driver itself, and documented |
| `scripts/check-text.ps1` | 748 files, ASCII with CRLF endings |
| `tests/test-checks.ps1` | all 184 cases passed |

## Step 1: the Windows-meaning files arrive (branch `wt/xstep01`; rdc-usb-core `e7a84fe`)

`src/wdm/xhci_msi.c`, `xhci_msi.h`, `xhci_hlpr.c` and `xhci_hlpr.h` byte for byte as rdc-usb-core's candidate held them at `79c3f6f`, and `tests/host/test_msi.c` with its three includes as this repository's path rules have them; the helper's two staged from `src/wdm`. The "before" build is step 0's.

| Image | Read |
|---|---|
| the four `rdcuxhci.sys`, the two `rdcuhlpr.sys`, the two `rdcuehci.sys`, the installer's eight programs, the Tree's two | each identical to step 0's, section by section (the Tree's build stamp masked); sizes as at step 0 |

18 images, 0 differing: a pure step, no guest reading.

| Check | Read |
|---|---|
| `scripts/arrival-wdm/arrival.py --self-test`; `check --core <core at e7a84fe>` | passed; 67 files, 327,180 code tokens compared, 414 permitted regions in 27 files, 60 line rules; 0 differences |
| `scripts/arrival-installer/arrival.py check` | 101 files in 5 folders, 796,560 code tokens compared; 0 differences |
| `tests/run-host-tests.ps1 -Rebuild` | 34 legs, each with 0 failures; `test_msi` 440 checks, the count rdc-usb-core's runner read before step 1 |
| `scripts/check-settings.ps1`, `-CoreDir` the core's candidate folder | 130 settings, each written and documented |
| `scripts/check-text.ps1` | 753 files, ASCII with CRLF endings |
| `tests/test-checks.ps1` | all 184 cases passed |

## After the merge of `dev` (`68a4e7a`): the pin at rdc-usb-core `c14f4fa`

`dev` brought the connection manager's image `rdcucm.sys` (design record 0017) and pinned rdc-usb-core `216afa7`; the branch pins `c14f4fa`, core `dev` with `216afa7` among its ancestors and record 0048's steps 0 and 1. The connection manager's build reads the core's tiers A and P from `candidate\xhci98\cm` and `\net` under the core's root and stages `src\wdm`'s `xhci_hlpr.c` and `xhci_hlpr.h` with its other files of `src\wdm`. The "before" build is `dev` at `68a4e7a` with rdc-usb-core `216afa7`; the "after" build is this branch with `c14f4fa`; the EHCI driver both times against `9d85f66`, its own pin. The two trees were built from folders whose paths have the same length, and the three letters that differ in the folders' names (in the PDB path of the CodeView record, and in a source file's path the EHCI driver's qemu flavour carries) are equated: they name where the build ran, not its code.

| Image | Read |
|---|---|
| the four `rdcuxhci.sys`, the four `rdcucm.sys`, the two `rdcuhlpr.sys`, the two `rdcuehci.sys`, the installer's eight programs, the Tree's two | each identical, section by section; 22 images, 0 differing |

| Check | Read |
|---|---|
| `scripts/arrival-wdm/arrival.py --self-test`; `check --core <core at c14f4fa>` | 0 failures; 132 files, 632,715 code tokens compared, 538 permitted regions in 46 files, 93 line rules; 0 differences |
| `scripts/arrival-installer/arrival.py check` | 101 files in 5 folders, 796,560 code tokens compared; 0 differences |
| `tests/run-host-tests.ps1 -Rebuild` | 34 legs, each with 0 failures |
| `scripts/check-text.ps1` | 836 files, ASCII with CRLF endings |
| `tests/test-checks.ps1` | all 184 cases passed |
| `scripts/check-settings.ps1`, `-CoreDir` the core's candidate folder | 183 settings (with `dev`'s connection manager), each written and documented |

## Steps 2 to 5 (branch `wt/rec48`, from `dev` at `8e2a026`; rdc-usb-core `wt/rec48`, from its `dev` at `d62efb2`)

The build before is this repository's `dev` at `8e2a026` with rdc-usb-core's `dev` at `d62efb2` (whose `src/xhci`, `candidate/xhci98` and `src/include` are those of `f32a14b`, the commit `src/wdm/core.commit` then named), built in this branch's worktree, and each step's build is made in the same worktree, so the stage folders and the PDBs' paths are the same strings. The comparison is `scripts/compare-sections.py`'s (`cm-move-steps.md`, "How the sections are compared"), the Tree's two programs with the build stamp masked as above, `RDCUDI.EXE` whole: 10 images of `src/wdm` (`rdcuxhci.sys` and `rdcucm.sys`, x86 and amd64, release and qemu; `rdcuhlpr.sys`, release and qemu), the two of `rdcuehci.sys` (against rdc-usb-core `e5884ef`, the commit its own pin names, which no step moves), the installer's eight programs and the Tree's two: 22 images. The control: a copy of the first build's `src/wdm` images with one byte planted outside the masks, 10 images, 10 differing.

### Step 2: the lock word (rdc-usb-core `c312df5`)

What changed in the core: `KIRQL` and `PKIRQL`, the controller lock's placeholder in the core's files, are its own `XHCI_LOCK_WORD`, and `xhci_compat.h` no longer defines the two. Here only `src/wdm/core.commit`: this host's callers keep their `KIRQL` locals, the same type.

**What was read before the step settled.** With `typedef UCHAR XHCI_LOCK_WORD;` in `xhci_compat.h`, as the core's record 0048 first had it, the x86 qemu image of `rdcuxhci.sys` differed under the masks (425,694 bytes of `.text` from offset 0x3408 and 4,089 of `.reloc`, the size the same) and the other 21 images did not. With `#define XHCI_LOCK_WORD UCHAR`, which gives a unit that includes its kit header first no name new to the compiler, all 22 are the same (the core's question 292; the cause in the compiler a hypothesis, as `cm-move-steps.md`, step 1 says of the same finding).

| Comparison | Read |
|---|---|
| The images against the build before | 22 images, 0 differing: a pure step, no reading |

| Check | Read |
|---|---|
| `scripts/arrival-wdm/arrival.py --self-test`; `check --core` the core at `c312df5` | 0 failures; 136 files, 641,871 code tokens compared, 579 permitted regions in 49 files, 93 line rules, 0 differences; the moves into rdc-usb-core 9 sources, 164 ranges |
| `scripts/arrival-installer/arrival.py check` | 102 files in 5 folders, 0 differences; the guard table 0 differences |
| `scripts/check-imports.ps1`, release and qemu; `scripts/check-names.ps1` | 16 binaries each, every one within its list (`out\vxd`, `out\nt` and `out\ntwdm` not built: no file they read changed); the names check passes |
| `scripts/check-settings.ps1`, `-CoreDir` the core's candidate folder | 184 settings, each written and documented |
| `scripts/check-arrival-sha.ps1`; `scripts/check-text.ps1` | 9 manifests, 255 rows, each SHA-256 its file's; 871 files, ASCII with CRLF endings |
| `tests/run-host-tests.ps1 -Rebuild`, the core at `c312df5` | 37 suites, each with 0 failures |

### Step 3: the types header and the headers (rdc-usb-core `8f3f19d`)

What changed in the core: `src/xhci/xhci_types.h` written new, included by the xHCI files in place of `xhci_compat.h`, which is `IN` and `OUT` over it; 41 headers moved into `src/xhci`. Here: `src/wdm/core.commit`; the eleven headers of `src/wdm` outside `src/wdm/cm` that included `xhci_compat.h` (`rdcu_hcd.h`, `rdcu_acpib.h`, `rdcu_cmiso.h`, `rdcu_cmnet.h`, `rdcu_dname.h`, `rdcu_msg4.h`, `rdcu_qryb.h`, `rdcu_silent.h`, `rdcu_usbdx.h`, `xhci_hlpr.h`, `xhci_msi.h`) include `xhci_types.h`, a region of `scripts/arrival-wdm/permitted-differences.json` each (question 620); `scripts/check-settings.ps1` reads the headers of the core's `src/xhci` at the pinned commit beside the candidate's, with a case of `tests/test-checks.ps1`; `scripts/build-ehci.ps1` takes `xhci_types.h` in place of `xhci_compat.h` from a core that has it, for the pin of `src/wdm/ehci` to move past this step.

**What was read before the step settled.** With this repository's files unchanged, the x86 qemu image of `rdcuxhci.sys` differed under the masks and the other 21 images did not; the same image as step 2's first build gave, byte for byte under the masks. The objects compared without their debug sections: one function differed, in `rdcu_hcd_ctl.obj` (5,584 bytes before, 5,582 after), the unit of `cm-move-steps.md`, step 1's finding. Read by compiling that unit alone with the build's flags: a typedef added to a header it reads, or one included file more, gives the second form, and added macros do not; `xhci_compat.h` including `xhci_types.h` is one file more. With the eleven headers above including `xhci_types.h`, the unit reads one types header as before and every image is the same.

| Comparison | Read |
|---|---|
| The images against the build before | 22 images, 0 differing: a pure step, no reading |

| `scripts/check-imports.ps1`, release and qemu; `scripts/check-names.ps1` | 16 binaries each, every one within its list; the names check passes |
| `scripts/arrival-wdm/arrival.py --self-test`; `check --core` the core at `8f3f19d` | 0 failures; 136 files, 590 permitted regions in 57 files (579 and the eleven), 93 line rules, 0 differences |
| `scripts/arrival-installer/arrival.py check` | 102 files in 5 folders, 0 differences |
| `scripts/check-settings.ps1`, `-CoreDir` the core's candidate folder | 184 settings, each written and documented, the core's `src/xhci` headers read at the pin |
| `scripts/check-arrival-sha.ps1`; `scripts/check-text.ps1` | 9 manifests, 255 rows (11 refreshed), each SHA-256 its file's; 871 files, ASCII with CRLF endings (a control byte the text check found in step 2's section of this file put right) |
| `tests/run-host-tests.ps1 -Rebuild`, the core at `8f3f19d` | 37 suites, each with 0 failures |
| `tests/test-checks.ps1` | 237 cases, every one passed (one more than before, the list macro of a header moved into the core's `src/xhci`) |

### Step 4: 38 C files (rdc-usb-core `5c4675e`)

What changed in the core: 38 C files moved into `src/xhci`, their content unchanged. Here: `src/wdm/core.commit` alone; the one staging takes each file where the core holds it, the installer's and the Tree's `xhci_psw.c` and `xhci_pirq.c` among them.

| Comparison | Read |
|---|---|
| The images against the build before | 22 images, 0 differing: a pure step, no reading |

| Check | Read |
|---|---|
| `scripts/arrival-wdm/arrival.py --self-test`; `check --core` the core at `5c4675e` | 0 failures; 136 files, 590 permitted regions in 57 files, 0 differences |
| `scripts/arrival-installer/arrival.py check` | 102 files in 5 folders, 0 differences |
| `scripts/check-imports.ps1`, release and qemu; `scripts/check-names.ps1` | 16 binaries each, every one within its list; the names check passes |
| `scripts/check-arrival-sha.ps1`; `scripts/check-text.ps1` | 9 manifests, 255 rows, each SHA-256 its file's; 871 files, ASCII with CRLF endings |
| `scripts/check-settings.ps1`, `-CoreDir` the core's candidate folder | 184 settings, each written and documented |
| `tests/run-host-tests.ps1 -Rebuild`, the core at `5c4675e` | 37 suites, each with 0 failures |

### Step 5: the rest (rdc-usb-core `733570a`)

What changed in the core: the 26 files left of the candidate's top level but `xhci_compat.h` moved into `src/xhci`, their content unchanged but one comment; the core's `candidate/xhci98` holds `xhci_compat.h` and its suites. Here: `src/wdm/core.commit`; the reasons of `scripts/arrival-wdm/permitted-differences.json` and the comments and READMEs of `src` that name a moved file by its path name it in the core's `src/xhci` (56 reasons, five head comments of the same length, three READMEs and `src/include/README.md`), the manifest's rows refreshed. The text that says what moved first to the candidate is kept as it was.

| Comparison | Read |
|---|---|
| The images against the build before | 22 images, 0 differing: a pure step |
| `rdcuehci.sys` built, in a scratch checkout with the pin of `src/wdm/ehci` set to the core's step 5 for the trial alone | built, release and qemu, with no warning: `build-ehci.ps1` takes `xhci_types.h` from `src/xhci`, so that pin can move past these steps |

| Check | Read |
|---|---|
| `scripts/arrival-wdm/arrival.py --self-test`; `check --core` the core at `733570a` | 0 failures; 136 files, 590 permitted regions in 57 files, 0 differences |
| `scripts/arrival-installer/arrival.py check` | 102 files in 5 folders, 0 differences |
| `scripts/check-imports.ps1`, release and qemu; `scripts/check-names.ps1` | 16 binaries each, every one within its list; the names check passes |
| `scripts/check-arrival-sha.ps1`; `scripts/check-text.ps1` | 9 manifests, 255 rows (5 refreshed), each SHA-256 its file's; 871 files, ASCII with CRLF endings |
| `scripts/check-settings.ps1`, `-CoreDir` the core's candidate folder | 184 settings, each written and documented |
| `tests/run-host-tests.ps1 -Rebuild`, the core at `733570a` | 37 suites, each with 0 failures |

**The guest reading** (rdc-usb-core record 0048, section 9: one Windows 98 SE emulator reading after step 5; single, by hand, QEMU, about 23 minutes over two starts), by the method of `executor-move-dma-retention.md`: the base image of the earlier readings on a new qcow2 overlay, the image only read; `qemu-xhci` with four USB 2.0 ports; step 5's x86 test build, `rdcuxhci.sys` SHA-256 `4e0a759c9e8d381e5fab9648dc62c1187c2fe8315aa8e92000282ef53d9f8167`, 611,725 bytes, and the INF `6b5d0d76b46de04915ce75650a5daa95f47040c722ac83c613ef23ddd8a63734`.

| Item | Seen |
|---|---|
| Install, the driver loads | the wizard found "USB 3 Controller (Red Hat QEMU xHCI) (RDC)" at `D:\RDCU`, the CD for `usbd.sys`, a restart; "init complete", the No Op self-test matched, its completion code 1 |
| Keyboard | found by the wizard (`hiddev.inf`, the CD); the token K805705 typed through it alone |
| Stick at High Speed | found by the wizard; 16 MiB to the stick, compared with `fc /b`; 1 MiB written and compared and the stick's own file read and compared; the 16 MiB back to the disk, compared |
| Unplug, the stick idle, and replug | removed; found again, 1 MiB written and compared |
| Unplug during a write | no hang (issue 0002 not seen): "transfers cancelled" 1 at the unplug, the system's "Disk Write Error" screen, the desktop back after a key; replugged, 1 MiB written and compared |
| Shut down | "quiesce: halted", the machine off |
| Read back on the host | W1, W2, W3, `BIG.BIN` and `TESTDATA.BIN` equal to their sources; the cut write's file 0 bytes |
| Trace | 518 lines in the start that logs; no failure or refusal counter other than zero |

Two runs of the stick's check gave nothing of the driver: the first was given the medium's letter with its colon, so that it found no file to compare with, and one after the unplug stopped at "Write fault error writing device COM1", the port still held by the long copy's window, left open; each was run again as above once put right.

### After the merge of `dev` at `c06d146` (rdc-usb-core `6e13f16`, its `dev` `db9d53b` merged)

The build before is this repository's `dev` at `c06d146` with rdc-usb-core's `dev` at `db9d53b` (`src/wdm/core.commit` set to it in the working tree only), in this worktree; the build after is the merge with the core at `6e13f16`.

| Comparison or check | Read |
|---|---|
| The images of the merge against those of `dev` | 22 images, 0 differing: the four steps still pure |
| `scripts/arrival-wdm/arrival.py --self-test`, `check --core` the core at `6e13f16`; `scripts/arrival-installer/arrival.py check` | 0 failures, 0 differences; 0 differences |
| `scripts/check-arrival-sha.ps1`, `scripts/check-text.ps1`, `scripts/check-imports.ps1` (release and qemu), `scripts/check-names.ps1` | each passes |
| `scripts/check-settings.ps1` | 184 settings, each written and documented |
| `tests/run-host-tests.ps1 -Rebuild`, the core at `6e13f16` | 37 suites, each with 0 failures |

### Step 6, with record 0051's step 3: the suites (rdc-usb-core `cf3eb0a`, branch `wt/suites` from `dev` at `d15e54a`)

What changed in the core: its host suites moved from `candidate/xhci98/test` to `tests/xhci98`; no file any build here stages. Here: `src/wdm/core.commit` alone. Between the pin before, `6e13f16`, and this one the core's `dev` also changed `src/include/usbnt.h` (the interim seam's header, which no image of `src/wdm` outside `src/wdm/ehci` includes). The build before is `dev` at `d15e54a` with the core at `6e13f16`, in this branch's worktree; `rdcuehci.sys` both times against rdc-usb-core `86e0fd7`, its own pin.

| Comparison | Read |
|---|---|
| The images against the build before (10 of `src/wdm`, the two of `rdcuehci.sys`, the installer's eight with `RDCUDI.EXE` whole, the Tree's two with the build stamp masked) | 22 images, 0 differing: a pure step, no reading |
| The control: a copy of the first build's `src/wdm` images with one byte planted in a section | 10 images, 10 differing |
