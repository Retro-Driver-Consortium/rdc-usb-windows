# 0005 - URB_FUNCTION_CONTROL_TRANSFER_EX in the xHCI bus driver's URB layer

**Status: Agreed under the maintainers' decision in roadmap question 2029 for step 1.** Step 1 was already in this record at `f15efd74` when the blanket agreement was entered (roadmap, "Decided for every RDC repository"). Step 1 reads and traces the timeout. The timeout enforcement of step 2 is required before 0x32 is called supported.

**Roadmap:** question 48 (maintainers: "Read Microsoft's driver first"), and the tasks it serves: 2.5 (the requests Windows' own class drivers send) and 2.6 (a cancelled transfer's status as each Windows' own USB stack reports it). The contract change of section 5 is rdc-usb-core's to make, in a record of its own there.

**What it was written from.**

- This repository at `977a671` (`dev`) when proposed, and at the merge of `dev` `357475d` for step 1: `AGENTS.md` ("The rules that define this repository": "Do not refuse what a client driver sends unless there is evidence the operating system's own USB stack refuses the same input"); `src/wdm/rdcu_hcd_urb.c` (`hcdIsControl`, `hcdControlRequest`, `hcdUrbMinLength`, `hcdSubmitUrb` and its dispatch's `default:` branch); `docs/testing/rdcuxhci-first-reading-nt-family.md`, note 7.
- rdc-usb-core: `candidate/xhci98/xhci_pipe.h` and `xhci_pipe.c` (`XhciPipeCheckRawSetup`) at `1fc980587c71db9e089e633151b55733bdcb27f8`, the commit `src/wdm/core.commit` names; `src/include/rdcuhost.h` at `3daf9d1` (the transfer description `struct RdcuXfer`, `RdcuXferSubmit`, `RdcuXferCancelRequest`, `RdcuDevControl`, the status codes), read only.
- The kits' headers, read, not copied (`docs/media-and-kits.md`): WDK 7.1 (7600.16385.1) `inc\api\usb.h` and `inc\ddk\usbdlib.h`; the Windows SDK 10.0.28000.2526 package, `c\Include\10.0.28000.0\shared\usb.h` and `usbioctl.h`; the WDK 10.0.28000.2526 x64 package, `c\Include\10.0.28000.0\km\usbdlib.h`; the Windows Server 2003 SP1 DDK (3790.1830), `usb.h` of its `wnet` headers (`wnet_DDKINCS.cab`); the Windows 2000 DDK's `usbdi.h`; the Windows 98 DDK's `usbdi.h`.
- The readings of `docs/testing/urb32-control-transfer-ex.md`, taken with the test client in `tests/guests/urb32` (test scaffolding).

## 1. What the request is (from the headers)

| Fact | Where it is read |
|---|---|
| `URB_FUNCTION_CONTROL_TRANSFER_EX` is `0x0032`, defined under `#if (_WIN32_WINNT >= 0x0600)`, beside `URB_FUNCTION_RESERVE_0X0033` and `_0X0034` | WDK 7.1 `inc\api\usb.h`; SDK 10.0.28000.0 `shared\usb.h`, the same guard |
| The URB is `struct _URB_CONTROL_TRANSFER_EX`, under the same guard, the union member `UrbControlTransferEx`; WDK 7.1's comment above it: "Suported for Windows Longhorn and later" | the same two files |
| Its fields, in order: `Hdr` (`struct _URB_HEADER`), `PipeHandle` (`USBD_PIPE_HANDLE`), `TransferFlags` (`ULONG`), `TransferBufferLength` (`ULONG`), `TransferBuffer` (`PVOID`), `TransferBufferMDL` (`PMDL`), `Timeout` (`ULONG`), on `WIN64` `Pad` (`ULONG`), `hca` (`struct _URB_HCD_AREA`), `SetupPacket` (`UCHAR[8]`) | the same two files |
| `Timeout`: WDK 7.1's comment on the field: "*optional* timeout in milliseconds for this request, 0 = no timeout". The current SDK's header carries no comment on it | WDK 7.1 `inc\api\usb.h` |
| The layout beside `struct _URB_CONTROL_TRANSFER` (function 0x08): every field is at the same place except that `Timeout` (and on 64-bit `Pad`) stands where 0x08 has `UrbLink` (`struct _URB *`); the two have the same size. Measured by the test driver: 136 bytes on x64 with `Timeout` at offset 56, 80 bytes on x86 with `Timeout` at offset 36 | the same headers; `docs/testing/urb32-control-transfer-ex.md` |
| No builder macro for it in `usbdlib.h` | WDK 7.1 `inc\ddk\usbdlib.h`; WDK 10.0.28000.0 `km\usbdlib.h` |
| The Windows Server 2003 SP1 DDK's `usb.h` ends at `URB_FUNCTION_SYNC_CLEAR_STALL` `0x0031`: no 0x32 | WS2003 SP1 DDK, `wnet` `usb.h` |
| The Windows 2000 DDK's and the Windows 98 DDK's `usbdi.h`: `URB_FUNCTION_LAST` `0x0029` | each kit's `usbdi.h` |

So the request first appears in the kit headers for Windows Vista (`_WIN32_WINNT` 0x0600); no kit for Windows 98, 2000, XP or Server 2003 declares it. A client for those systems can still send it, by defining the number and the layout itself; what the readings show is only that no ordinary sender exists there (section 2: no trace of 98 SE, ME, 2000 or XP holds one).

## 2. What was seen

**Who sends it.** In the test build's port 0xE9 traces of every earlier NT-family and 9x reading (`tests/guests/rdcu-nt`, `rdcu-9x`), the line `hcd: first URB of function=00000032` appears only on Windows 10 22H2, x64 and x86, in the start where the devices were plugged: once after the first device (the keyboard on port 1) had been configured, its interrupt pipe started and the PnP manager's queries to its PDO answered; once after the stick on port 4 had been configured and its interfaces queried (`rdcuxhci-first-reading-nt-family.md`, note 7). This driver is itself the bus driver of those devices (no `usbhub.sys` sits between), so the sender is a driver in that device's own stack, above the PDO. No trace of 98 SE, ME, 2000, XP, Vista, 7 or 8.1 holds a 0x32, and in the readings of section 2's table Vista and 7 sent none besides the test's own.

A test-only filter below each USB and HID device on Windows 10 22H2 (x64 and x86) names it: `HidUsb`, setting the keyboard's LEDs, with SETUP `21 09 00 02 00 00 01 00` (HID class SET_REPORT, an Output report with ID 0, interface 0, one byte), `Timeout` 5000, `USBD_DEFAULT_PIPE_TRANSFER`, a NULL handle, the structure's `Length`; sent when the keyboard starts and whenever its LED state is set afresh. Under `usbxhci` it succeeds in about a millisecond; under this driver it is the request refused, so on Windows 10 the keyboard works but its LEDs (Caps Lock, Num Lock, Scroll Lock) are not set. `USBSTOR` sends none. Windows 10's hub driver `USBHUB3` sends every hub class request as 0x32 too, with `Timeout` 5000, but to its hub's PDO; this driver runs its own hubs and root hub, so those do not reach it.

**What Windows' own stack does with it** (emulator readings, `docs/testing/urb32-control-transfer-ex.md`: Microsoft's `usbehci` and `usbport` on QEMU's `usb-ehci`, Vista SP2 and 7 SP1, 32-bit and 64-bit, each case read two to four times per system with the same status every time; Microsoft's `usbxhci` on `qemu-xhci`, Windows 10 22H2 x64 and x86, one or two readings per case and system; Windows 8 and 8.1 not read):

| Case | Windows' own stack | This driver today |
|---|---|---|
| GET_DESCRIPTOR(device) on the default pipe, `Timeout` 0, 5000, 1, 0xFFFFFFFF | success, 18 bytes, in 1 to 325 ms; the same as function 0x08 | refused at once: `USBD_STATUS_INVALID_URB_FUNCTION` (0x80000200), `STATUS_INVALID_PARAMETER` |
| `Timeout` 1 against a transfer of 1 to 325 ms on the default pipe | completed with success: not ended early | refused |
| A transfer that stays pending (Vista: a control transfer on a bulk pipe's handle), `Timeout` 1, 1000, 5000 | ended `USBD_STATUS_CANCELED` (0xC0010000) with `STATUS_CANCELLED` (0xC0000120), after 0.52 to 0.72 s, 1.07 to 1.52 s, 5.15 to 6.24 s | refused |
| The same, `Timeout` 0 | still pending after 30 s (then cancelled by the test) | refused |
| Windows 10 (`usbxhci`): a transfer that stays pending | none stayed pending for its timeout alone to end it (below); the timeout on `usbxhci` was not read | refused |
| A request the device stalls, IN or OUT, any timeout | `USBD_STATUS_STALL_PID` (0xC0000004), `STATUS_UNSUCCESSFUL`; IN 0 bytes; OUT `TransferBufferLength` left at 8 | refused |
| OUT with no data stage | success | refused |
| Short transfer allowed, `wLength` 255 | success, 18 bytes | refused |
| A NULL pipe handle without `USBD_DEFAULT_PIPE_TRANSFER` | refused at once, `USBD_STATUS_INVALID_PIPE_HANDLE` (0x80000600), `STATUS_INVALID_PARAMETER` | refused, as an unknown function |
| A bulk pipe's handle without the flag | 7 and 10: refused at once, as the NULL handle. Vista: sent to the bulk endpoint (stalled there, then pending until its timeout) | refused, as an unknown function |
| A non-NULL handle with the flag (10: `USBHUB3`'s requests to the root hub) | served on the default pipe | not read |
| Header `Length` 8 short or 16 long | refused at once, `USBD_STATUS_INVALID_PARAMETER` (0x80000300), `STATUS_INVALID_PARAMETER` | refused, as an unknown function |
| An IN SETUP with the OUT direction flag | the direction was taken from `TransferFlags`. Vista and 7: the stall status at once. 10: pending, then `USBD_STATUS_CANCELED` with `STATUS_CANCELLED` after 3 to 7 s whatever its `Timeout` (0 included), and every device on the controller enumerated again | refused |

QEMU's devices answer every control request on the default pipe at once, so the timeout was read only on the pending transfer that Vista's acceptance of a bulk handle gave; whether 7 and 10 enforce a timeout was not read (section 7). On 10 the only transfers that stayed pending (an IN SETUP sent with the OUT flag) ended the same way with `Timeout` 0, 1000 and 5000: by `usbxhci`'s own recovery, which also re-enumerated every device, not by the timeout.

So Windows' own stack accepts 0x32 on Vista, 7 and 10 and serves it as a control transfer on the default pipe; this driver's refusal contradicts `AGENTS.md`'s rule, and on Windows 10 costs the keyboard its LEDs. `Timeout` is in milliseconds, 0 is none, and Windows' own stack enforces it at a granularity of the order of half a second to a second, ending the transfer as a cancelled one. Windows' own stack does refuse some malformed forms (a NULL handle without the default-pipe flag; on 7 and 10 any handle without it; a header length other than the structure's), which the rule would allow this driver to refuse too.

## 3. What changes

In `src/wdm`'s URB layer (`rdcu_hcd_urb.c`, with `rdcu_urbx.h`), host-side. Step 1 is made (adopted for the work, section 8); step 2 is not.

1. **Served on the 0x08 path.** `hcdIsControl` counts 0x32 as a control transfer, and `hcdControlRequest` gives it the 0x08 case: the SETUP packet the client gives, sent raw (`XhciPipeCheckRawSetup`, never the vendor or class interpretation or `XhciPipeBuildSetup`), its buffer, its MDL, with the same refusals of SET_ADDRESS, SET_CONFIGURATION and SET_INTERFACE, which the bus performs itself. The code names neither `struct _URB_CONTROL_TRANSFER_EX` nor `URB_FUNCTION_CONTROL_TRANSFER_EX` (the Windows 2000 DDK, which builds the x86 driver, declares neither): the function is the core's `XHCI_PIPE_URB_CONTROL_TRANSFER_EX`, the URB is read through `struct _URB_CONTROL_TRANSFER`, and `Timeout` as one ULONG at `UrbLink`'s offset (36 on x86, 56 on x64; on x64 the next ULONG is padding), with compile-time assertions that the structure is 80 or 136 bytes and of the offsets used (`rdcu_urbx.h`, `rdcu_hcd_urb.c`).
2. **Exact length** (Q2). At dispatch, after the IRP's stamp and before any field past the header is read, a 0x32 whose header `Length` is not the structure's size (80 on x86, 136 on x64) is completed at once with `USBD_STATUS_INVALID_PARAMETER` and `STATUS_INVALID_PARAMETER`, and counted as malformed, as every Microsoft stack read refuses it (c13, c14); this also keeps the driver from reading past an undersized header. This is a check of its own: `hcdUrbMinLength` and `XhciPipeUrbHeaderCheck` only count a short header and accept a long one, and the rule they keep for every other function, the Windows 2000 audio case included, is unchanged.
3. **The default-pipe flag required** (Q3). A 0x32 without `USBD_DEFAULT_PIPE_TRANSFER` is refused with `USBD_STATUS_INVALID_PIPE_HANDLE` and `STATUS_INVALID_PARAMETER` whatever its handle, as Windows 7's and 10's stacks refuse it; with the flag it goes to endpoint 0 and its handle is not read, as the 0x08 path does. The 0x08 path's own rule (a NULL handle without the flag served) is unchanged.
4. **Direction from the SETUP packet** (Q3), a deliberate difference from Microsoft's stacks on contradictory input: the data stage's direction is `bmRequestType`'s, as for 0x08, where Windows' own stacks followed `TransferFlags`. The reason is the readings of c15, c21 and c22: following the flag against the SETUP packet stalled on Vista and 7, and on Windows 10 `usbxhci` held the transfer and then enumerated every device on the controller again. Those are emulator readings of QEMU's devices, not proof of what a real device does.
5. **The timeout, step 1: read and traced, not enforced.** The test build traces each 0x32's `Timeout` at dispatch. A transfer completes when the device completes it, as with 0x08; one the device never completes holds its IRP until it is cancelled (its client's cancel, an abort, a removal), as an 0x08 does today. Every transfer a device completes within its timeout gets the status Windows' own stack gives; `HidUsb`'s LED request on Windows 10 is such a transfer. **This step is incomplete**, and is recorded so wherever it is described.
6. **The timeout, step 2: enforced** (not made), once rdc-usb-core's transfer description carries a deadline (section 5): a transfer with `Timeout` not 0 that has not completed `Timeout` milliseconds after it was accepted is ended as a cancelled transfer is ended (task 2.6) and completed with `USBD_STATUS_CANCELED` and `STATUS_CANCELLED` (Q4). The evidence for that status is narrow: Vista's `usbport` completed timed-out transfers so (c11, c17 to c19); Windows 10's own timeout was not read (its pending transfers ended with that status by its own recovery, not by their timeout).

**What stays.** Every other function's handling; the 0x08 path; the refusal of the other unknown functions (among them Windows 8's `GET_ISOCH_PIPE_TRANSFER_PATH_DELAYS`), each to be weighed against the rule on its own evidence. The comment at the dispatch's `default:` branch no longer says that the stock `usbport` of 2000 and XP refuses 0x32: that was not a recorded reading.

**On Windows 98, ME, 2000 and XP** (Q6): served as on every other Windows version. Their kits do not declare 0x32, but a client can define the number and layout itself; the readings show only that no ordinary sender exists there. One behaviour everywhere; whether those systems' own stacks refuse it was not read. Nothing in the change depends on the system's headers.

## 4. Where it belongs

- **Host-side, in `src/wdm`:** recognising 0x32, reading its fields, the header-length and pipe-handle rules, and the mapping of the outcome to `USBD_STATUS` and `NTSTATUS`. URBs are Windows' form of a request; rdc-usb-core does not see them.
- **The deadline is a core matter.** The transfer description of rdc-usb-core's contract, `struct RdcuXfer` in `src/include/rdcuhost.h`, has no deadline: a transfer ends when the controller completes it or when it is cancelled, and cancellation is per pipe (`RdcuXferCancelRequest` marks every transfer of the pipe). A host that times out one control transfer by cancelling its pipe would also end the others queued on endpoint 0. The core's synchronous `RdcuDevControl` has a deadline of its own (G14), but it is the core's own work-context call, not the path a client's transfer takes. `RDCU_E_TIMEOUT` exists among the status codes.

## 5. What the contract's transfer description needs (for step 2)

Adopted for the work (Q5): the deadline lives in rdc-usb-core's transfer description, `struct RdcuXfer` in `src/include/rdcuhost.h`, a change for rdc-usb-core to make in a record of its own there; rdc-usb-core is not changed by this record. What that change must give:

- **The field and its clock.** A timeout in milliseconds in the transfer description, filled by the owner; the clock starts when `RdcuXferSubmit` accepts the transfer, not when the owner fills it or the controller starts it.
- **0 disables it.** A transfer with 0 has no deadline and ends only by completion, cancel or removal.
- **The whole ULONG range works**: every value up to 0xFFFFFFFF is a deadline, computed on a 32-bit millisecond clock that wraps (compared modulo 2^32, as the contract's frame numbers are), so a large value neither overflows nor ends at once.
- **Resolution, rounding and lateness stated**: the granularity of the timer that checks it, that a deadline is never early (rounded up), and the most it may be late, so a host can state what a client gets. Windows' own stack ran 0.15 to 1.2 s late in the reading (Vista).
- **Exactly one completion.** Timeout, completion, cancel and removal race; whichever wins, the transfer's callback runs once, its status saying which (`RDCU_E_TIMEOUT` for the deadline), as the contract already requires of a cancel racing a completion.
- **Only the selected transfer expires.** The other requests on endpoint 0 keep their data, their order and their eligibility to run; a deadline is not a pipe-wide event.
- **Not by `RdcuXferCancelRequest`.** Today's cancel marks every transfer of the pipe; it is not to be used to end one transfer at its deadline.

The other answer, a per-transfer cancel in the contract with the timer in the host (Q5 (b)), would leave every host to repeat the timer and to solve the race itself.

## 6. Tests

- Host: `tests/host/test_urbx.c` (`tests/run-host-tests.ps1`): the length rule on x86 and x64 sizes, the default-pipe flag, the `Timeout` read at its offsets, and the direction from the SETUP packet through the core's `XhciPipeCheckRawSetup`, with the SETUP packets the readings sent.
- `tests/guests/urb32` against the changed driver on Windows 10 x64 and x86, Windows 7 x64 and Windows 98 SE or 2000, on `qemu-xhci`: every case's status and bytes as Windows' own stack gave them where section 3 follows it, and as section 3 says where it does not (direction); each case twice; and the Windows 10 keyboard's LEDs set through `HidUsb`'s 0x32 (the output report in QEMU's packet capture).
- The class devices of the NT-family reading (`tests/guests/rdcu-nt`) on Windows 10 x64 and x86: no `URB refused at dispatch` line of function 0x32 in the test build's trace, the devices working as before; with `tests/guests/urb32`'s filter (`--hc xhci --watch`), `HidUsb`'s SET_REPORT completed with success in the filter's line, as under `usbxhci`.
- Windows 98 SE and 2000 (`tests/guests/rdcu-9x`, `rdcu-nt`): unchanged readings, no 0x32 in the trace.
- Read for step 1 (`docs/testing/urb32-control-transfer-ex.md`, "Step 1 under this project's driver"; emulator readings, one per system, each case twice): on Windows 10 x64 and x86, 7 x64 and 2000 every case as items 1 to 4 of section 3 say, the Windows 10 keyboard's LED reports (`02`, `01`, `04` and `00`) reaching the device; the host suite 40 checks, 0 failures; the arrival check 0 differences. Not read: Windows 98 SE and ME with step 1, and any timeout (step 2).
- Step 2 only: a transfer kept pending past its `Timeout` under this driver, against Vista's reading (the status, and the time against the deadline's stated granularity); a device that holds a control transfer on the default pipe pending is needed for it, since this driver does not send a control transfer to a bulk endpoint (Q3; section 7).

## 7. Not read, and how it could be

- **Microsoft's `usbxhci` on Windows 8 and 8.1** (not read, by the maintainers' decision). Windows 10's was read.
- **A timeout on the default pipe, and on Windows 7 and 10.** QEMU's device models answer control requests on the default pipe at once; the timeout was read only on Vista's pending transfer on a bulk handle, and Windows 7 and 10 refuse that form. A device that holds a control transfer pending (for example `usb-redir` with a peer that does not answer, or a real device) would read it on the default pipe and on 7 and 10.
- **Windows' own stack on Windows 2000 and XP** with 0x32.

## 8. Questions for the maintainers

- **Q1. Serve 0x32?** (a) Serve it as a control transfer on the default pipe, the timeout read and not enforced at first, enforced later (step 2). (b) Serve it with the timeout enforced from the start, which waits for Q4 and Q5. (c) Keep refusing it.
  - Step 1: (a), made as step 1 on the 0x08 path, the timeout read and traced but not enforced, recorded as incomplete; step 2 required before 0x32 is called supported (section 3).
- **Q2. A header `Length` other than the structure's.** (a) Served as the layer serves short headers of every other function (proposed when written). (b) Refused with `USBD_STATUS_INVALID_PARAMETER`, as Windows' own stack refused it in the reading.
  - Step 1: (b), for 0x32 only, by an equality check before its body is read (section 3, item 2); every other function's rule unchanged.
- **Q3. The pipe handle and the direction.** (a) As the 0x08 path: a NULL handle without the flag served on the default pipe, a non-NULL one without the flag refused with `USBD_STATUS_INVALID_PIPE_HANDLE` (as 7 refuses it; Vista sent it to the bulk endpoint), the direction from the SETUP packet (proposed when written). (b) As Windows 7's stack in the reading: every handle without the flag refused with `USBD_STATUS_INVALID_PIPE_HANDLE`, and the direction from `TransferFlags`.
  - Step 1: split. The handle as (b): the default-pipe flag required whatever the handle, `USBD_STATUS_INVALID_PIPE_HANDLE` without it, as 7 and 10. The direction as (a): from the SETUP packet, a deliberate difference from Microsoft's stacks on contradictory input, for the reason of section 3, item 4.
- **Q4. The status of a timed-out transfer.** (a) `USBD_STATUS_CANCELED` with `STATUS_CANCELLED`, as Vista's `usbport` completed a timed-out transfer and as Windows 10's `usbxhci` completed the pending transfers it ended (proposed). (b) `USBD_STATUS_TIMEOUT` with `STATUS_IO_TIMEOUT`, which no reading showed. (c) Decided after a reading of `usbxhci`'s timeout with a device that holds a control transfer pending.
  - Adopted for the work, open to the maintainers: (a), for step 2. The evidence is Vista's alone; Windows 10's own timeout was not read.
- **Q5. Where the deadline lives.** (a) A deadline field in rdc-usb-core's transfer description (proposed). (b) A per-transfer cancel in the contract, the timer in the host.
  - Adopted for the work, open to the maintainers: (a), with the requirements of section 5 for the later change in rdc-usb-core; rdc-usb-core is not changed now.
- **Q6. Windows 98, ME, 2000 and XP.** (a) Served as everywhere else (proposed). (b) Refused there, as those systems' own `usbport` was said to in a comment, not a reading.
  - Step 1: (a), served on every Windows version (section 3).
