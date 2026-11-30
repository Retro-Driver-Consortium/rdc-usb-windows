# The connection manager's names: design record 0017, B2

What was run to meet B2 of design record 0017 (section 11.1) for the parts built so far, on branch `wt/cmb2`: no string `xhci98`, `XHCI98`, `xhcicm`, `XHCICM`, `xhcipf`, `XHCIPFW` or `xhcimark` left in an image, an INF or a `.def`, outside the identifiers the images do not carry and the kept names of section 5.1. A build record, read on the build host: nothing built here was loaded on any machine, guest or emulator. Questions 435 to 439 (`docs/roadmap.md`) were decided under the maintainers' standing instruction, the recommended option of each; an independent review is still to check them.

The parts B1 names that exist today are `rdcucm.sys` (x86 release and test, amd64 release and test) with its four INFs; `RDCUPFW.SYS`, `RDCUPFW.VXD`, `RDCUMARK.EXE` and `RDCUMK64.EXE` have not arrived (steps 6 to 8) and no `.def` exists yet. The check reads them by name when they do.

## What was found before the change

`scripts\build-wdm.ps1` at `dev` (`e73ca76`), rdc-usb-core at the commit `src/wdm/core.commit` pins (`216afa78ddb66f59b40421d3735dfb31d6852cf3`), then a scan of each image's strings, narrow and UTF-16LE at both alignments, for the seven names in any case:

| Where | Found |
|---|---|
| The four images of `rdcucm.sys` | One string alone: `xHCI98`, twice in each x86 image and once in each amd64 image, the XDomain vendor text of tier A (`props.VendorText` in rdc-usb-core's `candidate/xhci98/cm/tbt_icm.c` and `tbt_u4cm.c`), beside the device text `rdcucm`. No device name, registry value, log text, file name or flavour marker of xHCI98's: the arrival's map had renamed every one in code. No `Xhci` followed by a capital letter either |
| The four INFs, source and built | Comment lines alone: 50 in all, naming xHCI98's files (`xhcicm.inf`, `xhcicm.sys`, `xhci98.inf`), its settings (`XhciCmMode`, `XhciCmNet` and others), its service `xhcicm` and the class line's old description |
| `.def` files | None |
| The C sources and headers of `src/wdm/cm` and `src/wdm/rdcu_cmnet.h`, `sources`, `makefile`, `rdcucm.rc` | Comments alone (read by a search of the code with comments left out, and by the arrival check, which compares code): xHCI98's file names, settings, device names and the hardware id `XHCICM\TBNET` in 254 comment lines of 39 files; and the identifiers `IOCTL_XHCICM_QUERY` and `IOCTL_XHCICM_MARKS`, which section 5.1 keeps and the images do not carry |

## What changed

- **The comments' names** (question 437; change 7 of section 8). In the comments of the 39 files, and only there, each of xHCI98's names became this project's: `xhcicm.sys` `rdcucm.sys`, `xhci98.sys` `rdcuxhci.sys`, `xhcicm.inf` and the other INFs their `rdcu` names, `xhcihlpr.sys` `rdcuhlpr.sys`, `xhci_cmnet.h` `rdcu_cmnet.h`, every `XhciCm...` setting its `RdcUsbCm...` name (each checked to be a name the code reads or `docs/using/settings.md` documents), `Xhci98BootProbe` `RdcUsbBootProbe`, `XhciInterruptMode` `RdcUsbInterruptMode`, `\Device\XhciCm<n>` `\Device\RdcuCm<n>`, `\Device\XhciCmNet` `\Device\RdcuCmNet`, `\Device\Xhci98Helper` `\Device\RdcuHelper`, `\Callback\Xhci98CmOsc` `\Callback\RdcuCmOsc`, `XHCICM<n>` `RDCUCM<n>`, `XHCICM\TBNET` `RDCUCM\TBNET`, `PCI\XHCI98_TUNNEL` `PCI\RDCU_TUNNEL`, `XHCI98_FLAVOUR_*` `RDCUXHCI_FLAVOUR_*`, `Software\xhci98` `Software\RdcUsb`, as the map renames them in code; the import lists' and the build's paths as this repository has them; the machine-wide key `Services\RdcUsb`. The lines where a name stood as prose were reworded by hand (the bus driver named as `rdcuxhci.sys`, the filter's service as `rdcucm`, the class line's description as `USB4 Router (RDC)` (wording approved in roadmap question 30), the installer's name table as `src\installer\rdcu_inst_core.c`, the build paragraph of `sources` as `scripts\build-wdm.ps1` builds it). `IOCTL_XHCICM_*` stays. The comments' other references to xHCI98's records, tasks and gates are left to the rewrite.
- **The manifests** (question 439): each of the 38 rows of `src/wdm/cm/ARRIVAL.tsv` whose file changed, and `src/wdm/rdcu_cmnet.h`'s row of `src/wdm/ARRIVAL.tsv`, take the file's new SHA-256 and the note that its comments' names were rewritten after arrival; no file was written again by `arrival.py make`.
- **The kept vendor text** (question 435): `xHCI98` in `rdcucm.sys` is kept, as rdc-usb-core's map keeps it, a row of `scripts/names/kept.allow` with its reason, entered in section 5.1 of the record, and proposed to rdc-usb-core as P3 (section 14).
- **The names check** (questions 436 and 438): `scripts/check-names.ps1`, run by `scripts/build.ps1` after the import check (`scripts/README.md`, "The checks").

## The check that holds it

| Run | Result |
|---|---|
| `scripts\check-names.ps1` on the tree after the build, the built INFs still those of before the change | 100 lines of the eight built INFs refused, each named by file, line and name; the images passed with the kept row (exit 1) |
| `scripts\build-wdm.ps1` again, then `scripts\check-names.ps1` | `OK: names check: 4 image(s) and 12 INF or .def file(s), no name of xHCI98's parts left; 6 kept string(s) by 1 row(s)` (exit 0): the four source INFs, the eight built ones, the six copies of the kept string in the four images |
| The check's own cases, run at each invocation | a narrow `xhcicm.sys` and a wide `\Device\XhciCm0` and `XHCIPFW` (at an odd offset) planted in an image found; an image with this project's names alone, nothing; the string found is the whole run; an INF comment line naming `xhci98.inf` found by its line |

`tests\test-checks.ps1`, the cases of the names check (B4), each on a scratch tree:

| Case | Result |
|---|---|
| `xhcicm.sys` planted in `out\wdm\x86\release\cm\rdcucm.sys` (an image the import check passes), the whole build run | the build stops at the names check, naming the string and its offset; no `BUILD PASSED` |
| `xHCI98` alone in the same image, the whole build run | passes by the repository's kept row |
| `xHCI98 planted` in it | fails: the longer string is not the kept one, and the row is stale |
| the image without the string | fails: the kept row is stale |
| `xHCI98` in `RDCUMARK.EXE` | fails: the row keeps it in `rdcucm.sys` alone |
| a wide `\Device\XhciCm0` in `RDCUPFW.SYS`; then `\Device\RdcuCm0` | fails; passes |
| an INF comment line naming `xhci98.inf` in `src\wdm\cm\rdcucm.inf`; a `.def` in `src\vxd\pfw` naming `XHCIPFW.VXD` | each fails, by file and line |
| `IOCTL_XHCICM_QUERY` in a C source of `src\wdm\cm` | passes: C sources are not read |
| a kept row whose string holds none of the names; a kept row with no reason | each refused |

## The other checks, after the change

| Check | Result |
|---|---|
| `arrival.py check` (`scripts/arrival-wdm`, `--core` at the pinned commit, `--source-repo` a clone of xHCI98) | 128 files, 625,785 code tokens, 538 permitted regions in 46 files, 93 line rules, 0 differences; 135 ranges moved; the same as before the change, the change being comments alone |
| `arrival.py --self-test` | 0 failures |
| `scripts\build-wdm.ps1` | every image built; `rdcucm.sys` x86 release 644,014 bytes, qemu 646,000, amd64 release 696,320, qemu 1,158,656, the same sizes as the build before the change, the bytes differing only in the link's time stamps and checksum (13 bytes in the x86 release image, 23 in the amd64 release image); warnings as before; the two `cm_query.h` agree |
| The flavour markers, read in the images | `RDCUXHCI_FLAVOUR_RELEASE` once in each release image and `RDCUXHCI_FLAVOUR_QEMU` once in each qemu image, neither in the other; no `XHCI98_FLAVOUR` (the repository has no flavour check script yet; the installer reads these strings) |
| The import check, release and qemu | 5 binaries within their lists, each flavour |
| The settings check | 183 settings, passed |
| The text check | 833 files, passed (run again after this record took CRLF endings: its first run found this record written with LF) |
| `tests\run-host-tests.ps1` | every suite, 0 failures |
| `tests\test-checks.ps1` | 197 cases, all passed: the 185 of before and the 12 of the names check |

## After `dev` merged in

`dev` (`c770be5`) merged into the branch: `src/wdm/core.commit` pins rdc-usb-core `c14f4faaf78e38863a3d98da35ef04cd7e84c828`, `build-wdm.ps1` takes the core's root as `-CoreDir` and stages `xhci_hlpr.c` and `.h` from `src/wdm`. `src/wdm/ARRIVAL.tsv` keeps `dev`'s rows for `xhci_msi` and `xhci_hlpr` and this branch's row of `rdcu_cmnet.h`. Run again at the merge, rdc-usb-core at that commit:

| Check | Result |
|---|---|
| `scripts\build-wdm.ps1` | `rdcucm.sys` x86 release 644,014 bytes, qemu 646,000, amd64 release 696,320, qemu 1,158,656, as before the merge; warnings as before; the two `cm_query.h` agree at each build |
| `scripts\check-names.ps1` | 4 images and 12 INF or `.def` files, no name of xHCI98's parts left; 6 kept strings by 1 row |
| `arrival.py check`, and its self-test | 132 files, 632,715 code tokens, 538 permitted regions in 46 files, 93 line rules, 0 differences; 135 ranges moved; 0 failures |
| The import check, release and qemu | 5 binaries within their lists, each flavour |
| The settings check, the text check | 183 settings, passed; 842 files, passed |
| `tests\run-host-tests.ps1` | 34 suites, 10,633 checks, 0 failures |
| `tests\test-checks.ps1` | all 197 cases pass |

## The check's two gaps closed

An independent review found two ways past the check: a scan of no file, or of a tree where one flavour of `rdcucm.sys` was not built, passed, since a file absent is not read; and a kept row naming a file that was never found was never judged. `scripts\check-names.ps1` now holds, in one table, each part of B1 with the marker file that says it has arrived and the outputs its build makes (today `rdcucm.sys`'s four flavours under `out\wdm`, marker `src\wdm\cm\sources`; `RDCUPFW.SYS`, `RDCUPFW.VXD` and the mark service with their markers and no outputs yet). In a full scan every output of an arrived part must be there, a part arrived with no outputs listed fails, a listed output found while its part's marker is absent fails (an independent review found that one flavour with the marker gone otherwise passed with three missing), and a kept row that matches nothing read fails whether or not a file of its name was found. A scan of `-Path` files checks no part and judges only the rows whose file was among them. The scratch trees of `tests\test-checks.ps1` take the kept list with its comments alone, as they take the exemption list, since they build no `rdcucm.sys`; the case of the kept vendor text writes the repository's row into its tree.

`dev` (`490e4fb`) merged in first: the roadmap keeps questions 435 to 439 and `dev`'s 460 to 464 in number order. Run then, on the build of the section above (rdc-usb-core at `c14f4fa`):

| Check | Result |
|---|---|
| `scripts\check-names.ps1` | 4 images and 12 INF or `.def` files, no name of xHCI98's parts left; 6 kept strings by 1 row; 1 part arrived, every output present |
| `arrival.py check` | 132 files, 632,715 code tokens, 538 permitted regions in 46 files, 93 line rules, 0 differences |
| The text check | passed |
| `tests\test-checks.ps1`, with that case added (an output of `rdcucm.sys` present, `src\wdm\cm\sources` absent) | all 204 cases pass; at the run before it, all 203 cases passed: the 197 of before (one of them now expecting the stale row its tree shows) and six new: a kept row whose file is not found is stale in a full scan, a -Path scan leaves a row for another file unjudged, the vendor text row read from the repository, a missing flavour of rdcucm.sys fails, the four flavours pass, a part arrived with no outputs listed fails |

## Not run

The whole build, `scripts\build-all.cmd`, in one run (its steps were run one by one, above); the packages (`make-packages.ps1`), which carry no connection-manager file yet (step 10); any reading on a guest: no image's behaviour changed.
