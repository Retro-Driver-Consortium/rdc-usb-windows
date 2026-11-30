# The executor's move, third step continued: the transfer layer's records

What was run and read for the second part of the third step of the move of xHCI98's controller engine out of `src/wdm` into rdc-usb-core (`roadmap.md`, task 2.11; `design/notes-wdm-executor-move.md`, sections 12 to 14): the five plain records of the transfer layer, the transfer record `HCD_XFER`, the pipe record `HCD_PIPE` and the device record `HCD_USB_DEVICE` moved to rdc-usb-core's `candidate/xhci98/xhci_rec.h`, the last three each with a host part this host allocates and the record points to; with the device record the four functions of the reset reason's place moved to `xhci_reset.c`; then the five fields of `HCD_CONTROLLER` left for the lists moved to `xhci_core.h`. No function of `rdcu_hcd_dev.c`, `rdcu_hcd_stage.c` or `rdcu_hcd_io.c` moved in this part. The guest readings are emulator readings, in QEMU, each single. Nothing here was read on a real machine. The first part is `executor-move-io-fields.md`.

## The commits

| Step | rdc-usb-core (branch `wt/move-2`) | This repository (branch `wt/move-2`) |
|---|---|---|
| Before | `33215f10c9c50db780f4a0866d37f94fbe61cc70` (the list link's host suite) | `8dc23da` |
| The plain records | `6157348d2205d7a074be4e9b4b251ddfc0ed46a1` | `40ce382` |
| The transfer record | `b15291ab88a753ddb6d5240faae04885119be75d` | `0b4e906` |
| The pipe record | `87d6590b8dfc67ab6350a901e7e45be4785c00fc` | `78fde07` |
| The device record | `95aea6ce94c896f0b8e2e57cd27cbba631a888de` | `1af7465` |
| The fields left for the lists | `67a8462511033854963413f3022ee9c82b6119ff` | `c1ff17b` |

Each commit here sets `src/wdm/core.commit` to the rdc-usb-core commit of its step. The source is xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`.

## What moved

- **The plain records.** `HCD_ISO_BLOCK` with its layout's assertion, `HCD_WIDE_ENTRY` with its list's assertion, `HCD_ISO_PAGE`, `HCD_STREAMS`, and `HCD_STAGE_SLAB` with its three states: four ranges of xHCI98's `hcd.h`. The four addresses of DMA blocks in them (`HCD_ISO_PAGE.Pa`, `HCD_STREAMS.Pa` and `.StagePa`, `HCD_STAGE_SLAB.Pa`) are the contract's `RDCU_DEVADDR`, 32 bits, where they were `PHYSICAL_ADDRESS`.
- **The transfer record.** `HCD_XFER` with its states `HCD_XFER_*`, `HCD_SG_ELEMENTS`, `HCD_STAGE_TD_SLABS` and the assertion of its list's layout: five ranges. Eight of its fields are not in the core's record: `Irp`, `Urb`, `Mdl`, `OwnMdl`, `MapBase`, `MapCount`, `LengthOut` and `Pdo` are this host's `HCD_XFER_HOST` (`rdcu_hcd.h`), which the record points to by `Host`.
- **The pipe record.** `HCD_PIPE` with the counts of the records a pipe carries and the assertion on a cancel's walk: three ranges. Its three block addresses are `RDCU_DEVADDR`. `Waiting`, the list of the IRPs no record holds yet, is this host's `HCD_PIPE_HOST`; 11 sites reach it as `pipe->Host->Waiting`, the record rule's first entry.
- **The device record.** `HCD_USB_DEVICE`: one range. `Pdo` and `SlowDeferred` are this host's `HCD_DEVICE_HOST`; 62 sites reach the PDO as `dev->Host->Pdo` (the field-path rule, two entries) and 10 the deferral list (the record rule's second entry). The place's read of the reset reason, `hcdSvcWhyPlaceLocked`, and its three callers moved from `rdcu_hcd_svc.c` to `xhci_reset.c` (two ranges of xHCI98's `hcd_svc.c`), taking the core's state; this host's `HcdSvcWhyPlacePortLocked` went.
- **The fields left for the lists.** `StageQueue`, `StageCopyQueue`, `DoneList`, `StageCtlVa` and `StageCtlPa` of `HCD_CONTROLLER` are `XHCI_CORE`'s (three ranges), the control slab's device address `RDCU_DEVADDR`; 43 sites reach them as `hc->Core->`, the field-path rule's eleventh entry.

## The checks, after each step

| Check | Plain records | Transfer record | Pipe record | Device record | Fields left for the lists |
|---|---|---|---|---|---|
| rdc-usb-core `ranges.py check --map scripts/arrival/hcd-ranges.json` | 0 failures (7 sources, 153 ranges, 124 edits) | 0 failures (163 ranges, 133 edits) | 0 failures (168 ranges, 138 edits) | 0 failures (174 ranges, 143 edits) | 0 failures (177 ranges, 144 edits) |
| rdc-usb-core `strip_compare.py` (121 files, 619,324 code tokens; 19 files made from ranges left to `ranges.py`) | 0 differences | 0 differences | 0 differences | 0 differences | 0 differences |
| `find_citations.py` over the files the step changed (`xhci_rec.h`; with the device record `xhci_reset.c` and `xhci_reset.h` too; with the fields `xhci_core.h`) | 0 citations | 0 citations | 0 citations | 0 citations | 0 citations |
| `xhci_core.c` and `xhci_reset.c`, which include the records, compiled alone, MSVC 6.0 `cl /c /W3 /WX /Za /DXHCI_HOST_TEST` with rdc-usb-core's `src/include` on the include path, plain, with `DBG=1` and `XHCI_DBG_LIVE`, and with `XHCI_FLAVOUR_QEMU` | no warning, no error | the same | the same | the same | the same |
| rdc-usb-core's host suites, `candidate\xhci98\test\run-host-tests.cmd` (MSVC 6.0 and WDK 7.1) | "Host tests PASSED", 41 suite runs, 0 failures | the same | the same | the same | the same |
| This repository's `arrival.py check` | 0 differences (197 regions, 25 of them this step's) | 0 differences (216 regions, 19 of them this step's) | 0 differences (215 regions: 2 added, 3 changed, 3 gone) | 0 differences (218 regions: 4 added, 1 changed, 1 gone) | 0 differences (217 regions: 1 gone) |
| Its field-path rule (`field_moves`): entries, fields, sites | 7, 217, 3,176 | 8, 225, 3,273 | 8, 225, 3,273 | 10, 227, 3,334 | 11, 232, 3,377 |
| Its record rule (`record_moves`): entries, fields, sites | none | none | 1, 1, 11 | 2, 2, 21 | 2, 2, 21 |
| `arrival.py --self-test` | 0 failures | 0 failures | 0 failures | 0 failures | 0 failures |
| The four images, `scripts\build-wdm.ps1` with the core's worktree | built | built | built | built | built |
| Each image's imports, by `scripts\check-imports.ps1 -Report`, against the images built before the state step | the same | the same | the same | the same | the same |
| `scripts\check-imports.ps1 -Flavour release` and `-Flavour qemu` | pass, 14 binaries each | pass, 14 binaries each | pass, 14 binaries each | pass, 14 binaries each | pass, 14 binaries each |
| `scripts\check-text.ps1` | pass (515 files) | pass (515 files) | pass (516 files) | pass (516 files) | pass (516 files) |
| `scripts\check-settings.ps1 -CoreDir` | pass, 113 settings | pass, 113 settings | pass, 113 settings | pass, 113 settings | pass, 113 settings |

The kits were MSVC 6.0, the Windows 2000 DDK and WDK 7.1 from their copies outside the repositories.

## The images

Bytes, and the code section's virtual size:

| Image | Before | Plain records | Transfer record | Pipe record | Device record | Fields left for the lists |
|---|---|---|---|---|---|---|
| x86 release | 440,620; 386,964 | 440,556; 386,892 | 440,812; 387,140 | 440,780; 387,120 | 440,700; 387,044 | 440,828; 387,182 |
| x86 qemu | 536,142; 473,890 | 536,046; 473,814 | 536,302; 474,072 | 536,302; 474,050 | 536,190; 473,980 | 536,350; 474,120 |
| amd64 release | 501,760; 468,290 | 501,760; 468,402 | 502,272; 468,658 | 502,272; 468,642 | 502,272; 468,674 | 502,272; 468,754 |
| amd64 qemu | 993,792; 949,268 | 993,280; 949,220 | 993,792; 949,748 | 993,792; 949,732 | 993,792; 949,668 | 994,304; 949,860 |

Why: with the plain records the x86 code is 72 and 76 bytes smaller (a 32-bit address is copied where a 64-bit `PHYSICAL_ADDRESS` was), the amd64 release 112 larger and the amd64 test build 48 smaller (the allocator's two wrappers convert the address); with the transfer record each access to one of the eight fields loads the record's pointer to its host part first, 97 sites, 248 to 528 bytes. `.data`, `INIT` and the x86 `.reloc` did not change; the amd64 release `.rdata` and `.pdata` grew by 72 and 24 bytes at the plain records' step and `.rdata` by 16 at the transfer record's. At the three later steps the code moved by -22 to +192 bytes and no other section changed but the amd64 test build's `.pdata`, 12 bytes smaller at the device record's step, one function fewer (`HcdSvcWhyPlacePortLocked`). What each step changes in the code: the pipe record's, 11 reads of `Waiting` through the host part against three 32-bit addresses copied where 64-bit ones were (16 to 22 bytes smaller); the device record's, 72 accesses through the host part against one host function fewer, the place's read compiled in the core's file (76 and 70 bytes smaller on x86 and the amd64 test build, 32 larger on the amd64 release); the fields', 43 sites that load the core's state first (80 to 192 bytes larger). The sizes were read; the instructions were not compared one by one.

## What changed in behaviour, and what did not

- **The device addresses.** `HcdDmaStreamAlloc` hands back the low part of the address the adapter gave, and `HcdDmaStreamFree` hands the adapter a `PHYSICAL_ADDRESS` with that low part and a high part of 0. The allocator under them (`hcdDmaAlloc`) already freed and refused a block whose high part was not 0 or whose last byte was not below 4 GB, so the address is the one it was. One read changed its value's source: the stream layout's placement was handed the address's high part and is handed 0, the only value it ever had.
- **The transfer record's host part.** A pipe's allocation is longer by one `HCD_XFER_HOST` for each of its records (32 bytes on x86, 56 on amd64), the device record's by those of its default pipe's records, and `HCD_CONTROLLER` by the two of the register-free check's probe records; `HcdIoPipeInitCount`, which takes the host parts' address as a new argument, sets each record's `Host` once. The eight fields are read and written at the same places, under the same locks, in the host part.
- **The pipe's and the device's host parts.** A pipe's allocation is longer by one `HCD_PIPE_HOST` (a list head) after its records' host parts, the device record's by one `HCD_DEVICE_HOST` (the PDO pointer and a list head) directly after the record, before its default pipe's host parts. `HcdIoPipeInitCount` sets the pipe's `Host` before it makes the `Waiting` list; the device's `Host` is set in `rdcu_hcd_enum.c` right after the record is zeroed, before anything reads the PDO or makes the deferral list.
- **The reset reason's place.** The same reads of the slot's device record, under the same lock, made by the core's `xhci_reset.c`; what the host was asked before (`HcdSvcWhyPlacePortLocked`) is now read there, and the device's vendor and product are still the host's to read (`HcdDeviceVidPid`).
- **The fields left for the lists.** The two staging lists, the done list and the control slab's addresses are read and written at the same places, under the same locks, in the core's state, which is allocated apart and spans every start (`XhciCoreCreate`, in AddDevice before the controller's objects are made); they are initialized where they were, the done list once beside the controller's objects, staging's lists there and again where each start opens staging, the slab there too.
- No value, order or lock of the transfer path changed otherwise.

## Two things owed from the first part

- **A 2-byte growth of the x86 test build with no source change.** When `src/wdm/core.commit` moved to rdc-usb-core `6a2622d` (this repository's `b57a820`), which stages `rdcuhost.h` version 0.2, the x86 test build's code section went from 473,642 to 473,644 bytes; the x86 release's (386,860) and both amd64 images' (468,242 and 948,820) did not change, and no file of `src/wdm` changed. The two bytes were found in `hcdReadValues` (`rdcu_hcd_ctl.c`): the Windows 2000 DDK's x86 compiler chose another register for one value there once the translation unit saw the three prototypes that version 0.2 changed, a longer encoding of the same instructions. That reading was made when the pin moved and was not made again for this record; the section sizes were.
- **The host-test runner's last line is not a total.** `executor-move-io-fields.md` gives "40 suite runs, 2,338 checks": 2,338 is the count the last suite run prints (`test_membuf` built for amd64), which stands just above the runner's verdict; the runner prints no sum. Summed over every suite run's own line, a run of the present runner (with `test_list` wired in) is 41 suite runs and 382,187 checks, 0 failures.

## The guest readings

The test build (`qemu`) of the transfer record's step: `x86\rdcuxhci.sys` SHA-256 `1e077c32b88dcc9f3fc71813858ce7380829e530ea759a033d87d7a49fa7d7ee`, 536,302 bytes; `amd64\rdcuxhci.sys` as built `56ad7d9acc3b452e13a7265d2eccb842a5eed29ca18e7cd8b0b11bb6fa29ef9b`, and as signed in the package with a throwaway certificate `7705d3bd9e502f480034d37818c9bf3e5d851ae969a76ff9c0404e98d8a87aa8`, 995,256 bytes. QEMU 11.1.0 (https://gitlab.com/qemu-project/qemu, commit e470268ff4), TCG. Each guest ran on a qcow2 overlay of its base, which was only read. The script is the first part's copy of `tests/guests/rdcu-nt/` with its additions (`executor-move-io-fields.md`, "The guest readings"): the 64 MiB copies both ways, the stick unplugged 3 s into a 256 MiB copy, one injected controller failure. One reading of each system, made because the step changes where every transfer's request is kept; the plain records' step was not read on a guest by itself.

| Item | Windows 2000 SP4 (profile `2000`) | Windows 7 SP1 x64 (profile `764`) |
|---|---|---|
| Install | `havedisk` exit 0 | `rdcudev update` exit 0 |
| The controller and root hub at every start | problem 0 | problem 0 |
| Keyboard | token `K784971` arrived | `K187217` |
| Mouse, tablet | active each; 620 pixels changed each | active each; 288 pixels changed each |
| Stick at SuperSpeed, 1 MiB written and compared | pass | pass |
| 64 MiB both ways | pass | pass |
| Unplug during a write | the copy ended exit 1; after the replug the drive back in 5 s, 1 MiB written and compared: pass | the same |
| Injected failure | the stick did not come back in 300 s (issue 0001, as in eleven of twelve readings before this step) | the stick there, 1 MiB written and compared and the 64 MiB file read again: pass |
| Stick at High Speed after the restart | 1 MiB pass; the 64 MiB file read again and copied both ways: pass | the same |
| Read back on the host after the switch-off | `RAND1`, `RAND2`, `RAND4`, `BIG1` and `BIG3` SHA-256 equal to their sources'; `RAND3` absent (the injected failure's); `BIG2.BIN` (the cancelled copy) 137,794,560 bytes | `RAND1` to `RAND4`, `BIG1` and `BIG3` equal; `BIG2.BIN` 0 bytes |
| Trace (port 0xE9) | 217, 961 and 399 lines over the three starts; not read line by line beyond the run's own summary | 234, 1,017 and 417 lines; not read line by line beyond the run's own summary |
| Uninstall | `uninstall` and `rescan` exit 0 | the same |
| Run | 1,751 s | 1,951 s |

The disk images of both runs were deleted when the runs ended; their logs, screens and results are kept outside the repository.

### At the fields left for the lists

The test build (`qemu`) of the last step, the tip of this part: `x86\rdcuxhci.sys` SHA-256 `5f6c3ad1e30da133ae58e1fd6c37e7fdc603acb2f34aea1c3b231d95692d2884`, 536,350 bytes; `amd64\rdcuxhci.sys` as built `e62db4c2d66610e18ddf35af159424c3c452ccf95097eb54a674e94b275c972f`, and as signed in the package with a throwaway certificate `d6d45db16dd10fb09838242e38076efedea6b6edb46f52d1fd62240a8d6bb241`, 995,768 bytes. QEMU and the scripts as above. One reading of each system, made because the device record's step moved the first functions of this step (the reset reason's place) and because Windows 98 SE had not been read since the records began; each single.

| Item | Windows 2000 SP4 (profile `2000`) | Windows 7 SP1 x64 (profile `764`) |
|---|---|---|
| Install | `havedisk` exit 0 | `rdcudev update` exit 0 |
| The controller and root hub at every start | problem 0 | problem 0 |
| Keyboard | token `K327013` arrived | `K581797` |
| Mouse, tablet | active each; 620 pixels changed each | active each; 288 pixels changed each |
| Stick at SuperSpeed, 1 MiB written and compared | pass | pass |
| 64 MiB both ways | pass | pass |
| Unplug during a write | the copy ended exit 1; after the replug the drive back in 5 s, 1 MiB written and compared: pass | the same |
| Injected failure | the trace's reset, the injection and the slots invalidated; the stick did not come back in 300 s (issue 0001) | the stick there at once, 1 MiB written and compared and the 64 MiB file read again: pass |
| Stick at High Speed after the restart | 1 MiB pass; the 64 MiB file read again and copied both ways: pass | the same |
| Read back on the host after the switch-off | `RAND1`, `RAND2`, `RAND4`, `BIG1` and `BIG3` SHA-256 equal to their sources'; `RAND3` absent (the injected failure's); `BIG2.BIN` (the cancelled copy) 87,752,704 bytes, every byte present the source's | `RAND1` to `RAND4`, `BIG1` and `BIG3` equal; `BIG2.BIN` 0 bytes |
| Trace (port 0xE9) | 217, 962 and 399 lines over the three starts; the lines that name a failure or refusal counters at zero; not read line by line further | 234, 1,018 and 419 lines; the same |
| Uninstall | `uninstall` and `rescan` exit 0 | the same |
| Run | 2,021 s | 2,247 s |

Windows 98 SE: xHCI98's `vm/t26/win98-clean.qcow2`, the machine of `tests/guests/rdcu-9x/README.md` (four USB 2.0 ports, no SuperSpeed port), its CD read-only, driven by hand with `vm9x.py` and the guest batch files of `executor-move-io-fields.md`, each screen read from its screendump; a 64 MiB file of random bytes on the medium.

| Item | Windows 98 SE |
|---|---|
| Install | the Add New Hardware wizard found "USB 3 Controller (Red Hat QEMU xHCI) (RDC)" at `D:\RDCU`; Windows asked for its CD for `usbd.sys`; the first Run after the wizard did not open and was sent again |
| The driver loads, the controller and root hub start | the controller's and the root hub's devnodes problem 0; the trace's failure and refusal counters at zero |
| Keyboard | the HID wizard with the CD; token `K912542` typed with the USB keyboard arrived (a first try typed before the Run box had opened went to the desktop and opened windows, closed again) |
| Mouse | the HID wizard; `info mice` named the USB mouse active; the pointer moved |
| Stick at High Speed | the storage wizard (`USBSTOR.INF`, present in the base image); drive F:; 1 MiB written and compared, the stick's own file compared: pass |
| 64 MiB both ways | to the stick `fc /b` pass; back to `C:` pass |
| Injected failure | the trigger under `HKLM\System\CurrentControlSet\Services\RdcUsb` (`regedit /s`); the trace: `controller reset requested`, `qemu inject: fired=011C0004`, the No Op self-test matched, `slots invalidated`, `transfers cancelled=00000004`; then 1 MiB pass (`RAND3.BIN`), a keyboard token (`K530661`), the mouse; the key removed |
| Shut down and cold start | the devices again with no wizard; token `K774120`, the mouse, 1 MiB pass (`RAND2.BIN`) |
| Read back on the host after the shut down | `RAND1.BIN`, `RAND3.BIN` and the 64 MiB file equal to their sources |
| Removal and Refresh | Device Manager: the controller removed with no restart asked (the trace: the PDOs' removes, the root hub detached, the release down to the BAR); Refresh found it again and took the INF from `INF\OTHER` with no CD, the storage and both HID wizards again (the CD for `hidclass.sys`); after, token `K318406`, the mouse, 1 MiB pass (`RAND4.BIN`), every USB devnode and the controller's problem 0 |
| Unplug during a write | the stick unplugged 12 s into the long copy (four times the 64 MiB file): the port change, the root hub's relations dropping the stick, its PDO's remove request; "Error Reading Disk in Drive F:", then "Disk Write Error" again after every dismissal, the desktop never back; at the replug the driver saw the port change and Windows asked no relations; no change in 19 min; stopped from the host. `BIG2.BIN` 0 bytes; `RAND1` to `RAND4` equal to their sources. Issue 0002's outcome (`executor-move-io-fields.md`: hung in 2 of 8 controlled tries with the images before that step), not a new one |
| Trace | 653 and 904 lines over the two starts after the install |
| Reading | about 1 h 30 min |

The disk images of the three runs were deleted when the runs ended; their logs, screens and results are kept outside the repository.

## Not read

- Each system a second time; the release flavour on a guest; Windows 98 SE at SuperSpeed (its machine has no USB 3 port).
- The amd64 allocation sizes by any means but the build's own assertions and the Windows 7 x64 readings.
- An isochronous pipe and a pipe with streams (their allocations carry host parts too): no guest device here opens one.
- The readings show that the images load, serve devices, copy 64 MiB both ways and recover from one injected failure as before; they do not show that every moved path was taken.
