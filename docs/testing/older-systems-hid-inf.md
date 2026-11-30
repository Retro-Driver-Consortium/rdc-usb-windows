# The HID minidriver's INF for the older systems

Readings of design record 0053, section 10 (roadmap task 25.5, begun; questions 1206 to 1210): `src/wdm/class/rdcuhdu.inf`, the INF of rdc-usb-class-drivers' HID minidriver `rdcuhdu.sys` for Windows 95 and NT 3.1 to 4.0 under rdc-winwdm; `scripts/check-wwinf.ps1`, which holds it to question 1108's form; and `scripts/build-class.ps1`'s step that builds the image and puts the INF beside it in `out\class\hidmini`. Build-host readings only. Not read in a guest: what Windows 95's setup and `HOSTCTL` do with the INF are guest readings, listed as jobs of the shared guest queue and not run.

## What was run

- **This repository:** branch `wt/hidinf` at `61a28ce6` (the INF, the check, its cases and the build step), and `169090a3` for the pinned-commit run below (one change to the build step: git's message for a path the pinned commit lacks no longer stops it).
- **rdc-usb-class-drivers:** `70c9d81` (`wt/clsnext24`, where the minidriver is) and `334f105` (`src/wdm/class.commit`, which has no minidriver).
- **rdc-usb-core:** `ff006f8`, the commit rdc-usb-class-drivers' `scripts/core.commit` names, for `rdcutypes.h`.
- **Where:** a second build host with MSVC 6.0, the Windows 2000 DDK and the Windows 98 DDK's libraries, each script as its own run; and the build host itself for the INF check and the settings check.

## The INF check

`scripts/check-wwinf.ps1`, exit 0, on the second host (its log) and on the build host (console output, not kept as a log): `OK: older systems' INF check: 1 INF(s): rdcuhdu.inf (rdcuhdu.sys)`.

`tests/test-checks.ps1` at `61a28ce6`, exit 0: `All 354 cases passed`; again at `6ba161a9`, after the check's fixes (values read as a list, an `.NTx86.Services` section refused) and four cases more, exit 0: `All 362 cases passed`, the INF check passing the repository's INF there too. 43 of them are the INF check's: no INF in the folder passes and says so; an INF of the form passes with its image named; each of 19 changes to that INF fails with its own message (a `*NTKERN` loader, a decorated models entry, a decorated models section, no `.NT` install section, an `.NTx86` section beside it, a service without the flag 0x2, a `ServiceBinary` of another file, an `NTMPDriver` of another file, a dated `DriverVer`, two files in `[SourceDisksFiles]`, an image name past 8.3, a PCI id in the models, a `DevLoader` written on NT, the image not copied on NT, a `$Windows NT$` signature, no `Class`, no `DriverVer`, two `DriverVer` lines, an `.NTx86.Services` section beside `.NT.Services`), each with a case that the text it changes is in the fixture; an INF name past 8.3 fails; `-Path` reads the file named alone; and the repository's `rdcuhdu.inf` passes.

`scripts/check-settings.ps1` on the build host, exit 0 (console output, not kept as a log): `214 settings, each written by its driver's installation file or listed as written by the driver itself, and documented`. The INF writes no setting of the minidriver's; it reads none (rdc-usb-class-drivers `src/basic/hid/rdcuhdmw.c` at `70c9d81` opens no registry key).

## The build step

- **At the pinned commit** (`-ClassDir` a checkout of `334f105`, at `169090a3`), exit 0: `uac1` built as before; `OK: older systems' INF check: 1 INF(s): rdcuhdu.inf (rdcuhdu.sys)`; `out\class\hidmini: not built: rdc-usb-class-drivers at 334f1052b558c3ea802310201378b3e73f8e13ed has no scripts\build-hidmini.ps1; the minidriver comes with the pin that brings it`; no `out\class\hidmini` left. Two earlier runs of this step did not get as far: at `61a28ce6`, with `-ClassDir` the checkout of `70c9d81`, it stopped before the minidriver step on the existing pin check (`rdc-usb-class-drivers is at 70c9d81..., whose files under src/test/audio, ... differ from those of 334f105...`, exit 1), which is that check working; and at `61a28ce6` with the checkout of `334f105`, its console showed git's message for the path the pinned commit lacks and exit 1 (that run's log was written over by the run above and not kept), the fault `169090a3` fixes.
- **At the minidriver's commit** (`src/wdm/class.commit` set to `70c9d81` in the second host's clone alone, not committed; `-ClassDir` a checkout of it; at `61a28ce6`, whose build path `169090a3` does not change), exit 0: `OK: out\class\hidmini: rdcuhdu.sys, its import list and rdcuhdu.inf, of rdc-usb-class-drivers at 70c9d81b6a1e79a86a327ba484149167b4bca94b`, the class build's own checks passing (`OK: import check: 1 binaries within their lists and both Windows 98 floors`). In `out\class\hidmini`: `rdcuhdu.sys` 46,944 bytes, SHA-256 `e27c75a73de452ded475b112d04e6e4a40442c722d37e9d617dd223c34fb270c`; `rdcuhdu.imports` 1,756 bytes; `rdcuhdu.inf` 3,109 bytes, its `DriverVer` stamped (the INF as at `61a28ce6`; `80d17975` changes its comments alone, and `scripts/check-wwinf.ps1` passes it there on the build host). A single build.
- **This repository's import check over the image:** `scripts/check-imports.ps1 -Path out\class\hidmini\rdcuhdu.sys`, exit 0: `33 imports, each in its list` (the class list `build-class.ps1` copied beside it).

## Not read

- Any guest: `HOSTCTL install` with the INF on NT 4.0 and NT 3.51, Windows 95's setup with it on OSR2 and the first release, the eight jobs that match rdc-usb-class-drivers' readings of the minidriver (the branch's `GUESTJOBS.txt`). Windows 95 with the USB supplement (question 1210).
- The whole build (`scripts/build.ps1`): `build-class.ps1` is one of its steps and was run alone.
- No package carries the INF or the image (question 1206).
