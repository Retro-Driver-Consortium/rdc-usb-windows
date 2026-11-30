# USB4 networking, step 4: the build, the packages' `cm\tbnet\` and the checks

Design record 0032 (roadmap tasks 10.1 and 10.2), its step 4: `rdcunet.sys` and `rdcunet6.sys` built by `scripts/build-wdm.ps1` (its network stages and WDK 7.1's `WIN7` environment, merged with the arrival, `testing/usb4-networking-arrival.md`), placed by `scripts/make-packages.ps1` in each family folder's `cm\tbnet\` (the record's section 7.2), and held by the names check (B2) and the checks' self-tests (B4). Everything here was read on the build host, each run once (single). **Host-only; not read yet in a guest:** QEMU has no Thunderbolt or USB4 model, so neither miniport binds in a plain guest (the record's section 11.3); E1 and E2 (the INFs on each setup engine, the installer with the package) and U1 to U5 (a linked pair under usb4-emu) are left to the guest rounds.

## What changed

- `scripts/make-packages.ps1`: when `src\wdm\net\ndis5\sources` is in the tree, each family folder gets `cm\tbnet\` from `out\wdm\<arch>\<flavour>\net\`: `rdcunet.inf` (the INF of the family's architecture, as `build-wdm.ps1` writes it) and `rdcunet.sys` in `98-me\`, `nt-x86\` and `nt-x64\`, and `rdcunet6.sys` in the two NT folders alone. 98 SE and ME read only the INF's undecorated models, which name `rdcunet.sys`; the `NTx86.6.2` section names `rdcunet6.sys`, so `98-me\cm\tbnet\` holds the INF without it, as xHCI98's `98-me\cm\tbnet\` holds no `xhcinet6.sys` (xHCI98 at `044021d01`, `scripts/package/make-release.ps1` line 909, "98-me\ without xhcinet6.sys", and `scripts/package/test-package.ps1` line 2256, which plants one there as a fault) and as `instPkgFiles` has no `98-me` path for it (`src/installer/rdcu_inst_core.c`, the row of `rdcunet6.sys`). The folder is held to its INF as a `cm\` folder is, a `rdcunet6.sys` in `98-me\cm\tbnet\` is a fault, and the check against `instPkgFiles` now reads the rows under `cm\tbnet\` too: every one in the package, the catalog row `cm\tbnet\rdcunet.cat` of `nt-x64` met by the catalog `rdcunet-amd64.inf` names (`CatalogFile=rdcunet.cat`), which `scripts/sign-test.ps1` makes there. A tree without `src\wdm\net` is packaged as before, its `cm\tbnet\` rows not looked for.
- `scripts/check-names.ps1`: `xhcinet` among the names (which covers `xhcinet6`), `rdcunet.sys` and `rdcunet6.sys` among the images, `rdcunet.inf` and `rdcunet-amd64.inf` among the INFs, `src\wdm\net` among the parts' folders, and a row of the table of parts with the eight images the build makes (B2 of the record's section 11.1).
- `tests/test-checks.ps1`: the cases of B4 below.
- `scripts/README.md` and `docs/build-and-test.md`: the two scripts as they now stand.

`scripts/sign-test.ps1` is unchanged: it signs every `.sys` in `nt-x64\` and the folders below it and makes, in each folder, the catalog each INF there names, so `nt-x64\cm\tbnet\` is signed by the rule that signs `nt-x64\cm\`.

## The runs

The kits were the maintainers' copies the build documents (`docs/build-and-test.md`): MSVC 6.0 and the Windows 2000 DDK, and WDK 7.1; rdc-usb-core at the pin of `src/wdm/core.commit`, `16f81a94a8bc6dde0e3987d9d3f78c6865026c37`.

| Run | Result |
|---|---|
| `scripts/build-wdm.ps1`, both architectures, both flavours | Exit 0. `rdcunet.sys`: x86 release 20,364 bytes, x86 test 22,316, amd64 release 22,528, amd64 test 34,816; `rdcunet6.sys`: x86 release 18,944, x86 test 26,624, amd64 release 23,552, amd64 test 33,792 (the sizes `testing/usb4-networking-arrival.md` records). The x86 `rdcunet6.sys` built in `x86 WIN7 no_oacr`, the amd64 one in `x64 WIN7 no_oacr` |
| `scripts/make-packages.ps1 -NoFloppy`, both flavours | Exit 0. In each flavour: `98-me\cm\tbnet\` `rdcunet.inf` and `rdcunet.sys`; `nt-x86\cm\tbnet\` and `nt-x64\cm\tbnet\` `rdcunet.inf`, `rdcunet.sys` and `rdcunet6.sys`, each the build's bytes; "the cm\ folders of 98-me, nt-x86, nt-x64 held to instPkgFiles: 21 distinct path(s) of the families' rows under cm\, every file of each folder a row" (the 9 rows of `cm\tbnet\` among them: 2 for `98-me`, 3 for `nt-x86`, 4 for `nt-x64`; the self-tests' fixture without `src\wdm\net` counts 12) |
| `scripts/check-names.ps1` | "44 image(s) and 36 INF or .def file(s), no name of xHCI98's parts left; 31 kept string(s) by 6 row(s); 6 part(s) arrived, every output present": the eight network images and their packaged copies, and the two INFs of `src\wdm\net` and their copies, hold no `xhci98`, `xhcicm` or `xhcinet` |
| `scripts/check-imports.ps1 -Flavour release`, and `-Flavour qemu` | 37 and 39 binaries within their lists. Release: `rdcunet.sys` x86 46 imports, amd64 41; `rdcunet6.sys` x86 36, amd64 35; test build: 46, 42, 37, 36. The packaged copies the same |
| `scripts/check-paths.ps1` | 70 images, no build path; 0 let through |
| `scripts/check-settings.ps1` (task 10.2's check, over the tree as committed) | "214 settings, each written by its driver's installation file or listed as written by the driver itself, and documented" |

The package's other parts were not built in this run: `out\ehci`, `out\vxd` and `out\class` (the EHCI driver, `RDCUPFW.VXD` and the test set's `rdcuuac1`) were copied from an earlier build of this repository so that the script could make whole packages; nothing of `cm\tbnet\` comes from them. The installer's programs were not built, so `tools\rdcuinst\` was not made, as the script says when they are absent. Not run: `scripts/sign-test.ps1`, which reads the test key's password at the console: `rdcunet.cat` and the signed x64 images are made at the batch; the F6 floppies, which take nothing of `cm\`.

## B4: the self-tests

`tests/test-checks.ps1`, the cases added:

| Case | Expected |
|---|---|
| A fixture with the connection manager and `src\wdm\net`: `cm\tbnet\` in each family, held to its INF and to `instPkgFiles` | pass; 21 rows under `cm\` checked; `98-me\cm\tbnet\` without `rdcunet6.sys`; `nt-x64\cm\tbnet\rdcunet.inf` the amd64 INF |
| The x86 `rdcunet6.sys` missing from the build | fail, at its copy and at the INF that names it |
| The amd64 network INF naming no catalog | fail: the row `cm\tbnet\rdcunet.cat` of `nt-x64` met by no INF of that folder |
| `src\wdm\net` in a tree without the connection manager | fail |
| A wide `xhcinet6` planted in a `rdcunet6.sys` | fail at the names check |
| An INF of `src\wdm\net` naming `xhcinet.inf` | fail at the names check |

The whole run: "All 342 cases passed", the six above among them, each with the outcome expected, and the earlier case "no cm\tbnet\ folder and no catalog is made by the packaging" (a tree without `src\wdm\net`) still passing.
