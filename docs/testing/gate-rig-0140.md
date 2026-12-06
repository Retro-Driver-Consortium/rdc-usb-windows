# Release gate rig follow-ups of 0.1.3.0: readings

Roadmap tasks 11.58 to 11.61. This record says what was run and what was observed. Every guest reading is a single emulator reading. The follow-ups are those of the 0.1.3.0 release gate's accepted exceptions (the gate's two rig limits and the install leg's stall): the XP base that logs on by itself, a rerun for the Windows ME power-off stall, the `test_bootflow` mock handles and the snapshot resume.

## 11.58, why the XP base logs on although AutoAdminLogon is 0

The XP base (`winxp-base.qcow2`) has one visible local account, `test`, with a blank password. Its Winlogon key holds `AutoAdminLogon` 1, `DefaultUserName` `test` and an empty `DefaultPassword`, with the Welcome screen (`LogonType` 1).

Reading (single, XP SP3, WHPX, the xp seed overlay, the 0.1.3.0 package; scratch rig `logondiag` over the upgrade rig's `Reading`):

| Step | What was read |
|---|---|
| Boot 1, the helper runs after the base's own logon | `reg query` of the Winlogon key: `AutoAdminLogon` 1. `NOSHIFT.REG` imported (exit 0); the key again: `AutoAdminLogon` 0. The user of the helper's shell: `test`. |
| Boot 2, idle, Shift held for 120 s | The desktop came up and the helper ran (5 helper lines, an XP "Found New Hardware" wizard on the desktop). `AutoAdminLogon` was 0. Shift changed nothing. |
| Boot 3, normal | `AutoAdminLogon` still 0, the user `test` logged on. |

So neither Shift nor `AutoAdminLogon` stops this base: XP's Welcome screen logs a sole blank-password account on without a click. With a second local account (`net user rdcnolg /add`) added at the boot before, the same idle start (480 s, Shift held) stopped at the Welcome screen, with two tiles (`rdcnolg` and `test`) and "To begin, click your user name", and no helper line (helper lines 0, shift errors 0). The restore task (SYSTEM, at start, 400 s after) put `AutoAdminLogon` back to 1 during that start; the next normal start logged `test` on by `AutoAdminLogon` and the helper ran; the evidence start deleted the task and the account (the user list was `Administrator`, `Guest`, `HelpAssistant`, `SUPPORT_...` and `test` again).

The fix is in the upgrade rig (`tests/guests/upgrade/x98/run_leg.py`): the `xp-single-nologon` leg adds the account at its last boot (`NOLGUSR.TXT`), and the evidence start deletes it with the task (`NOLGUSD.TXT`, `NOLGDEL.TXT`); each must exit 0 or the leg stops. `single_run.py`'s NOT READ text for a logon at the idle start no longer says Shift fails. Host: `x98/test_rig.py` checks the five commands, their order and the idle start's length against the restore delay.

xHCI98: its XP guests boot unattended from a `winxp-clean-autologon` snapshot (`AutoAdminLogon` 1, user `test`, empty password; its `docs/contributing/build-and-test.md`) and none of its legs needs the logon screen, so it has no equivalent.

## 11.59, rerun after a Windows ME power-off stall

`tests/guests/rigcore/rerun.py` and `gate.py run` mode (`tests/guests/gate/README.md`). A leg is rerun once when its guest is Windows ME, its verdict is INCOMPLETE with the queue job failed and exit 4, no check is False, no flake is recorded, the judge's reason and the rig's own error are the same "<boot>: Windows did not shut down cleanly", the rig's receipt records that boot as a hang with no QEMU exit and no other boot with an error, and every register dump of that boot shows the signature of [issue 0074](../issues/0074-me-post-install-power-off-hang.md) (EBX `c2920074`, ring 0, not halted, EIP in `c0000000` to `c00fffff` and in `c0013000` to `c0013fff` at one sample at least; the stock prime stall of the 0.1.3.0 round and its late-pnp stall both match). The rerun is a second round `<round>-r2` of those legs only: new queue jobs and stages, so a fresh overlay, with the same inputs (checked before and after staging, before anything is queued). Both runs stay in `verdict.json` (`attempts`, `first_evidence`, `reruns`); a second stall makes the leg FAIL.

Host: `tests/guests/gate/test_gate.py` (45 cases; 13 stall evidence folders, the rerun with a pass, with a second stall, without the signature, for another guest, with a changed candidate, with a changed input between planning and staging, with a place override for another leg, collecting again, a rerun receipt of another round, a first run that no longer qualifies; 23 altered copies of `gate.py` and `rerun.py`, each caught). Guest: none; the stall is a rare Windows event and the evidence folders are copies of the 0.1.3.0 round's register dumps. A gate leg never resumes from a snapshot (`x98_bridge.py` drops the resume variables), so a rerun starts from the base.

xHCI98: it treated such stalls as Windows ME guest conditions (its run 36) and had no automatic rerun.

## 11.60, the `test_bootflow` mock handles

`test_bootflow` (and `test_bootlaunch`, `test_boot9x`, built from the same source) used the values 11 to 20 for its fake volume, disk, console, token, module, key, lock and driver-host handles. Real handles are multiples of 4, so a real handle that the test's own lock file or search call received (12, 16 or 20) could equal a mock and be taken for it, now and then. The mocks are now odd values (`0x7A01` to `0x7A13`), which no real handle can equal, and `checkMockHandlesApart` checks that each mock's low bits are not zero and that 64 real handles equal none of them. Host: `test_bootflow` 1121 checks, `test_bootflow-amd64` 740, `test_bootlaunch` 51, `test_boot9x` 544, 0 failures; with one mock set back to 12 the new check fails.

## 11.61, snapshot resume in the gate rigs

`tests/guests/rigcore/resume.py` is the shared store (the ww51 rig's model: a cold copy of the working folder after a boot, with the rig's state and a fingerprint of the inputs, hashed at the save and the restore); the upgrade rig (`x98/run_leg.py`, `x98leg.ps1`) uses it for its main-sequence boots (`tests/guests/upgrade/x98/README.md`, "Snapshot resume"). Host: `rigcore/test_resume.py` (14 cases) and `x98/test_rig.py` (class `SnapshotResume` and the wrapper preview), also run by `tests/run-host-tests.ps1`.

Guest readings (single, XP SP3 on WHPX, the xp seed overlay, package `rdc-usb-windows-0.1.3.0.zip` SHA-256 `819626b9bc52cc23d29c76fc2a9e19ef1c53068de3f91bbfaa627843b748c5de`, its SETUP.EXE `0a5950d3774b1626371fc6a7f2ffca9a187f9947895f1732b0f34de81da24015`, `winxp-base.qcow2` SHA-256 `533887683b6f368cfb6fe5a198b305a6d709ec97f5d3e524ccdffbab01ad236d`; the rig at the branch head), all through guestq on the local machine (the snapshots are on that machine):

| Job | What | Result |
|---|---|---|
| `rig14-nologon-A-r2` | `xp-single-nologon` from the start with `--snap-dir` (11.58 and the save half of 11.61) | exit 0, 2474 s. All eleven checks PASS, among them `single-run`: "closed at resume2, result 'No part of this package was found. Removal complete.'; closed with no logon at all" (helper lines 0, shift errors 0, the finishing service ran at the idle start, 11:46:37 in its log). Snapshots kept after `pnp`, `source`, `setup`, `F1`, `F2`, `final` (the newest three stay: `F1`, `F2`, `final`). |
| `rig14-nologon-B` | the same leg resumed from the `final` snapshot of job A (11.61) | exit 0, 1368 s against the 2474 s of a full run. Result `resumed_from` stage `final`, snapshot `006-final`, boots kept `pnp source setup F1 F2 final` (logged "kept from the resumed snapshot, not run again"); then `resume1` (idle), `resume2`, `uninstalled` were run; the same eleven checks PASS. |
| `rig14-nologon-C` | the same resume again, with the idle start's early look added | exit 0, 1506 s, the same eleven checks PASS. `resume1-logon-screen-early.png` (150 s into the idle start) is the Welcome screen with the two accounts and "To begin, click your user name"; helper lines 0. The look at the end of the idle start (`resume1-logon-screen.png`, 705 s) shows the Windows XP boot logo on a black screen in jobs A, B and C: the guest was starting again by then (the finishing service ran at the first minute of the start and the leg goes on to a second start); the early look is the one that shows the logon screen. |

The scratch reading that found the cause (`logondiag`, section 11.58) used the same base, seed and package.

Jobs B and C resumed from snapshots whose fingerprint did not yet carry the leg's definition and a schema number (added after, with the restore checks that follow the reviews); the host cases cover those inputs.

## Host suites

`tests/run-host-tests.ps1` on the branch head (rebased onto 0.1.4.0 at its build-bootconv fix), MSVC 6 and WDK 7.1 set, without a function-driver checkout: exit 0, 181 suites OK, 6 cases skipped (the function-driver pins: no `-ClassDir`). The guest rig self-tests it runs: `tests/guests/gate/test_gate.py` 45 cases, `stress/test_stress.py` 134, `upgrade/test_upgrade.py` 85, `upgrade/x98/test_rig.py` 96, `rigcore/test_resume.py` 14, with the others of the list. The host-only readings of 11.59 and 11.61 (altered copies of `gate.py`, `rerun.py` caught by `test_gate.py`) are in the sections above.
