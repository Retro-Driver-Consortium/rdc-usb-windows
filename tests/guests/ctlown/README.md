# tests/guests/ctlown

The other drivers' controllers leg: the USB Tree's report (`RDCUTR32 /report`) read in a QEMU guest where this project's driver runs `qemu-xhci` and Windows' own drivers run QEMU's PIIX3 UHCI (`piix3-usb-uhci`) and, on 2000 and XP, its EHCI (`usb-ehci`), for the driver each controller is named by (design record 0044; `docs/roadmap.md`, task 12.8). Every run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done"); what was read with it goes into `docs/testing/`.

The rig is the USB Tree's (`tests/guests/tree/README.md`), which is the exit matrix's (`tests/guests/matrix/README.md`, over reading E0's, `tests/guests/README.md`): `run_ctlown.py` takes `run_tree.py`'s run, imported, not copied, with its out disk (FAT16, to which the guest writes the report) and its answers to the Tree's boxes, adds those controllers to every start's QEMU command line, and puts this folder's `guest\OLEG.CMD` (2000, XP) and `guest\OLEG.BAT` (98 SE, ME) on the medium as `E0LEG.CMD` and `E0LEG.BAT` in place of the Tree's legs. No USB device is plugged: the reading is of the controllers.

Vista to 10 are not offered: the Tree's own legs, which these follow, are written for 98 SE, ME, 2000 and XP (`tests/guests/tree/README.md`).

## The phases

1. `RDCUINST.EXE /yes /notray` from the medium's package, as the Tree's.
2. After a restart: the device tree (`E0CM tree`, `TREE.TXT`) and the Tree's report, `RDCUTR32 /report <out disk>\REP1.TXT`, its exit code sent on COM1 as `E0 EXIT report <code>`; each file also sent on COM1 between `E0 LOG-BEGIN` and `E0 LOG-END`; `END`.

## The check

`run_ctlown.py check` reads the out disk back into `files\` and holds the report against what the Tree's source says it prints (`ol_check.py`): each controller's row (`<description>  (<driver>) - <maker> <ids>`, `build_usb`), its details' first line (`USB host controller (<driver>)`, `details_of`) and its Device Manager entry's `Driver:` line (`details_devnode`).

| Item | PASS when |
|---|---|
| `report` | exit 0 |
| `VEN_1B36&DEV_000D` | the xHCI's row, details and `Driver:` line all `rdcuxhci` |
| `VEN_8086&DEV_7020` | the UHCI's all `uhcd` (98 SE, ME, 2000) or `usbuhci` (XP) (`docs/testing/usb-stack-detection-facts.md`) |
| `VEN_8086&DEV_24CD` | the EHCI's all `usbehci` (2000, XP only) |
| `none-windows` | no controller's row or details say `(Windows)`, the name before design record 0044 |
| `row-details` | for every controller of the report, the row's name, the details' and the `Driver:` line agree (`driver not read` against `(none)`) |

An item whose file or exit code is missing is NOT READ, never PASS. `check.txt` and `check.json` hold the items. A package built before design record 0044 names the UHCI and the EHCI `(Windows)`: those items then fail with what was printed.

What the leg does not read: a controller another manufacturer's driver runs (QEMU emulates none whose maker's driver the images hold; the host suite `test_tr` reads `tr_ctrl_driver` for one), the window (the report holds the window's rows and details), and the 64-bit Tree.

## Running it

```
python tests\guests\installer\make_pkg.py --out <tree>\out --to <package>
tests\guests\build-e0cm.cmd <MSVC 6.0 folder> <bin folder>
python tests\guests\ctlown\run_ctlown.py one --guest <98se|me|2000|xp> --base <image> --package <package> --e0cm <bin folder>\E0CM.EXE --work <work folder> --port <N> [--cdrom <iso>] [--qemu <exe>]
python tests\guests\ctlown\run_ctlown.py check --dir <work folder>\<profile> [--qemu <exe>]
python tests\guests\ctlown\selftest.py
```
