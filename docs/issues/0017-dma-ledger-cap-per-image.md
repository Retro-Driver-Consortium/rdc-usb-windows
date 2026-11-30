# 0017 - The DMA ledger's boot cap counted per driver image

**State:** fixed on branch `wt/dmacap`, not yet merged (design record 0001, section 6.6; roadmap question 310, the recommended option taken for the work under the maintainers' standing instruction, open to an independent review). Seen on Windows 98 SE in QEMU, single; the fix read by the host suite `tests/host/test_ledger.c` and by two Windows 98 SE readings in QEMU, one of each form (`docs/testing/dma-ledger-across-images.md`). Not read on a real machine.

## What the code did

`rdcuxhci.sys` caps the DMA memory its controllers can name at 64 MiB for the boot (`XHCI_STAGE_LEDGER_CAP`; xHCI98's design record 13, section 11.11.6). Every allocation is charged to a ledger before it is made and refused past the cap. When a stop cannot prove that the controller stopped mastering (an unproven stop), every block of that start is kept until Windows restarts, its charge turned kept, and the driver image is kept loaded (its `DriverUnload` cleared) so that the ledger lasts the boot.

The ledger was the image's static data (`src/wdm/rdcu_hcd_dma.c`, `HcdLedgerLive` and `HcdLedgerKept`), and admission read only the current image's totals.

## What was observed

Windows 98 SE in QEMU, the test build with `RdcUsbDmaStaging` 1 and `RdcUsbQemuStageFault` bit 0, which reports each stop's halt as not proven (`docs/testing/executor-move-dma-retention.md`, on branch `wt/dmakeep`): the stop that kept its memory left "dma.ledger: after the release, live/kept" 0, 0x276000; the controller's next start, after Device Manager's Refresh, read "dma.ledger: at the start, live/kept" 0, 0, and that start's removal printed the unload's line (`msg4.uninit`), which the removal that kept did not. The start ran in a new image whose ledger began at zero; the kept charge stayed in the static ledger of the image that kept it.

## The concern

Each unproven stop could keep up to the cap again, so repeated ones (a controller that never proves its halt, removed and found again) could keep memory past the intended 64 MiB for the boot and exhaust it. Not observed past one stop; a reading from the code and the trace.

## The fix

The boot has one ledger, the live and kept bytes of every image, in the extension of a named device object with a spin lock of its own that every image takes for every charge, return and keep; an image joins it at its first start and leaves it when it holds nothing, the last image out deleting it when nothing is kept. An image admits nothing until it has joined, notes the first refusal, and tries again at its next start, charge and keep; a make that meets the name another image has just taken looks again (design record 0001, section 6.6, with its limits; `src/wdm/rdcu_ledger.h`, `rdcu_hcd_dma.c`). The first form of the fix, a record of the kept bytes alone read once by a later image, was revised after an independent review found it unsynchronised between overlapping images and not conservative when the record failed, and then found its fallback still admitting an image not joined.

In the Windows 98 SE readings of the fix, with the ledger's device left in the kept image, Windows served the next starts from the same image, so the kept bytes were counted at the next start: 0x276000 after the first unproven stop and, in the first form's reading, 0x4EC000 after the second; a cold start began at 0. In the revised form's reading a proven stop deleted the device and the image unloaded as before.
