# Release 0.2.4.0 install legs

Archive `rdc-usb-windows-0.2.4.0.zip`, SHA-256 `c44325fd79a3bec4659b9fec8752db9d5192ee8847d0b6128da2b0a47873b86e`. The source is the Git trees named in [releases/README.md](../../releases/README.md). All readings are QEMU guests. The raw captures stay with the run records.

A first signed package of 0.2.4.0 was not released: a crash in its USB 3 driver was found in these rows and fixed (issue [0140](../issues/0140-xhci-descriptor-read-blue-screen-d1.md)). Below it is called the first package. The release differs from it in one function of `rdcuxhci.sys`, the readme and build times; see "The files".

## Rows on the signed download

| Suite | Legs | Result |
|---|---|---|
| install | xp-x64, 7-x64, 81-x64, 10-x64 (Windows' own USB 3 driver kept) | 4 PASS |
| upgrade over 0.2.3.0 | 7x64-uas | PASS |
| upgrade over xHCI98 | x98-10x64-present, x98-10x64-late | PASS, PASS; x98-10x64-late twice |
| Windows Setup with the F6 image | XP x64 (`rdc-usb-f6-xp-x64-0.2.4.0.img`), XP SP3 (`rdc-usb-f6-2kxp-x86-0.2.4.0.img`): the driver chosen, the USB disk in the list of partitions, the highlight moved with the USB keyboard | 2 PASS |
| starts under Driver Verifier's special pool | 10 x64, a hub and a keyboard | 24 of 24 good |

## Rows on the same files before they were signed

Every file these rows used has the same hash in the signed download: all 185 were compared; signing changed `SHA256.TXT` and four files and four catalogs in `nt-x64`, which no 32-bit system uses.

| Suite | Legs | Result |
|---|---|---|
| Setup with a box left out, again, all boxes, uninstall | Windows 95 RTM, 95 OSR2, NT 3.1, NT 4.0 | 4 PASS |
| upgrade over 0.2.3.0 | 98se-upg, me-upg, xp-upg | PASS, me-upg 6 of 6; xp-upg in the second run, the first ended with exit 4 because Windows was still installing drivers, with nothing changed; me-upg with the known stand at a power-off of 0.2.3.0, before the update, in each of its 6 runs |
| install | 2000sp4 | PASS |

## Rows on the first package

| Suite | Legs | Result |
|---|---|---|
| install | xp-x64, xp-x64-uas, 7-x64, 81-x64, 10-x64 | 5 PASS |
| install | me-uas | PASS |
| install | me | none of 5 runs complete, see below |
| install, the controller at 1016 GB | 10 x64: the keyboard typed, a stick written and read back, after the install, an update and a restart | PASS |
| upgrade over 0.2.3.0 | 98se-upg, 7x64-uas | 2 PASS |
| upgrade over xHCI98 | x98-7x64-present, x98-7x64-late, x98-7x64-present-nostreams, x98-7x64-present-rbfail, x98-7x64-present-uasredo, x98-10x64-present | 6 PASS |
| upgrade over xHCI98 | x98-10x64-late | 6 of 7 PASS, see below |
| upgrade over xHCI98 | x98-98se-present, x98-2000-present, x98-xp-present | 3 PASS |
| upgrade over xHCI98 | x98-me-present | see below |
| Windows Setup with the two F6 images | XP x64, XP SP3 | 2 PASS |

- **x98-10x64-late.** One run restarted by itself in the second start after Setup and left no dump. The same start, counted: 46 of 46 good with the first package, 42 of 43 with 0.2.3.0. The dump of that one led to issue 0140.
- **me.** Two runs stood still at the start in which Setup is run, before Setup, so with none of this project's files installed. One stood at a later start. Two stopped after the stick was pulled during a large copy, the known limit of issue [0076](../issues/0076-me-unsafe-removal-hang-pull-during-copy.md); one of them was ended by hand there. The starts and power-offs were therefore counted on their own, issue [0074](../issues/0074-me-post-install-power-off-hang.md).
- **x98-me-present.** Four runs on a PC with up to 40 guests ended at a power-off that did not finish: three right after Setup, one a start later. Then the row switched the PC off there and went on, as a user would, on a PC with six guests: 2 of 3 runs came to their end with every check of the update good (one of them with exit 2, because xHCI98's own tool was not running before Setup); one stood at the start after the switching off. 0.2.3.0 beside it: 2 of 3 came to their end, one stood at the same place. Counted on its own afterwards, this power-off stands more often with 0.2.4.0 than with 0.2.3.0 over xHCI98: issue [0074](../issues/0074-me-post-install-power-off-hang.md), "Power-offs right after Setup". An update from 0.2.3.0 on ME powered off in 6 of 6, and 98 SE over xHCI98 shows no such difference (the same table).

## The files

- 185 files, all as `SHA256.TXT` lists them; the three download files match their checksum files.
- Signed with the release key: `rdcuxhci.sys`, `rdcucm.sys`, `rdcunet.sys` and `rdcunet6.sys` for x64, and four catalogs. The function drivers' x64 files carry the signature of their own release.
- Compared with the first package before signing, 174 files: 168 are equal, 53 of them once link times and checksums are left out. The others are `rdcuxhci.sys` in its five folders and `RDCUQUAL.EXE`, which differs in 6 bytes. Of the 131 compiled parts of the x86 driver only `rdcu_hcd_io` differs.
- The first package against the last unsigned build before it, on which the rows of the next section ran: 157 of 174 files are equal, once link times, checksums, debug identifiers and signatures are left out. The 13 `.sys` files that remain (rdcuxhci, rdcuehci and rdcucm for 32-bit Windows, in four folders, and `RDCUPFW.SYS`) differ in one unused byte of the debug record behind the sections, which Windows does not load. `RDCUQUAL.EXE` and the USB Tree's three programs differ in the text of their build time; in two of the three it is shorter, so the addresses after it move.

## Rows on the builds before it

[0.2.4.0 builds and rows](release-0.2.4.0-builds-and-rows.md).
