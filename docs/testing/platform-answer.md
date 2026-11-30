# The platform answer and its check, on the build host

What was run for design record 0025 (task 2.12), on the build host: no guest, no machine, no emulator.

| Run | Result |
|---|---|
| `tests/run-host-tests.ps1`, `test_plat` (MSVC 6.0, x86) | 37 checks, 0 failures |
| the same, `test_plat-amd64` (WDK 7.1) | 32 checks, 0 failures |
| `scripts/check-platform.ps1` | 257 C files, 87 uses, each listed |
| `tests/test-checks.ps1` | all 251 cases passed, the platform check's among them |
| `scripts/build-wdm.ps1`, x86 release | `rdcuxhci.sys`, `rdcuhlpr.sys` and `rdcucm.sys` built, as before |

The altered copies of `rdcuplat.c` and its first driver, the test set's `uac1`, are read in rdc-usb-class-drivers (`docs/testing/platform-answer.md` there), on the same bytes.

**Not read:** any system; no image of this repository builds `rdcuplat.c` yet.
