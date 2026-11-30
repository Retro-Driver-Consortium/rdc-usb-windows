# The DMA ledger's cap across driver images

What was run and read for design record 0001, section 6.6 (roadmap question 310; issue 0017): the 64 MiB cap of `rdcuxhci.sys`'s DMA ledger counted for the boot. Two forms were read: the first, a record of the kept bytes alone read once by a later image, and the revised form, one ledger of every image's live and kept bytes under its own lock (the section "The revised form" below). Each guest reading is an emulator reading, in QEMU, single. Nothing here was read on a real machine.

The sections up to "The revised form" are of the first form.

## The commits

This repository, branch `wt/dmacap` from `1922e98`: `209eb9f`, the change; this record after it. rdc-usb-core unchanged, at the commit `src/wdm/core.commit` pins (`c79c482`).

## The checks

| Check | Result |
|---|---|
| `arrival.py check` and `--self-test` | 0 differences (389 regions, 13 of them new); 0 failures |
| The import check | the three images within their lists; `IoGetDeviceObjectPointer`, `IoCreateDevice` and `ObfDereferenceObject` were on the x86 list already |
| The text and settings checks | pass (no setting added) |
| `tests\run-host-tests.ps1` | 29 suites, 30 legs with `test_streams_map`'s amd64 leg, 0 failures; `test_ledger` 65 checks |
| `test_ledger`'s mutants of `rdcu_ledger.h`, each built with MSVC 6.0 and run | the earlier images' bytes not read (76 failures), kept counting the image's own alone (75), the record not written (77), the record given the image's own alone (70), the record's size not checked (1), a keep not counted (79), a charge not held to kept bytes (65): each caught |

## The images

`scripts\build-wdm.ps1`, both architectures and flavours.

| Image | Bytes | Warning lines |
|---|---|---|
| x86 release | 510,860 | 295 |
| x86 qemu | 607,278 | 297 |
| amd64 release | 565,248 | 0 |
| amd64 qemu | 1,102,336 | 8 |

The warning line counts are those of the readings before (`executor-move-dma-retention.md`).

## The guest reading

The test build: `x86\rdcuxhci.sys` SHA-256 `7697b789ee63193189e8e570f1df73758b209b27ce69daeabadf915b62b283ea`, 607,278 bytes; `rdcuxhci.inf` `b5c5e78c09eb8ae548066acd82b1f578c25bb4ece96b70a6ef2c932ec769cad1`. Windows 98 SE with the machine and tools of `tests/guests/rdcu-9x/README.md`, on a qcow2 overlay of its base, which was only read; driven by hand, each screen read from its screendump. No USB device was plugged: the path read is the controller's own blocks and staging's, kept by a stop whose halt is reported not proven by the test build's `RdcUsbQemuStageFault` bit 0 (with `RdcUsbDmaStaging` 1, written by `regedit /s` and taking effect at the next start), as in `executor-move-dma-retention.md`.

| Item | Windows 98 SE |
|---|---|
| Install | the wizard found "USB 3 Controller (Red Hat QEMU xHCI) (RDC)" at `D:\RDCU`; the CD asked for `usbd.sys`; a restart asked |
| The first start | "dma.ledger: the record's open" C0000034 (not found), "kept by earlier images" 0; "at the start, live/kept" 0, 0; "init complete" |
| Removal, proven stop | "quiesce: halted"; "dma.alloc": 2 blocks of 0x66 pages made, 2 freed, 0 kept; "after the release" 0, 0; the unload's line (`msg4.uninit`) |
| Refresh with staging on and bit 0 | a new image: the record's open C0000034, kept by earlier images 0, "at the start" 0, 0; "RdcUsbDmaStaging, effective=00000001"; the wizard again, from `INF\OTHER` |
| Removal, the stop not proven | "quiesce: halted", reported not proven; "dma.ledger: record made, kept" 0x10000 at the first kept block; "dma.alloc": 0x23 blocks of 0x276 pages made, 0 freed, 0x23 kept; "after the release" 0, 0x276000; no unload line |
| Refresh | no `DriverEntry` line: the kept image served the start; "at the start, live/kept" 0, 0x276000 |
| Removal, not proven again | 0x23 blocks of 0x276 pages kept; "after the release" 0, 0x4EC000; no record made again |
| Refresh | "at the start" 0, 0x4EC000; staging on |
| Shut down, cold start | the record's open C0000034, kept by earlier images 0, "at the start" 0, 0 |
| Trace | 680 lines over the four starts of the second boot and its shut down, 177 in the third boot's start; no line naming a failure, refusal or time-out |
| Reading | about 20 min |

**What it shows.** The kept bytes of each unproven stop were counted at the controller's next start, 0x276000 after the first and 0x4EC000 after the second, so admission was held to the cap less what the boot had kept; a cold start began at 0, the record gone with the boot. With the record's device left in the kept image, Windows 98 SE served the later starts from that image (no `DriverEntry` line, no unload line), where the reading of `executor-move-dma-retention.md`, with no device object left in the kept image, saw a new image whose ledger began at zero. So in this reading the count came from the kept image's own ledger, and the lookup at `DriverEntry` was read only finding no record (on 98 SE `IoGetDeviceObjectPointer` returned `STATUS_OBJECT_NAME_NOT_FOUND`); its finding a record, a later image counting it and writing into it, is read by `test_ledger` alone. The cap's refusal was not reached in the guest (about 26 such stops); `test_ledger` reads it.

The disk images were deleted when the run ended; its logs and screens are kept outside the repository.

## The revised form

After an independent review of the first form (design record 0001, section 6.6, "The first form, revised"): dev merged into the branch (`1b5f999`, rdc-usb-core pinned at `6aeadcc`), then `173c0b5`, the revised form; this record after it.

| Check | Result |
|---|---|
| `arrival.py check` and `--self-test` at rdc-usb-core `6aeadcc` | 0 differences (410 regions, 25 of them this change's); 0 failures |
| The import check | the three images within their lists, the x86 image's 76 imports as before (`KeInitializeEvent`, `KeWaitForSingleObject`, `KeSetEvent` and `IoDeleteDevice` already used) |
| The text check | pass |
| `tests\run-host-tests.ps1` | 31 suites, 32 legs, 0 failures; `test_ledger` 93 checks |
| `test_ledger`'s mutants of `rdcu_ledger.h`, each built with MSVC 6.0 and run | a gone ledger joined (2 failures), the image's live bytes not carried in at the join (2), its kept bytes not carried in (3), the last image out deleting with memory kept (1), deleting while another image is joined (1), a blind image admitted (3), an image with memory kept and no ledger admitted (5), a charge not held to the kept bytes (67), a charge held to the image's own live bytes instead of the boot's (5), a keep writing over the boot's kept bytes (69), the layout's size not checked (3), an image with memory kept leaving (2): each caught |

| Image | Bytes | Warning lines |
|---|---|---|
| x86 release | 511,996 | 295 |
| x86 qemu | 608,302 | 297 |
| amd64 release | 566,784 | 0 |
| amd64 qemu | 1,103,872 | 8 |

**The guest reading.** The test build: `x86\rdcuxhci.sys` SHA-256 `44e1d1d5ff96ae7523556a387f383a01f9f57ae344de6a1fc55d94bf7e857c24`, 608,302 bytes. Windows 98 SE as above, on a new overlay of the same base, no USB device plugged.

| Item | Windows 98 SE |
|---|---|
| Install | as above; a restart asked |
| The first start | "dma.ledger: the boot ledger's open" C0000034, "the boot ledger made"; "at the start, live/kept" 0, 0; "init complete" |
| Removal, proven stop | 2 blocks of 0x66 pages made, 2 freed, 0 kept; "after the release" 0, 0; the unload's line (`msg4.uninit`): the ledger's device deleted and the image unloaded |
| Refresh with staging on and bit 0 | a new image: the open C0000034, the ledger made, "at the start" 0, 0; "RdcUsbDmaStaging, effective=00000001" |
| Removal, the stop not proven | "quiesce: halted", reported not proven; 0x23 blocks of 0x276 pages made, 0x23 kept; "after the release" 0, 0x276000; no unload line |
| Refresh | the kept image served the start, still joined (no open line); "at the start" 0, 0x276000; staging on; "init complete" |
| Trace | 512 lines over the three starts; every failure, refusal and time-out counter 0 |
| Reading | about 15 min |

The run's disk images were deleted when it ended.

**After dev merged in again** (`098a1c3`, with wt/dmakeep's `DmaKept` and rdc-usb-core pinned at `90f20c1`): arrival 0 differences (414 regions) and self-test 0 failures; the four images built (x86 release 512,012 bytes, x86 qemu 608,350, amd64 release 566,784, amd64 qemu 1,103,872; warning lines 295, 297, 0 and 8); 32 host legs, 0 failures, `test_ledger` 93 checks; the import and text checks pass. Not read on a guest.

## Admission only once joined

`df5c5f3` (design record 0001, section 6.6, "No admission until joined", and its limits): an image admits nothing until it has joined the boot ledger, and a make that meets the name taken looks again. Checked at rdc-usb-core `90f20c1`:

| Check | Result |
|---|---|
| `arrival.py check` and `--self-test` | 0 differences (414 regions); 0 failures |
| The images | x86 release 512,044 bytes, x86 qemu 608,286, amd64 release 566,784, amd64 qemu 1,103,872; warning lines 295, 297, 0 and 8 |
| The import and text checks | pass |
| `tests\run-host-tests.ps1` | 32 legs, 0 failures; `test_ledger` 105 checks, with the collision's cases (the second image's make colliding, looking again and joining one ledger under one cap; two collisions refused, then joined at a later charge), a failed make then a later charge that makes and joins with nothing held meanwhile, and a ledger readable again joined at a charge |
| `test_ledger`'s mutants of `rdcu_ledger.h`, MSVC 6.0 | a gone ledger joined (2 failures), live bytes not carried in at a join (1), kept bytes not carried in (2), the last image out deleting with memory kept (1), deleting while another is joined (1), a blind image admitted (1), an image not joined admitted (7), a charge not held to kept bytes (67), a charge held to the image's own live bytes (7), a keep writing over the boot's kept bytes (69), the layout's size not checked (3), an image with memory kept leaving (2): each caught |

Not read on a guest.
