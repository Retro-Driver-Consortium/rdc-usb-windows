# The platform answer and its check

## Build-host readings

These are the build-host readings for design record 0025 (task 2.12).

| Run | Result |
|---|---|
| `tests/run-host-tests.ps1`, `test_plat` (MSVC 6.0, x86) | 37 checks, 0 failures |
| the same, `test_plat-amd64` (WDK 7.1) | 32 checks, 0 failures |
| `scripts/check-platform.ps1` | 257 C files, 87 uses, each listed |
| `tests/test-checks.ps1` | all 251 cases passed, the platform check's among them |
| `scripts/build-wdm.ps1`, x86 release | `rdcuxhci.sys`, `rdcuhlpr.sys` and `rdcucm.sys` built, as before |

The altered copies of `rdcuplat.c` and its first driver, the test set's `uac1`, are read in rdc-usb-class-drivers (`docs/testing/platform-answer.md` there), on the same bytes.

## Raised WDM levels on the 98 family

The build host ran the source selectors and the platform/level matrix
for the issue 0023 amendment.

| Run | Result |
| --- | --- |
| `test_platctl` (MSVC 6.0, x86) | 32 checks, 0 failures. Removing the miniport's platform initialization or reverting any one of the five changed decisions gave one failure each in six separate staged copies. |
| `test_platp` (MSVC 6.0, x86) | 98 checks, 0 failures. Crossed the level answers with NT, VMM, a missing path and an NT-shaped path under the VMM selector. |
| `test_platp-amd64` (WDK 7.1) | 28 checks, 0 failures. The NT decisions matched the previous level-only decisions throughout the matrix even with no registry path. |
| `scripts/check-platform.ps1` | 382 C files, 33 listed executable uses. |

### CONFIGMG disable, enable, remove and rescan

The QEMU emulator readings on Windows 98 SE and ME used the same
level-publishing WKW120 supplement files as the [original fault runs](w95-wdm600-shared-page.md#windows-98-se-and-me-under-the-600-option).
The retained registry logs show `WdmApproximate=1` on 98 SE and
`WdmApproximate=2` on ME where the value was captured. The lane kit's
level-withholding supplement from rdc-winwdm `82c7f2169` was not used.

| Shared file | SHA-256 |
| --- | --- |
| `WKW120.VXD` | `a98442b41140bf20d28189e8a245b39e0cf9c9e9dfe6d24de90ecb49248ed23f` |
| `WKW120.SYS` | `cfa658fd52c37f35767a3ff6c290804406fab0cd5c2943dfd2e718b58ec5e790` |
| `WKW1209.SYS` | `41b215f058e63708be843391a93e1ee0b4a16a00d8d5d629bf906b0ac6e31f99` |
| `E0CM.EXE` | `e832b28145234f2f4d9c206a88bb2d9358724a08f6c33129b4f43d61b806256b` |

The old package was the base for all four cells. The rdc-usb-windows
part comprised the xHCI, connection manager, networking, PCI port
filter and EHCI drivers and their applicable INFs. The replaced
rdc-usb-function-drivers part comprised the storage and UAS drivers,
their IOS files, the bridge receipt and the staged class driver and
tool files under `USBDRV`. The changed rdc-usb-windows build read was
`c6b5ba857`. The function-drivers join fix was from `25a0c7ca`.

| Cell | rdc-usb-windows | Function drivers | 9x installer |
| --- | --- | --- | --- |
| A | changed | fixed | newer |
| B (control) | old | old | old |
| C | old | fixed | old |
| D | changed | old | newer |

A and D used the newer 9x installer and helpers to match their 0.1.6.0
`RDCUPFW.VXD`. B and C kept the old installer. The top-level
`SETUP.EXE` stayed the same (`0366278fc788e9871bfd12583076d6cffdcb16222c09bfcf4ffb831673edb638`
in the retained package inventories).

| File | Old SHA-256 | Changed or fixed SHA-256 |
| --- | --- | --- |
| `rdcuxhci.sys` | `30450fcec54d70aa9b9afa066bc2e80b32a307835cabe7ecc73e1d63ff6e8680` | `58cfae5024e4b1fc390e753a1656acd92b4ee7de9bacdf0f02f7084bdce21ccb` |
| `rdcumsc.sys` | `d6d5c6678d322ceaf4d6cd0aed6182bed80ca28203656711fc16137b3bb48ab3` | `096d68317884166f233bd9a3839361f5e11ce50c74d3b7d96d7e80d6df0447dd` |
| `tools/rdcuinst/RDCUINST.EXE` | `a7af45b7b2c1acd84902a21d0f1bf23c4cbf99ba5e518ad63d28d64516496df5` | `17b3eec0607b54700b289f73609564883d3ef87317b79d2d236d0525ae0b1299` |

| Job | Guest | Cell | Disable / enable / remove / rescan exits, or fault | `host.log` SHA-256 |
| --- | --- | --- | --- | --- |
| `fdjuw-98se-A3` | 98 SE | A | 0 / 0 / 0 / 0 | `47bde7ab67c20d55a3cc196da1c238dc4e88d90b91a60a31a72dcbb3762e31bb` |
| `fdjuw-98se-A4` | 98 SE | A | 0 / 0 / 0 / 0 | `ea25995fefac1e1001c5a27e1b75c08f6c1b05d94581d478e6ffbfe26a1d00d4` |
| `fdjuw-98se-B1` | 98 SE | B | 0E on disable at `0028:C00312EE` | `d8196f2ab08ffd58dbe6f9082c641dcac48522afca848362690588ede36d2519` |
| `fdjuw-98se-B2` | 98 SE | B | 0E on disable at `0028:C00312EE` | `e9e62d33bcac3d3fad9f6bde79c4b3e3d356ee826bb1e7dd1f1551689b4f4f9c` |
| `fdjuw-98se-C2` | 98 SE | C | 0 / 0 / 0 / 0 | `c26b831de18dc5ce6a43471bd593ad90f8c0e40563dae7b3dff472eeb3b0b659` |
| `fdjuw-98se-D2` | 98 SE | D | 0E on disable at `0028:C00312EE` | `721cd01b9b494cee0231cc5b2a9a304f82fcf3bd026f5e5802ef99722b8b9d9e` |
| `fdjuw-me-A2` | ME | A | 2 / 0 / 0 / 0 | `014255f8bb9d2940d921c6d2fcd18bee21a56068ca0593465b33c33636adecc6` |
| `fdjuw-me-A3` | ME | A | 2 / 0 / 0 / 0 | `db21d21a1bef28df132c3f2a130999d32692307a32a3fef15e1094665c30e6b9` |
| `fdjuw-me-B1` | ME | B | 2 / 0 / 0E on remove at `0028:C0030BA2` / not reached | `d1e144f157ea3acbf8d837170329619726d4e73894aa944e901c697e8d409a41` |
| `fdjuw-me-B2` | ME | B | 2 / 0 / 0E on remove at `0028:C0030BA2` / not reached | `af84ecee40f9628608cde66c92d85e4821ce3568eaaf1d87ad089e5c8a62f7e8` |
| `fdjuw-me-C2` | ME | C | 2 / 0 / 0 / 0 | `8fb285bceefed8e2866f71d70d8cf4bbfa5b25d6c5212d5e46a2bf66c8be56ce` |
| `fdjuw-me-D2` | ME | D | 2 / 0 / 0E on remove at `0028:C0030BA2` / not reached | `49377a0e849b8ecd5741331c38d43b5a3a7e2f1a6e4f3407ea5b806f46f2f074` |

The control B faulted at the original addresses on both guests, twice
each. The combined kit A passed disable, enable, remove and rescan on
both guests, twice each. C passed the same steps and D faulted exactly
as B. C and D were single readings on each guest. ME returned 2 (CR 40)
at disable, as in earlier non-faulting controls.

The function-drivers join fix carries the cure for these two faults.
The rdc-usb-windows change neither cures them nor is needed for them
in this rig. The later unplug-stick phase remains outside this result.
The baseline observations there were a VFAT/VMM exception on 98 SE and
a removed-volume warning about open files on ME. The rig had no
webcam, so the video worker's 9x end remains unread.

Task 2.12-R remains open. The CONFIGMG sequence did not directly read
NDIS 5 worker halt and removal, deferred upcalls, xHCI function PDO bus
information or USBDI version. Those raised-level readings and the rest
of the task's guest matrix are still owed.
