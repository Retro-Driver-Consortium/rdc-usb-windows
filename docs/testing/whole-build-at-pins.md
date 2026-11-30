# The whole build from a fresh clone, each folder at its own pin

`scripts/build.ps1` run twice on a fresh clone of this repository (the two runs are below) at its merge commit `7add28d`, the one that brings in the build's `-CoreDir` taking rdc-usb-core's root (question 720) beside the build's pinned checkouts (`common.psm1`, `Get-PinnedCheckout`; question 709) and its step that runs rdc-usb-core's host tests (task 0.6). The commits after it change documents and comments of the build script; no executable line. It is a build-host reading, no emulator and no machine; it closes task 0.2.

**Setting.** A fresh `git clone` of the branch; rdc-usb-core beside it, a checkout whose head is not any folder's pin, so that each pin is built from a clone of the core at its commit under `obj\pins`; rdc-usb-class-drivers named by `RDCU_CLASS_DIR`, likewise not at its pins. The kits: MSVC 6.0, the Windows 2000 DDK, WDK 7.1, the Windows 98 DDK's URB headers, NASM, Open Watcom 2, and an NT 4.0 DDK that holds `src\storage\inc\ntddscsi.h`.

**First run, with the self-tests (stopped at `src/nt`).** `All 259 cases passed` (the self-tests of the checks, the three of the core's host-test step among them: the step runs, a failing test of the core stops the build, a tree with no core says the tests did not run); text check 963 files; arrival manifest check 11 manifests, 278 rows; platform check 270 C files; settings check; then the core's host tests ran (the second run's output has 170 result lines, 85 test programs built and run under MSVC 6.0 and the same 85 under Open Watcom 2, each exit 0; for example `test_fakehost: all 2246 checks passed`, `test_u4cm: 2123 checks`, `test_net_frame: 5163 checks`); `src/nt` stopped on `ntdrv.h(17): Cannot open include file: 'ntddscsi.h'`. The cause is the kit named by `RDCU_NT4DDK` in that run, an NT 4.0 DDK without `ntddscsi.h`; it is not the tree. The build stopped as it should.

**Second run, the kit named by `RDCU_NT4DDK` changed to one that holds `ntddscsi.h`, `-SkipSelfTests` (the first run had run them on the same scripts).** `BUILD PASSED, SELF-TESTS SKIPPED (-SkipSelfTests)`, exit 0. In it:

| Folder or check | Read |
|---|---|
| Core's host tests | run before any folder, built again (`RDCU_REBUILD=1`), 170 result lines (85 under MSVC 6.0, 85 under Open Watcom 2), each exit 0, no failure reported; of the core checkout the build is routed to, at its own head, not of each pin's commit |
| `src/vxd` | built against the core at the commit `src/vxd/core.commit` names, `RDCUHCD.VXD` and `RDCUPFW.VXD` (release and qemu), each OK |
| `src/nt` | built against the core at the commit `src/nt/core.commit` names and rdc-usb-class-drivers at `src/nt/class.commit`'s: `rdcuusb.sys` x86 release 0 compiler or linker warning lines, `rdculog.exe`, `rdcumon.exe`, `rdcuejct.exe` |
| `src/ntwdm` | `rdcuwdm.sys` x86 release and qemu, `rdcuwtst.sys`, `rdcuwctl.exe` |
| `src/wdm` | built against the core at the commit `src/wdm/core.commit` names (a different commit from `src/vxd`'s and `src/nt`'s): `rdcuxhci.sys` x86 and amd64, `rdcuhlpr.sys`, `rdcucm.sys`, release and qemu |
| `src/wdm/ehci`, `src/wdm/usbd` | `rdcuehci.sys` x86 release and qemu, 0 compiler or linker warning lines; `rdcuusbd.sys` x86, its header checks OK |
| `src/installer`, `src/tree` | built against `src/wdm`'s core; `RDCUTREE.EXE`, `RDCUTR64.EXE` and the installer programs built |
| Packages | `out\pkg\qemu`: 98-me, nt-x86, nt-x64, tools\rdcuinst and the F6 floppy images |
| Import check | release 35 binaries within their lists; qemu 36 binaries within their lists |
| Names check | 8 images and 13 INF or `.def` files, no name of xHCI98's parts left |
| Path check | 52 images, no build path, 0 let through |

**Not read.** The core's host tests ran on the sibling checkout's head (a commit that is none of the folders' pins), not on each pin's commit, so no reading here shows the host tests passing at a pin. The two runs were made with different kits for the NT 4.0 DDK, so no single run both ran the self-tests and built every folder. Both runs were on a loaded machine; the times are not recorded.
