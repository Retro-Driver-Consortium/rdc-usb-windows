# URB_FUNCTION_CONTROL_TRANSFER_EX (0x32): Windows' own USB stack and this project's driver

What Windows' own USB stack does with `URB_FUNCTION_CONTROL_TRANSFER_EX` (0x32), read in guests before its handling in this project's xHCI bus driver is proposed (roadmap question 48: maintainers: "Read Microsoft's driver first"); and the same requests sent to this project's driver as built from `dev`, which refuses them. The proposal is design record 0005. Every reading here is an emulator reading, in QEMU. Nothing here was read on a real machine, and nothing here is described as tested.

## Answer

**Windows' own stack serves 0x32 as a control transfer on the default pipe, the same as function 0x08: `usbehci` with `usbport` on Vista SP2 and 7 SP1, and `usbxhci` on Windows 10 22H2, 32-bit and 64-bit. This project's driver refuses every 0x32 at once with `USBD_STATUS_INVALID_URB_FUNCTION`. On Windows 10 the sender is `HidUsb`, setting the keyboard's LEDs, so this driver's refusal leaves the keyboard's LEDs unset there.**

Items 1 to 6 are Vista and 7 (`usbehci`); Windows 10 (`usbxhci`) is item 7 and the section "Windows 10 22H2, Microsoft's usbxhci" below; this project's driver after design record 0005's step 1 is item 8 and the section "Step 1 under this project's driver" below.

1. **Served by Windows' own stack:** GET_DESCRIPTOR(device) with `Timeout` 0, 1, 5000 and 0xFFFFFFFF, IN and OUT, with and without a data stage: success, 18 bytes, the same status and bytes as 0x08 (`URB_FUNCTION_CONTROL_TRANSFER`); a request the device stalls: `USBD_STATUS_STALL_PID` (0xC0000004) with `STATUS_UNSUCCESSFUL` (0xC0000001). In every reading, on every system.
2. **The timeout is enforced, coarsely, and a timed-out transfer completes as cancelled** (Vista, 32-bit and 64-bit): a transfer that stayed pending (a control transfer on a bulk pipe's handle, below) ended `USBD_STATUS_CANCELED` (0xC0010000) with `STATUS_CANCELLED` (0xC0000120): with `Timeout` 1 after 0.52 to 0.72 s, with 1000 after 1.07 to 1.52 s, with 5000 after 5.15 to 6.24 s; with `Timeout` 0 it was still pending after 30 s, when the test cancelled it. A 1 ms `Timeout` on a transfer of 1 to 325 ms on the default pipe never ended it early: it completed with success on every system.
3. **Refused by Windows' own stack, at once (`IoCallDriver` returning the status):** a header `Length` other than the structure's, 8 short or 16 long: `USBD_STATUS_INVALID_PARAMETER` (0x80000300), `STATUS_INVALID_PARAMETER` (0xC000000D), on every system; a NULL pipe handle without `USBD_DEFAULT_PIPE_TRANSFER`: `USBD_STATUS_INVALID_PIPE_HANDLE` (0x80000600), `STATUS_INVALID_PARAMETER`, on every system; a bulk pipe's handle without the flag: the same refusal on 7, but on Vista sent (the device stalled the first, and the next stayed pending until its timeout, 2 above).
4. **The direction:** an IN SETUP packet sent with the OUT direction flag ended in the stall status on every system: the stack took the direction from `TransferFlags`, not from the SETUP packet.
5. **This project's driver** (`rdcuxhci.sys`, test build, on `qemu-xhci`, Windows 7 x64, Vista x64 and 7 x86): every 0x32, whatever its fields, refused synchronously with `USBD_STATUS_INVALID_URB_FUNCTION` (0x80000200) and `STATUS_INVALID_PARAMETER`, in 0.09 to 0.7 ms, the trace's `hcd: URB refused at dispatch, function/status=32000200` once for each (in round 3, 38 lines: the 19 cases of 0x32, twice each); the same GET_DESCRIPTOR sent as 0x08 succeeded, 18 bytes.
6. **Which systems send 0x32 unasked:** in these readings none of Vista or 7 sent one to this driver (the 0x32 lines of each trace are the test's own, counted). The kit headers declare it from Windows Vista on only (design record 0005, section 1): no kit of Windows 98, 2000, XP or Server 2003 names it.
7. **Windows 10 22H2, Microsoft's `usbxhci`, x64 and x86, on `qemu-xhci` with USB 3 ports** (a test-only filter below each USB and HID device watched the 0x32 that Windows' own drivers send):
   1. **Who sends it:** `\Driver\HidUsb`, to the keyboard, SETUP `21 09 00 02 00 00 01 00`: HID class SET_REPORT to interface 0, an Output report with report ID 0, one byte: the keyboard's LED report. `Timeout` 5000, `TransferFlags` 0x08 (`USBD_DEFAULT_PIPE_TRANSFER`, OUT), a NULL pipe handle, header `Length` the structure's (136 on x64, 80 on x86); completed with success, 1 byte, in 0.09 to 2.1 ms. Sent when the keyboard started (twice) and again whenever its LED state was set afresh (another HID device's arrival, the stick's, a re-enumeration). In every reading, x64 and x86. `USBSTOR` sent none. With the filter also below the root hub (after a restart), `\Driver\USBHUB3` sent every hub class request to it as 0x32 with `Timeout` 5000; those reach the root hub, not a device's PDO.
   2. **Under this project's driver** on 10 x64, with the same filter: the same `HidUsb` SET_REPORT, refused at once, `STATUS_INVALID_PARAMETER` / `USBD_STATUS_INVALID_URB_FUNCTION`; this is the 0x32 the earlier readings saw refused. The keyboard's typing worked; its LED state was not set.
   3. **The case table** through `usbxhci`: as Vista's and 7's stack on every case but two, single readings per system with each case run twice (c01 to c14 read in two readings per system): the default-pipe cases succeed or stall as there; a header `Length` 8 short or 16 long, a NULL handle without the default-pipe flag and a bulk pipe's handle without it are refused at once (`INVALID_PARAMETER`; `INVALID_PIPE_HANDLE` for both handles, as on 7).
   4. **The direction is taken from `TransferFlags`**, and a wrong one is not harmless on `usbxhci`: an IN SETUP with the OUT direction flag (c15, and c21 and c22 with `Timeout` 1000 and 0) stayed pending and then ended `USBD_STATUS_CANCELED` with `STATUS_CANCELLED` after 2.95 to 7.0 s whatever its `Timeout` (0 included), and every device on the controller (keyboard, mouse, stick) was enumerated again; the test driver's stack was left on a device that had gone (`STATUS_NO_SUCH_DEVICE`, 0xC000000E, for every later URB).
   5. **The timeout on `usbxhci` was not read:** no transfer stayed pending until its `Timeout` alone ended it. The pending ones of 4 ended in the same way with `Timeout` 0 as with 1000 and 5000, so what ended them is `usbxhci`'s own recovery, not the timeout. A 1 ms `Timeout` on the default pipe never ended a transfer early, but every one of them completed within 1 ms.

8. **This project's driver with design record 0005's step 1** (`rdcuxhci.sys`, test build, on `qemu-xhci`), Windows 10 x64 and x86, Windows 7 x64 and Windows 2000, each case twice, a single reading per system: 0x32 is served. The cases Windows' own stacks serve are served with their status and bytes (c01 to c10, c16, c20); a header `Length` 8 short or 16 long is refused at once with 0xC000000D / 0x80000300, and a request without the default-pipe flag at once with 0xC000000D / 0x80000600, as Windows 7's and 10's stacks refuse them; an IN SETUP with the OUT flag (c15, c21, c22) is served as IN, 18 bytes, success, where Windows' own stacks followed the flag (the deliberate difference of design record 0005, section 3, item 4). On Windows 10 `HidUsb`'s LED SET_REPORT now completes with success, and the keyboard's packet capture holds the output reports Windows sent for Caps Lock, Num Lock and Scroll Lock. The step is incomplete: the timeout is traced, not enforced, and no case here reads it.

## What was read

| Item | What |
|---|---|
| This project's driver | `977a671` of this repository (`dev`), built in a separate worktree with `scripts/build-wdm.ps1`, the four builds (x86 with MSVC 6.0 and the Windows 2000 DDK, amd64 with WDK 7.1); rdc-usb-core at `1fc980587c71db9e089e633151b55733bdcb27f8`, the commit `src/wdm/core.commit` names, in a detached worktree, its `candidate/xhci98` passed as the core; the test build (`qemu`) packaged by `tests/guests/rdcu-nt/make-package.ps1`: `amd64\rdcuxhci.sys` `ed932b1338467375e94def2a68d76ac189eba284f4c9786e1e8884800d962334` (signed in the package), `x86\rdcuxhci.sys` `7b071046d1d020611da76ea03a38a4a934c7440e2a8ccd6dcc877040c4164188`, `x86\rdcuhlpr.sys` `0be9ffc6b0ecbeccf7068a02af6d84747bb9362dcbbfeaf19ec617f3a25329c4` |
| The test client | `tests/guests/urb32` (test scaffolding, its `README.md`): the test-only function driver `urb32t.sys` on QEMU's `usb-storage` device in place of `usbstor`, and `U32CLI.EXE`, built with WDK 7.1 for Windows Vista (`WLH`), the x64 image and the catalogs signed with a throwaway certificate made and deleted on the spot (no real signing key used or looked for). Rounds 1 and 2 ran cases c01 to c16; round 3 ran c01 to c20 with the scripts and client as committed, but for one line added to `run_urb32.py` after the readings, which keeps Python from writing its bytecode cache beside `tests/guests/rdcu-nt`'s files |
| The structure as the client built it | x64: 136 bytes, `Timeout` at offset 56; x86: 80 bytes, `Timeout` at offset 36 (`FIELD_OFFSET` and `sizeof` in the driver, compiled against WDK 7.1's `usb.h`) |
| Emulator | QEMU 11.1.0 (`qemu-system-x86_64 --version`: the version QEMU reports, 11.1.0 (commit e470268ff4)), TCG |
| Windows' own stack | QEMU's `usb-ehci` (i440FX), the stick (`usb-storage`, high speed) on its port 1; served by the system's `usbehci`, `usbport` and `usbhub` |
| This project's driver | `qemu-xhci` (`p2=4,p3=4`), the stick on port 4 (SuperSpeed); `rdcuxhci.inf` installed on the controller in the same start (`RDCUDEV update`), on 7 x86 with a restart after it (the 32-bit package's helper is a boot driver) |
| Windows 10's own stack | `qemu-xhci` (`p2=4,p3=4`) with nothing on it at the start; served by Windows' own `usbxhci`, `USBHUB3` and the class drivers. The test-only filter `urb32f.sys` (`tests/guests/urb32/filter`) set as the class lower filter of the USB and HIDClass setup classes (neither had one before, read with `reg query`); then the keyboard on port 1, the mouse on port 2 and the stick on port 4 plugged over QMP, one each 90 s; the filter writes each 0x32 it sees going down, with the driver directly above it, to port 0xE9; then `urb32t.sys` on the stick in place of `USBSTOR` and the case table |

**Guests.** Each ran on a qcow2 overlay of one of xHCI98's installed images, only read, under `tests/guests/rdcu-nt`'s profiles (`-machine pc`, two processors, `qemu64`, 2048 MB, IDE, `-rtc base=localtime`): Vista Business SP2 x86 (`d541695b620f89b5d50c1ad928e468ba3adcb61c06a80d7daaea08ad4ad154e1`), Vista SP2 x64 (`a4fdce65465046170b2dfc302d42db4db63336ab2be073345440be9331825ff6`), 7 Professional SP1 x86 (`19411f5c7c81ca22d0e1308c6f3529024ee6c04f9622a7c8d2bc11d84e894436`), 7 SP1 x64 (`c1a2faf9740cfbd0303890435a23e42cf991bbe66851ba27ac72b6cba7d70e9a`), the images of `rdcuxhci-first-reading-nt-family.md`. The 64-bit guests ran in test-signing mode, set by `RSETUP.CMD` at the set-up start; the throwaway certificates were added to Root and TrustedPublisher. In each reading the stick's driver before the test's was `USBSTOR`, and after it `urb32t` ("urb32 test function driver"), started.

**Windows 10 guests.** Fresh installs of Windows 10 Pro 22H2 (build 10.0.19045.2965), x64 and x86, from the held media with no product key, made for these readings and not xHCI98's: `-machine pc`, two processors, `qemu64`, 4096 MB (x64) and 3072 MB (x86), IDE, `VGA`, TCG; base SHA-256 x64 `6ceaadee93418bb8ddd90b099c45878256403b5c4ae515b087f9c0f971cbe2a5`, x86 `9e3d91e22089196d542fd4f40f260a89210f97a2d5faf96e255a8c0e38a433ea`, each used only as the read-only backing of an overlay. The set-up start ran `RSETUP.CMD` elevated through `RELEV.VBS` and Run, the consent answered by the host; on x64 it set test-signing mode, the test images signed with throwaway certificates as above. Windows 8.1 was not read (the maintainers' decision).

**Readings.** Three rounds on Vista and 7. Windows' own stack: 7 x64 in rounds 1 and 3; Vista x64, Vista x86 and 7 x86 in rounds 2 and 3. This project's driver: 7 x64 in rounds 1 and 3, Vista x64 in rounds 2 and 3, 7 x86 in round 3 (in round 2 the stick had no driver until the restart the 32-bit package asks for, and the guest script did not install the test driver after it; corrected for round 3). Each case runs twice in a reading, so cases c01 to c16 were read four times per system and stack, c17 to c20 twice, except 7 x86 on this project's driver, twice each. The repeats agreed on every status and byte count; the times differ, as below.

On Windows 10, with `usbxhci`, per system (x64 and x86): one reading in the table's order, whose c15 lost the device, so its c16 to c20 do not count; one reading with c15 moved last; on x64 one reading each of c21 and c22 alone. On 10 x64 one reading of this project's driver (`rdcuxhci.sys` as above, installed over `usbxhci`) with the filter and the whole table. One more 10 x64 reading did not reach the table: the test driver's install asked for a restart, and the guest script did not plug the stick again after it (corrected: the script asks for it); it gave the `USBHUB3` lines of item 7.1. The guest script and the client changed between these readings as the record says (the cases' order, c21 and c22, the plug after a restart); the committed files are the last.

## Per case

Status is `NTSTATUS` / `USBD_STATUS`; bytes is `TransferBufferLength` after completion (the field as the client set it where the URB was refused); the time is from `IoCallDriver` to the completion. "Pending" is `IoCallDriver` returning `STATUS_PENDING`; "at once" its returning the final status.

| Case | URB | Windows' own stack, Vista x86 and x64, 7 x86 and x64 | This project's driver, 7 x64, Vista x64, 7 x86 |
|---|---|---|---|
| c01 | 0x32 GET_DESCRIPTOR(device), 18, default-pipe flag, `Timeout` 0 | pending; success / success, 18 bytes, the device descriptor; 1.9 to 63 ms | at once; 0xC000000D / 0x80000200; 0.18 to 0.69 ms |
| c02 | the same, `Timeout` 5000 | success, 18 bytes; 1.1 to 34 ms | the same refusal |
| c03 | the same, `Timeout` 1 | success, 18 bytes; 1.2 to 325 ms | the same refusal |
| c04 | 0x08 `URB_FUNCTION_CONTROL_TRANSFER`, the same request | success, 18 bytes; 0.7 to 124 ms | pending; success, 18 bytes; 0.1 to 0.9 ms |
| c05 | 0x32, `wLength` 255, short transfer allowed | success, 18 bytes; 1.1 to 62 ms | the same refusal (bytes 255, untouched) |
| c06, c07, c08 | 0x32 vendor IN `C0 5A`, 8 bytes, `Timeout` 5000, 1, 0 | 0xC0000001 / 0xC0000004 (`STALL_PID`), 0 bytes; 0.6 to 6.9 ms | the same refusal |
| c09 | 0x32 OUT CLEAR_FEATURE(DEVICE_REMOTE_WAKEUP), no data | success, 0 bytes | the same refusal |
| c10 | 0x32 vendor OUT `40 5A` with 8 data bytes | 0xC0000001 / 0xC0000004, bytes left at 8 | the same refusal |
| c11 | 0x32 GET_DESCRIPTOR(device) on the first bulk pipe's handle, no default-pipe flag, `Timeout` 5000 | 7: at once, 0xC000000D / 0x80000600 (`INVALID_PIPE_HANDLE`). Vista: pending; the first run 0xC0000001 / 0xC0000004, 0 bytes, in 3.7 to 8.3 ms; the second 0xC0000120 / 0xC0010000 (`CANCELED`), 0 bytes, after 5.15 to 6.24 s | the same refusal |
| c12 | 0x32, NULL handle, no default-pipe flag | at once, 0xC000000D / 0x80000600 | the same refusal |
| c13, c14 | 0x32, header `Length` 8 short, 16 long | at once, 0xC000000D / 0x80000300 (`INVALID_PARAMETER`) | the same refusal |
| c15 | 0x32 GET_DESCRIPTOR(device) with the OUT direction flag | 0xC0000001 / 0xC0000004, bytes left at 18 | the same refusal |
| c16 | 0x32, `Timeout` 0xFFFFFFFF | success, 18 bytes | the same refusal |
| c17 | 0x32 on the bulk pipe's handle, `Timeout` 1000 (round 3) | 7: at once, 0x80000600. Vista: 0xC0000120 / 0xC0010000 after 1.07 to 1.52 s | the same refusal |
| c18 | the same, `Timeout` 1 | 7: at once, 0x80000600. Vista: 0xC0000120 / 0xC0010000 after 0.52 to 0.72 s | the same refusal |
| c19 | the same, `Timeout` 0 | 7: at once, 0x80000600. Vista: still pending at 30 s; cancelled by the test (`IoCancelIrp`), completed 0xC0000120 / 0xC0010000 after 30.01 to 41.6 s in all | the same refusal |
| c20 | c02 again, after the bulk-pipe cases | success, 18 bytes | the same refusal |

## Windows 10 22H2, Microsoft's usbxhci

**What Windows 10's own drivers sent**, as the filter saw it (x64 and x86 alike; every reading):

| Sender (driver above the filter) | Device | SETUP | Request | `Timeout` | Flags, handle, `Length` | Result |
|---|---|---|---|---|---|---|
| `\Driver\HidUsb` | the keyboard (`USB\VID_0627&PID_0001`, which QEMU's mouse shares; only the keyboard has an output report) | `21 09 00 02 00 00 01 00` | SET_REPORT, Output, ID 0, interface 0, 1 byte | 5000 | 0x08 (default pipe, OUT), NULL, the structure's | success, 1 byte, 0.09 to 2.1 ms |
| `\Driver\USBHUB3` (filter below the root hub, after a restart) | the root hub | `23 03 08 00 0p ..` SET_FEATURE(PORT_POWER); `A3 00 00 00 0p 00 04 00` GET_STATUS(port); `A3 00 02 00 0p 00 08 00` GET_STATUS(port, extended); `23 01 10 00 0p ..` CLEAR_FEATURE(C_PORT_CONNECTION); `A0 00 .. 04 00` GET_STATUS(hub); `23 03 1B 00 0p ..` SET_FEATURE(selector 27) | hub class | 5000 | 0x08 or 0x09 (IN), the handle NULL or not, with the default-pipe flag | success |
| `\Driver\USBSTOR` | the stick | - | none sent | | | |

Under this project's driver (10 x64, the same filter): `HidUsb`'s SET_REPORT, refused at once, 0xC000000D / 0x80000200, in 0.4 ms; one in that reading.

**The case table through `usbxhci`** (status `NTSTATUS` / `USBD_STATUS`, as above):

| Case | Windows 10 x64 and x86, `usbxhci` | This project's driver, 10 x64 |
|---|---|---|
| c01, c02, c03, c05, c09, c16, c20 | success; 18 bytes (c09 0); 0.3 to 2.2 ms | at once, 0xC000000D / 0x80000200 |
| c04 (0x08) | success, 18 bytes; 0.08 to 0.7 ms | success, 18 bytes |
| c06, c07, c08 | 0xC0000001 / 0xC0000004, 0 bytes; 0.3 to 1.4 ms | the refusal |
| c10 | 0xC0000001 / 0xC0000004, bytes left at 8 | the refusal |
| c11, c17, c18, c19 (a bulk pipe's handle, no flag) | at once, 0xC000000D / 0x80000600 | the refusal |
| c12 (NULL handle, no flag) | at once, 0xC000000D / 0x80000600 | the refusal |
| c13, c14 (header `Length` 8 short, 16 long) | at once, 0xC000000D / 0x80000300 | the refusal |
| c15 (IN SETUP, OUT flag, `Timeout` 5000) | pending; 0xC0000120 / 0xC0010000, 0 bytes, after 3.1 to 7.0 s (the filter's time; the test driver's 3.2 to 12.6 s), then every device on the controller enumerated again; the next run 0xC000000E / 0x80000300 (the device gone) | the refusal |
| c21 (the same, `Timeout` 1000) | pending; 0xC0000120 / 0xC0010000 after 3.0 s (filter; 7.8 s at the test driver), the same re-enumeration; 10 x64, single | not read |
| c22 (the same, `Timeout` 0) | pending; 0xC0000120 / 0xC0010000 after 2.95 s, the same re-enumeration; 10 x64, single | not read |

## Step 1 under this project's driver

`rdcuxhci.sys` from this branch after design record 0005's step 1 (commit `2aa8dda`, rdc-usb-core at `3daf9d1ba44433c23dd98f124872a3025c5aeb5d`, the commit every `core.commit` names, in a detached worktree), built by `scripts/build.ps1` with every folder (the checks' self-tests in a first run, 171 passed, 0 failed; the build of every folder and the import check, 14 binaries, both flavours, in the run that passed), the test build packaged by `tests/guests/rdcu-nt/make-package.ps1`: `amd64\rdcuxhci.sys` `a7b2d4d31c1497e548c3822e3a4db9abefcfa7483c0074fd4c38b5468ebc5023` (signed in the package), `x86\rdcuxhci.sys` `668e1d7a54209301021d29846053875bebfb5c8c7ca3ca09944635c407d51468`, `x86\rdcuhlpr.sys` `1434f2f4d11b02b2d4c5596ae4f816a4c8f4b18178119cd92200e0b0db89dca5`. The guests: Windows 10 x64 and x86 as above (with the filter and the lock keys, `--watch`), Windows 7 SP1 x64 as above, Windows 2000 Professional SP4, xHCI98's image of `rdcuxhci-first-reading-nt-family.md` (`6c77e4f02bcdd251b25f2551646a62a5db8cd6f0b6173b15f29838037ccf32df`), only read. The test client as committed (x86 test driver for the XP target, which also loads on 2000; x86 client built with MSVC 6.0). One reading per system, each case twice; the two runs agreed on every status and byte count.

| Case | Windows 10 x64 and x86, 7 x64, 2000 |
|---|---|
| c01, c02, c03, c05, c16, c20 | pending; success, 18 bytes |
| c04 (0x08) | success, 18 bytes |
| c06, c07, c08 | 0xC0000001 / 0xC0000004, 0 bytes |
| c09 | success, 0 bytes |
| c10 | 0xC0000001 / 0xC0000004, bytes left at 8 |
| c11, c12, c17, c18, c19 (no default-pipe flag) | at once, 0xC000000D / 0x80000600 |
| c13, c14 (header `Length` 8 short, 16 long) | at once, 0xC000000D / 0x80000300 |
| c15, c21, c22 (IN SETUP, OUT flag; `Timeout` 5000, 1000, 0) | pending; success, 18 bytes: the direction from the SETUP packet; no device lost |

The times were 0.05 to 2.5 ms in every case. The trace (port 0xE9) held, per reading, `hcd: CONTROL_TRANSFER_EX refused, header length` for c13 and c14 (0x48 and 0x60 on x86, 0x80 and 0x98 on x64, twice each) and `hcd: CONTROL_TRANSFER_EX, timeout ms (not enforced)` with each other 0x32's `Timeout` (0, 1, 0x3E8, 0x1388, 0xFFFFFFFF); no `URB refused at dispatch` line of function 0x32.

**Who sent 0x32 there.** Windows 7 and 2000 sent none besides the test's (the first 0x32 line of each trace is the test's). On Windows 10 x64, under the filter, `HidUsb`'s SET_REPORT (`21 09 00 02 00 00 01 00`, `Timeout` 5000) completed with success, 1 byte, eight times in the reading, at the keyboard's start, the mouse's and the stick's arrival and at each lock key. On Windows 10 x86 (its controller's install asked for a restart, taken before the devices were plugged) the same: eight SET_REPORTs from `HidUsb`, each completed with success.

**The keyboard's LEDs on Windows 10** (QEMU's capture of the keyboard's packets, `kbd-<start>.pcap`): after the configuration and the report descriptor, SET_REPORT(Output, ID 0) with data `00`, then, for the host's Caps Lock, Num Lock and Scroll Lock pressed twice each through QEMU's keyboard input, `02`, `00`, `01`, `00`, `04`, `00`, and `00` once more at the stick's arrival, each completed by the device with status 0, on x64 and on x86 alike: the LED bits Windows set (2 Caps Lock, 1 Num Lock, 4 Scroll Lock) reached the keyboard. Under the earlier build (`977a671`), the same request was refused before it reached the device.

## Notes

1. **How the requests were sent.** From the kernel, by a driver in the device's own stack, as a client driver sends them: `urb32t.sys`, attached above the device's PDO, builds each URB in nonpaged pool and sends it with `IRP_MJ_INTERNAL_DEVICE_CONTROL` / `IOCTL_INTERNAL_USB_SUBMIT_URB` in an IRP of its own; it waits up to 30 s and then cancels the IRP itself (only c19 on Vista reached that). The time is `KeQueryPerformanceCounter` around the call and the wait; under TCG on a host running up to seven guests, the times say only which side of a timeout a transfer ended on.
2. **The stall** of c06 to c08, c10 and c15 is QEMU's `usb-storage` answering a request it does not know; which stage stalled is not read. c11's first run on Vista stalled the same way: the control transfer went to the bulk endpoint.
3. **A transfer kept pending.** QEMU's devices answer every control request on the default pipe at once, so no default-pipe case could outlast a timeout. On Vista, a control transfer on the bulk pipe's handle, after the first had stalled there, stayed pending, which gave the timeout's readings (c11's second run, c17 to c19). The same requests on 7 were refused before reaching the device, so whether 7 enforces a timeout, and how, was not read.
4. **The 1 ms timeout** (c03, c07, c18). On the default pipe it never ended a transfer of up to 325 ms; on Vista's pending transfer it ended it after 0.52 to 0.72 s. The stack's timeout check runs at a granularity of the order of half a second to a second; its mechanism was not read.
5. **This driver's trace** (port 0xE9): `hcd: first URB of function=00000032` once, then one `URB refused at dispatch, function/status=32000200` per 0x32 URB; no other 0x32 line in the start. No other driver in those starts sent a 0x32.
6. **Windows 10** sent two 0x32 to this driver in the earlier readings (`rdcuxhci-first-reading-nt-family.md`, note 7): the first on the keyboard's PDO after its configuration, the second after the stick's configuration. The filter's readings name the sender, `HidUsb`'s LED SET_REPORT, on 10 x64 under this driver as under `usbxhci`; that the earlier second one was the same request again (sent when the stick arrived, as `HidUsb` did under `usbxhci` in one reading) is likely but was not read, since that trace names no SETUP.
7. **The filter** (`urb32f.sys`) is a pass-through WDM filter: it changes no IRP; for a 0x32 it sets a completion routine that writes one line. It was set only on the overlays; on x64 it was test-signed as the test driver. The driver it names is the one directly above it in the device's stack, the caller of `IoCallDriver`.
8. **The lost device on `usbxhci`** (c15, c21, c22) is an emulator reading: what QEMU's `qemu-xhci` and `usb-storage` did with an OUT data stage on an IN request, and why `usbxhci` then enumerated every device again, was not read. The same case on Vista's and 7's `usbehci` stalled at once (Per case, c15).

## Not read

- **Microsoft's `usbxhci` on Windows 8 and 8.1**: not read (the maintainers' decision); Windows 10 was read.
- **The timeout on `usbxhci`**: no transfer stayed pending for its timeout alone to end it (Windows 10, item 7.5); a device that holds a control transfer on the default pipe pending would read it.
- **Which device `HidUsb`'s SET_REPORT went to** when QEMU's keyboard and mouse were both present: they share their hardware ids, so the filter's line does not tell them apart; only the keyboard has an output report.
- Microsoft's UHCI and OHCI drivers, and a full-speed device.
- **Windows 2000 and XP** with 0x32 (their `usbport` is said in xHCI98's comment to refuse it as unknown); **Windows 98 SE**: its kit does not name 0x32 (design record 0005, section 1).
- **Whether Windows 7 or 10 enforces a timeout**, and a timeout on the default pipe on any system (note 3, item 7.5).
- **Step 1's timeout**: no case under this driver reads a timeout (step 2 is not made); and on 98 SE and ME, which were not read with step 1.
- **The 0x08 refusals** to compare (NULL handle without the flag, header length) on Windows' own stack: only the 0x08 success case was read.
- **Real machines**: none.
