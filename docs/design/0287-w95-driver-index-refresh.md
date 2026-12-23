# 0287. Windows 95: refresh the driver index after Setup's INF changes

Status: Refuted and withdrawn, by the maintainers' decision. The refresh was built, read in guests and taken out again: it does not cure the prompt, and the cause is unknown. Nothing of it ships. The manual steps in the [install guide](../using/install-winwdm.md#first-release-the-new-hardware-found-boxes) are the answer on the first release. Issue [0082](../issues/0082-w95-osr2-restart-driver-disk-prompts.md), the first release's part.

## What was seen

On the Windows 95 first release (4.00.950), after Setup's install and the
restart, Windows shows its four-choice New Hardware Found box for the
root hub ("USB 3 Root Hub (RDC)") and then for the USB drive. "Windows
default driver" is greyed in both: the device installer found no driver.
"Driver from disk" then asks for drive A:. The root hub matches
`rdcuxhcw.inf` by its hardware id (`USB\RDCUXHCI_ROOT_HUB`), and the INF
is in `INF\OTHER`, where Setup put it. The emulator readings
`uwr-uas-95rtm-r3` and `uwr-bulk-95rtm-r3` of the 0.2.0.0 kit show it.
Earlier [restart readings](../testing/w95-osr2-restart-prompts.md) showed
it in every variant, including the one with the INFs in `INF` and the
index files deleted. In the 0.2.0.0 readings `RDCUINST /yes` ended with
exit 3 (done, restart Windows): no Setup step was left.

The controller itself installs, because the helper names its INF
(`DI_ENUMSINGLEINF`). Its children are matched later by Windows' own
search, which reads the driver index (`INF\DRVIDX.BIN` and
`INF\DRVDATA.BIN`).

## Cause: unknown. The hypothesis tried

SETUPX adds an INF to the index when it installs from that INF itself.
Setup copies its INFs into `INF\OTHER` with plain file copies, so the
first release may never see them in its index. Windows 98 SE and ME have
the same need, which Setup already meets with the helper's index job
(Microsoft KB 324409, `DiBuildDriverIndex(FALSE)`; design record
[0146](0146-xhci98-uas-upgrade.md)). On Windows 95 the helper refused
that job. The Windows 95 DDK's `SETUPX.H` declares `DiBuildDriverIndex`
and `DiAddSingleInfToDrvIdx`. SETUPX of the first release and of OSR2
exports both (ordinals 412 and 413,
[win16-exports.csv](../gap-analysis/win16-exports.csv)). The helper
already imports ordinal 412.

The variant with the index files deleted left this open: whether the
first release rebuilds a missing index by itself was not known, and the
readings below do not say either.

## What was tried

`RDCUDI.EXE` ran the index job (`DiBuildDriverIndex(FALSE)`, no new import)
on Windows 95 as on 98 SE and ME. Setup's Windows 95 route asked for it
once after the install, on every way out once the run had put its INFs in
`INF\OTHER`, and once in the uninstall after its INF passes. A refresh not
done was a step left, with six sentences to say so.

All of it is taken out: the helper refuses the index job on Windows 95
again, and the calls, their host cases and the sentences are gone. Windows
98 SE and ME never changed and keep the job.

## Readings

QEMU, single readings. The four `a1` legs' kit is 0.2.0.0 with the tried
`RDCUINST.EXE` (SHA-256 `6016d1d3f6205b2e5363595c7d17e9c7457b4fd7f881cd70f26262b6113445f3`)
and `RDCUDI.EXE` (`02dddca56a4eba6b456cc81dd63cf6ee887aad4aadc2b872ad78781c0517d8fc`).

| Leg | Result |
|---|---|
| u95-uas-95rtm-a1, u95-bulk-95rtm-a1 (first release) | Setup: "Windows' driver index: updating ... updated", exit 3; the helper's result `indexed`. After the restart the New Hardware Found box still comes for the root hub. "Windows default driver" was not seen, only the disk choice's error for drive A:. The root hub was not started. The legs were stopped there: no drive was reached |
| u95-idx-95rtm-x3 (first release, UAS, a test build of the helper) | After the rebuild the helper also called `DiAddSingleInfToDrvIdx` for `rdcuxhcw.inf`, `rdcumscw.inf` and `rdcumsiw.inf` by full path (each returned 1), and for two other INFs by name and by relative path (each returned 519). At the next start, with the root hub's New Hardware Found box already open, Windows showed "Building driver information database" by itself, and the box asked again; the root hub was not started |
| u95-uas-95osr2-a1 (OSR2) | Every row passes, the unplug rows included, but the clean shutdown after the unplug |
| u95-bulk-95osr2-a1 (OSR2) | The same, and two rows ("storage device started", "LUN 0") that looked for NT host lines Windows 95 does not write; the rig now reads Windows 95's own |

The index files were read out of the guests' disks after the install, on
both `a1` first-release legs. `DRVIDX.BIN` and `DRVDATA.BIN` carry the
time of the helper's job, and both are byte for byte the files of the base
image before Setup (`8a28f90538b6fb239c9ff6cf0ed6adcf319d9ef84a6cd56d8f289a22a5eb6483`,
`f7834d042c7cc6ef8f0b2b919c81c2f964493a7683c7f7ec5c3464c6f7627f5e`). They
name none of this package's INFs, though all six were in `INF\OTHER`. So
in neither run did the refresh take the INFs into the index.

What this settles and what it does not:

- That the index lacks the INFs is read. That refreshing it with
  `DiBuildDriverIndex` cures the prompt is refuted.
- Adding single INFs did not cure it either in the one run. Whether the
  index Windows then searched held them was not read (the running guest's
  disk did not hold a whole copy of it), nor whether Windows built the
  index again before or after its search.
- Why the first release finds no driver is not known. The earlier variant
  with the INFs in `INF` and the index deleted showed the same box, which
  speaks against the folder alone.
- The failed clean shutdown on OSR2 is older than this record: the earlier
  runs show it, the control without an unplug and the control with the
  0.1.8.0 kit included.
