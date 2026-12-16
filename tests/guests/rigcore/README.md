# Opt-in guest rig library

Add `tests/guests` to the host import path and import from `rigcore`.
The lane owns the boot, log paths, OCR, evidence directory and guest I/O.
The host requires Python 3.10 or later. Use a dedicated event endpoint
for shutdown. Run `python -B -W error -I
tests/guests/rigcore/selftest.py` for the host-only suite.

- Use `boot.wait_ready` with a process, the bounded `boot.qmp_status` probe
  and a fresh serial or known-screen probe. A serial reader wrapped by
  `boot.ready_record` receives the remaining budget in seconds. Check
  the returned status.
- Use `dialogs.observe` with the lane's foreground detector or the 9x crop
  adapter. Feed the same observer to `wizard9x.Wizard.step` as its refresh
  callback. Pass the literal device name as the subject. Pass fresh radio
  observations for the search choice and updated driver pages.
  `manual_selected` means the list or specify-location radio is selected.
  The search configuration callback verifies the configured source and
  leaves Next to the wizard. A path setter verifies focus and entered text
  before committing the field. Pass `confirm_accepted` to
  `write_focused_path` to check the expected guest state after Enter.
  Keep the evidence from unrecognized, foreign and stuck pages.
  An accepted restart sets `restart_pending`. Finish and
  verify the required reboot before returning a clean first-boot receipt.
  For `keyed_close`, supply a callback that verifies the dialog is gone in
  the new frame. To handle a close to a bare desktop, have the detector
  return `("Desktop", None)` after a desktop template match. Check the
  frame in the callback, since a window can also be titled Desktop.
  XP signing options also require confirmation of the selected Ignore
  radio. Use `dialogs.xp_fnh_key` for a key selected for
  the observed Found New Hardware page. On DEFERRED, wait for New
  Connection Wizard to leave the foreground and observe the hardware
  page again before choosing the next key.
- Use `dialogs.open_run(guest, grab, press)` on 98 SE, ME and XP.
  The call returns a verified Run window or None. For a Ctrl+Esc fallback,
  pass `start_menu(frame)` that verifies the active Start menu and its Run
  accelerator R. Pass `console=True` for the 98 SE poller desktop variant
  and have the callbacks use the selected console and keyboard layout.
  Send each later key or character through
  `dialogs.run_input(guest, grab, send, value)` and stop on False. The
  SweetLow 98se-sl profile requires its own adopted template (record 0184).
- Use `volprobe.probe_volumes` with the guest drive bitmap and independently
  observed readiness for removable disks and CD drives. Fixed and RAM
  disks are included. Remote drives and A: and B: are skipped. Pass an
  `errors` dictionary to collect individual drive query and probe errors.
  Use `gate.install_gate` before counting a workload.
- Use one `judge.helper_reader` and one `judge.StallJudge` per boot. Choose
  the configured helper transport, start the reader before consuming
  receipts, and poll even during quiet phases. A terminal disposition stops
  the workload. Preserve the archive and attach available forensic evidence
  using `diagnose`. End measurement by changing the active callback to
  false when the judge dispatches the lane's end marker.
  Confirm shutdown and close the reader after the VM closes the logs.
- Use `result.verify_helper` to verify the staged E0HELP artifact against
  the current `pins.json` hash, `6997cc438f4a3b484c64a92d85576e2eb092344ba2adfc0d8d6da7a53bce873f`.
  `judge.helper_receipt_status` reads setup logs and reports CURRENT or
  OLD for a recognized receipt. TREELEG status records reach the judge's
  receipt callback and the heartbeat counters still use heartbeat records.
  Use `result.verify_run`
  with a lane's package and measured driver pins, then publish the versioned
  result with `result.write_result`. Paths in the evidence list are relative
  to the run directory by convention. The caller supplies evidence of which
  drivers loaded. Record the gate decision as install and the shutdown
  observation as shutdown using their dataclass fields. Schema 2 requires
  a clean host exit and a guest-shutdown event for PASS. Pass the completed
  `StallJudge` as `judge=` to `write_result` and include its receipt
  archive in the evidence list. PASS and FAIL require a satisfied install
  gate. A rig that could not measure any drivers can record an empty
  driver inventory with RIG or INCOMPLETE.

A checked install only admits a leg to measurement. For a measured leg with
a stall episode, the step can carry STALL-RECOVERED while the run is FAIL.
The templates index lists the available screen fingerprints.


## Power-off stall rerun and snapshot resume

`rerun.py` (roadmap task 11.59) reads a finished Windows ME leg and says
whether its only failure is the power-off stall of issue 0074, by the register
signature the issue records; the gates' `run` mode uses it to rerun such a leg
once and keep both runs (see [the gate README](../gate/README.md)). `resume.py`
(task 11.61) is the snapshot store of the resume model: after a boot, with its
QEMU gone, a cold copy of the leg's working folder and the rig's own state is
kept with a fingerprint of the leg's inputs; a later run restores it and goes on
with the next boot. The upgrade rig uses it (see
[its README](../upgrade/x98/README.md)). Their tests are `test_resume.py` and
the gate tests.

## Snapshot cache

Select a cache with `SnapshotCache(root, os_image=...)` or set
`RDCU_SNAPSHOT_ROOT` when using the default constructor. The CLI accepts
`--root`. Full path remains the default for `ensure_base`. For an opted-in
leg, supply the complete portable build inputs. Set `builder_sha256` and
`wizard_sha256` to measured content hashes of the lane's build recipe
and wizard scripts, including any external dependencies they read. Use
`guest_hardware` for the emulator build and guest configuration. Bind
each nonsecret product-key slot to one key and assign a new slot when the
key changes. Keep secrets out of arguments, option names and values.
The conservative format check can also reject labels that resemble keys.
The base itself contains the installed guest and may retain key material.

The cache adds hashes of the normalized backing path, library and shared
source files, templates, complete pin manifest and image executable.
The repository text hashes use LF normalization. Set `e0help_pin` from
`pins.current_helper_pin()` and supply the measured `guest_helper_sha256`
for the guest payload. New bases and overlays require the current pin.
`cache_key(cache.bind_inputs(inputs))` computes the key in advance.
The CLI `key` command accepts a complete saved `key.json`. Old key
schemas are ineligible for reuse and their live backing remains protected.
Base and OS hashes are checked by default. `full_verify=False` opts into an
interval-based check with size, header and timestamp checks between full
hashes. Every new base gets a full OS recheck and full post-publish check.
Files are flushed before publication. Directory metadata is synced where
the host standard library supports it.

The budget is the sum of logical file lengths of regular `base.qcow2`
files in published entries. It excludes the OS image, build staging,
metadata, evidence and leg overlays. The cache reserves one base allowance
before building and checks its actual length before publishing. The lane
owns free-space limits for transient builds and growing overlays. Keep each
leg at its original cache path and remove its disk when done. An unregistered
leg protects entries from pruning until the disk is accounted for or removed.
A stale unreadable ref is discarded when all leg disks are accounted for.
A path-only reference from an earlier cache preserves all bases while its
disk is present because it cannot identify a replacement disk.
If a live leg or inaccessible base blocks eviction, `prune` reports
`within_budget=False` and a hit or a build that would exceed its allowance
raises an error.

## Cold and snapshot shakedown

Use [leg_shake.py](leg_shake.py) as the worked example for a cold install
and a measured start from the powered-off base. See the XP and Windows
98 SE emulator readings, inputs and timings in the
[shakedown record](../../../docs/testing/rigcore-shakedown.md).

## Shakedown archive replay

Run `python -B -I tests/guests/rigcore/leg_shake_replay.py ARCHIVE_ROOT MANIFEST`
on a host with the Windows 98 SE shakedown evidence. The JSON manifest
pins each input by SHA-256, pairs full frames with recorded title and
OCR transcripts, and lists the expected keys and decisions in route
order. See the shakedown evidence directory for its manifest. Keep
captured guest files in the evidence directory.

The replay uses the adapter's readiness, receipt and wizard code.
It substitutes the guest I/O, checks the expected key sequence and
ends the cold route at the live binding boundary. A route can use
identified auxiliary frames to bridge an incomplete capture.

## Known dialogs, the replay corpus, stuck legs, raw logs

- `catalogue.py` is the one list of the screens a leg may meet, per operating system: the idle desktop and each
  dialog with the key that answers it. Its templates are the pinned fingerprints of `screens.py`. `classify(screen,
  guest)` says `idle`, `known` (with the action), `boot` (a boot, logo or power-off screen), `blank` or `unknown`.
  `Watch(guest)` stops a leg when a dialog the catalogue does not know stays on the screen, or when the same
  unknown screen stays for three looks: the verdict is "unknown dialog" and the leg exits 87 after
  `stop_leg` has kept the screenshot and written `unknown-dialog.json`. Call it only where a desktop or a known
  dialog is expected (after the logon), not during a boot or Setup's own screens. A new dialog is added to the
  catalogue (an entry naming its template) and to the corpus together.
- `corpus.py` is the screenshot replay corpus: every kept failing screen with what the rig must say about it
  (`corpus/manifest.json`). `python -B -I corpus.py replay` must pass before a change to a rig, to `screens.py`
  or to the catalogue goes to a guest; `test_catalogue.py` runs it, and so does `tests/run-host-tests.ps1`.
  A screen that reads differently on purpose gets its record updated with `corpus.py update ID`. Set
  `RDC_RIG_CORPUS_INBOX` to a folder and `stop_leg` also leaves each failing screen there, for `corpus.py inbox DIR`
  to list and `corpus.py add` to keep.
- `stuckwatch.py` (with `stuck.py`) is the watcher a wrapper starts beside QEMU: no screen change and no progress
  marker (the sizes and times of the `--progress` files) for `--minutes` stops the leg with `stuck-screen.png`,
  `stuck-registers.txt` and `stuck.json` (exit 88). `--catalogue GUEST` adds the unknown-dialog stop. `--minutes`
  must be longer than the longest quiet phase the leg legitimately has.
- `rawlog.py` seals a leg's raw logs in `RAW.sha256` and records each verdict in `JUDGED.jsonl` with the seal's
  hash, so a re-judged verdict names the raw logs it rests on. A re-judge calls `require_raw` and refuses to run
  when the logs are missing or changed.

- `sfr.py` reads the start-failure record, `RdcUsbStartFailure` (design record 0261), from rdcudev's driver-key dump and from a regedit export, and checks it field by field against the test build's failed start and the cleared record; `test_sfr.py` holds it (`python -B -I test_sfr.py`).
