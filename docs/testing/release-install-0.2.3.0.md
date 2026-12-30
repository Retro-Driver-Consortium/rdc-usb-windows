# Release 0.2.3.0 install legs

Archive `rdc-usb-windows-0.2.3.0.zip`, SHA-256 `db773acb6186268008d25e241077730709f08c7d8e93a9d0bd11c94bc2a75e12`. Windows commit `2d1bb6d6f0689b72237548b90c9e62797c7ffb51`. Every reading in this record installed this signed archive in a QEMU guest. The raw captures stay with the run records.

## Rows on the signed download

| Suite | Legs | Result |
|---|---|---|
| install | me, me-uas, 2000sp4, 2000sp4-uas, vista-x86, xp-x64, xp-x64-uas, 7-x64, 81-x64, 10-x64 | 9 PASS; me passed in 4 of 10 runs, see below |
| upgrade over 0.2.2.0 | 98se-upg, 7x64-uas | 2 PASS |
| upgrade over xHCI98 | x98-7x64-present, x98-7x64-late, x98-7x64-present-nostreams, x98-7x64-present-rbfail, x98-7x64-present-uasredo, x98-10x64-present, x98-10x64-late | 7 PASS |

Two install rows needed more than one run.

- **xp-x64.** In the first run Setup stopped before it changed anything (exit 4): Windows' own New Hardware wizard for the USB controller was still open, because the rig had answered two of its pages and left it at "could not find the software". The keyboard and stick checks failed with it. The second run passed.
- **me.** The first four runs of the row: one stood still in its third start, two passed, one stopped after a stick was pulled during a large copy. So the row was then run six times with the signed 0.2.2.0 download and six more times with this one, side by side on the same PC with the same rig:

| | 0.2.2.0, 6 runs | 0.2.3.0, 6 runs | 0.2.3.0, all 10 runs |
|---|---:|---:|---:|
| Passed | 3 | 2 | 4 |
| Stood still at the first start, before Setup ran | 1 | 1 | 1 |
| Stood still at a later start, drivers installed | 0 | 2 | 3 |
| Stopped after the pull during a copy | 2 | 1 | 2 |

Four of the twelve runs, two with each release, also met the known stall at a shutdown (issue [0074](../issues/0074-me-post-install-power-off-hang.md)). The rig switched the guest off and went on, so they are counted by how they ended.

- **Standstill at a start.** The desktop comes up, then the clock stops; the processor goes round in Windows' own system code. The picture is the same with and without this project's drivers, and in one of the two starts without them the code addresses are too. Counted by starts: before Setup 2 of 16, with 0.2.3.0 installed 3 of 22, with 0.2.2.0 installed 0 of 11. These numbers are too small to tell whether 0.2.3.0 makes it more frequent. The cause is not established. Issue 0074 has more.
- **Pull during a copy.** The row pulls the stick on purpose. This is the known limit of issue [0076](../issues/0076-me-unsafe-removal-hang-pull-during-copy.md). In both runs with 0.2.2.0 Windows waited at its message "The volume that was removed had open files on it", for a key that the rig did not press.

## Rows on the build before it

The other upgrade rows and the stress rows, 34 in all, ran on unsigned builds of the same drivers: [0.2.3.0 builds and rows](release-0.2.3.0-builds-and-rows.md).

The files of the signed download were compared with those builds. Against the final build, all 175 files both have are equal, or equal once link times and checksums are left out, except the x64 files that the signing changed (`rdcuxhci.sys`, `rdcucm.sys`, `rdcunet.sys`, `rdcunet6.sys`), `SHA256.TXT` and `RDCUQUAL.EXE` (its build time). Against the candidate, the differences that record lists come on top. The drivers for 32-bit Windows differ in link times and checksums only in all three.
