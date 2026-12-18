# Owned INF refresh and finisher node cleanup

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

[Design record 0269](../design/0269-installer-owned-inf-and-finisher-cleanup.md)
covers [issue 0100](../issues/0100-w98me-upgrade-keeps-previous-owned-inf.md)
and [issue 0101](../issues/0101-legacy-rdcufin-residue-after-uninstall.md).

- `test_ext_eng`, staged with `stage_ext_routes.py` and built with
  32-bit GCC under WSL, passed 13322 checks. The older owned INF went to
  the helper by the package short path, both with a queued image and
  with a current image. With RETROD~2.INF free and RETROD~4.INF bound,
  the fixture's helper left the binding at RETROD~5.INF. The route
  issued no raw INF copy or move. Identical, foreign and unverified
  INFs started no job. The fixture covers stale receipts, uninstall
  cleanup, loss of ownership after journaling, a failed image queue,
  and helper failure or unavailability with the image still queued
  and restart still required. The finisher fixture covers late,
  absent, unremovable and still-present nodes without real delays.
  Two serial adapters sharing RETROD~4.INF both refreshed to
  RETROD~5.INF. The fixture also covered a later scan with a moved
  alias, a foreign replacement at the long path, and a current binding
  that clears its receipt without another helper job or restart.
  Removing the job-time NTMPDriver match produced two failures,
  including the assertion that no helper job runs. Removing the
  unticked-row cleanup produced one failure for the uncleared receipt.
  The restored checks passed. Cases requiring the function-driver
  checkout were skipped.
- Issue 0102, Windows XP installer host fixtures, using 32-bit GCC under
  WSL. The older owned MIDI binding moved to the new INF. Setup read
  it back, retired the old OEM INF and its receipt, and returned exit 3
  with a restart due. A foreign or newer binding stayed in place with
  a step owed. An RDC INF without ownership evidence stayed in place.
  A Newdev failure reported the INF and left the old binding and the
  step owed. When a foreign peer shared the hardware ID as a compatible
  ID, Setup used the instance-specific install and left the peer alone.
  The original engine failed 16 of 13384 checks, including exit 4
  where the fixture expected exit 3. The updated engine passed 13470
  checks. Bypassing the ownership gate for the added
  rows caused two failures in 13417 checks. The fixture saw a Newdev
  call and a changed binding for the unverified INF. Restoring the gate
  restored the passing result. Cases requiring the function-driver
  checkout were skipped.
- Issue 0102, manual NT INF refresh host fixtures, using 32-bit GCC
  under WSL. Newdev's ERROR_NO_DRIVER_SELECTED led to a single-INF
  class list, and the XP manual-only models section took the same
  route directly. Both cases selected the RDC by-hand ID, read back
  the new binding, retired the old OEM copy and receipt, and returned
  exit 3 with a restart due. A generic-only INF and a by-hand node
  with a foreign provider selected no driver. A foreign old binding
  opened no class list. An install failure logged SetupAPI error
  0x00000005 before releasing the lists. Those failures and a missing
  new binding on readback left the old receipt and a step owed.
  The previous refresh code failed 17 of 13664 checks. Removing the
  by-hand ID comparison selected the generic class node and failed
  16 of 13761 checks. With the comparison restored, test_ext_eng
  passed 13756 checks. Cases requiring the function-driver checkout
  were skipped. The final build read exit 3 and passed in two of two
  `xp-upg` readings (Windows XP SP3, WHPX, emulator). The earlier
  build read exit 4 in two of two readings because its update route
  could not select the by-hand MIDI model. The by-hand fallback was
  added after those readings.
- Follow-up `test_ext_eng` fixtures, using 32-bit GCC under WSL,
  failed 32 of 13934 checks against `879cacdf6` and passed all 13995
  checks with the fixes. A failed 98/Me helper refresh left a step
  owed and preserved the queued image and restart request. A current
  SYS kept its verified image result even when the helper failed.
  A saved alias with a readable NTMPDriver or InfSection mismatch
  cleared the receipt, and an unreadable section left it in place.
  The NT fixtures checked the INF name in the unreadable-binding
  log, a per-instance by-hand refresh with a foreign peer or no
  hardware ID, the separate class-node flag on XP and its absence
  on Windows 2000, and the ranked XP webcam offer on rerun.
  Cases requiring the function-driver checkout were skipped.
- `test_ehcistage`, using the installer routes staged with
  `stage_ehci_routes.py` and built with 32-bit GCC under WSL,
  passed 297 checks. The settle stub observed 600000 ms for the
  finisher service and 60000 ms for Setup and the hand-started finisher.
- `test_unj`, built with x86 MinGW GCC and run on Windows, passed
  1903 checks. The adapter picked an immediate or waiting cleanup
  callback as appropriate, and ran a single immediate cleanup after
  dispatch if the service waited for the node or gave up. The journal
  checks cover the order of service retirement, node cleanup and
  image deletion.
- The Windows journal adapter and finisher passed x86 and amd64
  MinGW syntax checks.
- The upgrade rig host suites passed 99 native and 96 x98 tests.
  The Pico fixtures require the final snapshot after the wizard wait
  and verify the Ports binding using the exported InfPath, the DIR
  listings and the candidate bytes after accounting for SETUPX's
  source path in SERINF.INF. They reject
  a different INF path, a bare alias shadowed in the main INF directory
  and previous INF bytes. Missing exports, listings or INF bytes leave
  the reading incomplete. The recipe uses the existing exec and save
  verbs of the prebuilt probe.
  The 9x installer stages media INFs with a projected source path:
  SETUPX adds the media path to the source-disk line, so the judge
  removes that one path before it compares the installed INF with the
  archive; any other byte difference still fails.
- Guest readings (Windows 98 SE, Windows 2000 and Windows XP,
  emulator, each run single, on the final commit's test-signed
  rehearsal build over the release 0.1.7.0 download unless stated):
  - `98se-upg`: passed twice, every required check included. The log
    shows a helper job for each of the gamepad, MIDI and serial rows
    ending in verdict 1.
  - `98se-upg` over a copy of that download whose serial INF lacks the
    Pico model (`tests/guests/upgrade/make_newmodel_previous.py`), with
    the Pico serial device plugged after the update: `new-model-binds`
    passed in two readings of the final gate (the Pico's MI_00 child
    started and bound to `rdcuser`, its Ports `InfPath` named the
    refreshed INF in `INF\OTHER`, and that file matched the candidate
    INF apart from the media path SETUPX adds). Earlier builds of the
    gate failed three times on a wrong judge and read time. One reading
    of the final build ended with the Setup window blank and no log
    (the probe's exec returned 999) and is unexplained; two further
    readings of earlier builds ended in a Windows fatal exception 0E in
    the candidate Setup, also unexplained.
  - `xp-upg` (Windows XP SP3, WHPX, emulator): read exit 3 and passed
    in two of two readings on the final build, including
    `previous-installed` and `candidate-setup-exit`. The earlier
    build read exit 4 in two of two readings. It refreshed CDC and
    gamepad but could not select the by-hand MIDI model (Newdev error
    0xE0000203). The by-hand fallback was added after those readings.
  - `x98-2000-present`: `uninstall` passed with no residue in all
    eleven emulator readings on builds with the ten-minute wait (six
    on the commit before the helper-route change, four on a later
    build, and one on the final build). Before that wait, two of four
    readings failed with `rdcufin` and `rdcusb` left.
  - `x98-2000-giveup` (the optional leg that starts the finisher while
    a Found New Hardware wizard is unanswered, by delaying the service
    through a disabled dependency so its identity check holds):
    passed in two of two readings: the finisher gave up after its
    ten-minute wait ("removal incomplete, will retry at the next
    start"), removed its legacy node and the registry key was absent,
    the journal and service stayed; after the wizard was answered and
    Windows restarted, the retry finished with no residue. Earlier
    builds of the leg did not reach the give-up: with the service
    started by hand and the wizard unanswered, it completed inside the
    wait; with the start type changed it ended at the identity check.
    Commit `7e093487f` cites record 0271 in error. Design record 0269
    and `tests/guests/upgrade/x98/README.md` describe the give-up leg.
  - Windows 98 SE has no uninstall finisher, so the give-up path is
    read on Windows 2000 only.
  - Readings on the head commit 480e17700 (test-signed rehearsal build,
    release 0.1.7.0 download as the previous package, one run each):
    `xp-upg` passed (Windows XP SP3, WHPX) and `98se-upg` passed. The
    earlier readings above were taken on builds up to 879cacdf6; the
    commits after it changed the NT 5 update route, the 98/Me
    refresh-failure handling and the video offer, which these two
    readings cover.
