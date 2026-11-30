# The installer's staging of rdcuvdu: host tests and checks

Design record 0062, section 9 (questions 1701 to 1705): the installer stages rdc-usb-class-drivers' webcam driver `rdcuvdu.sys` with this repository's `src/wdm/class/rdcuvdu.inf` on Windows 98 SE, ME, 2000 and XP before SP2, x86, only where the INF folder has no `usbvideo.inf`. On 98 SE and ME the pair goes into the package copy that `DevicePath` names. On 2000 and XP it is staged from `CLASS` by the class drivers' third way and installed on the cameras present. A later run that finds `usbvideo.inf` takes it away again, and so does the uninstall.

## What was run

| What | Result |
|---|---|
| `tests/host/test_vid.c` with `rdcu_inst_vid.c`, in the runner's stage layout, gcc under WSL, `-std=c89 -Wall -Wextra -pedantic -Werror` | `test_vid: 94 checks, 0 failures` |
| The same suite against 14 altered copies of `rdcu_inst_vid.c`'s section 9 functions: `inst_vid_carried` (one file as both; an unread state as absent), `inst_vid_copied` (any way with the pair; the stage way without it), `inst_vid_file_is` (the INF alone; case kept; a prefix matching), `instVidIds` (one changed; one dropped), `inst_vid_plan_line` (no pair still said installed; half a pair said nothing; no pair said; written with no room; not ended when cut) | 14 of 14 fail: 13 by a failed check, one (an id dropped) by the suite stopping on the missing entry |
| `scripts/build-installer.ps1` (MSVC 6.0, WDK 7.1, Open Watcom 2) | exit 0: all ten programs built, each unit compiling on its own, warnings as errors |
| `tests/run-host-tests.ps1 -Rebuild` (MSVC 6.0, and WDK 7.1 for the amd64 suites) | exit 0: 103 suites, 167,448 checks, 0 failures |
| `scripts/check-imports.ps1` over the installer's programs | exit 0: 10 binaries within their lists |
| `scripts/arrival-installer/arrival.py check` | 126 files, 0 differences; the guard table 0 differences |
| `scripts/check-arrival-sha.ps1`, `scripts/check-lists.ps1`, `scripts/gather-fragments.py check` | each OK |
| `scripts/build-class.ps1` and `scripts/make-packages.ps1` | Parsed in the installer staging lane, which ran no whole build. The tracked suite, `tests/test-checks.ps1`, runs both scripts in scratch trees with fixtures. The class pin then, `fc06f70b`, held `scripts/build-video.ps1`. |

## What was not run

- The engine's part (`vid_read`'s reads of the INF folder, the record and the package; the 98 SE and ME copy's filter; the staging and binding; the removal of the cameras through `DIF_REMOVE`; the uninstall's order) is compiled, not run by a host suite.
- The installer staging lane did not build a package with the webcam pair. The current pin can supply the pair for packaging (design record 0062, section 9.1).
- Not read in a guest: no run of the installer on 98 SE, 2000 or XP with the pair, no `RDCUINST /selftest` with the webcam's plan line, and no camera. QEMU has no USB Video Class device model.
