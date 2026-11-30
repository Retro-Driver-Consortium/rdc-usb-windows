# 0011 - The xHCI bus driver's request interface: which of xHCI98's request handling stands, and streams in the Windows 8 shape with a private extension

**Status: Agreed** under the maintainers' blanket decision (`AGENTS.md`, "How work is done"), an independent review agreeing it. Written for task 2.1. The shape is the maintainers' decision (maintainers: "Windows 8 shape + extension"; `roadmap.md`, task 2.1; `architecture.md`, "Streams, and where the UAS driver lives"), and questions Q1 to Q6 of section 13 are answered by the maintainers (roadmap questions 118 to 123). Brought in line with rdc-usb-core's contract and streams header as they stand at its `dev` `d3a3a82` (contract 0.15), and with the Windows header built here since (section 14, with question Q7, roadmap question 1432, decided under the maintainers' standing instruction by its recommended option, not by the maintainers' own choice). Document only: no code changes with it.

**Roadmap:** task 2.1 (this record); it is the design that tasks 5.1 (streams in the bus driver, with the recovery rules and the controller flag), 5.6 (the bus side of the stream checks) and 5.7 (Windows' own UAS driver above this bus) are built and tested to; and rdc-usb-class-drivers' tasks 1.4 (how a WDM front end supplies the core over the bus's URB interface, its streams part) and 4.4 (streams through the decided interface, streamless at USB 2.0). Question 23 left the extension's names to this record (design record 0001, Q16). Left to other records and tasks: the code (task 5.1); the controller logic of streams, rdc-usb-core's (its Phase 4); which UAS driver the installer binds on which Windows (Phase 11); the UAS driver itself (rdc-usb-class-drivers, Phase 4 there).

**What it was written from.**

- This repository at `66bac47` (`dev`): `AGENTS.md`; `docs/architecture.md`, "Streams, and where the UAS driver lives"; `docs/gap-analysis/streams.md`, sections 1 to 4, whose readings of Microsoft's pages, of the kits and of xHCI98's static reading of Windows 8 are used here as that file records them and were not repeated; design record 0001 (section 4.3, the private headers; section 6, the renames; Q16); `roadmap.md`, tasks 2.1, 5.1, 5.7 and question 23. In `src/wdm`, read only (code is being moved there by other work; the functions are named, not line numbers): `rdcu_hcd_urb.c` (`hcdSubmitUrb`'s dispatch to `hcdStaticStreamsUrb`; the internal device control's switch; `hcdStreamsIoctl`, `hcdStaticStreamsUrb`, `hcdCapabilityIoctl`, `HcdUrbIsUsbdxQuery`), `rdcu_hcd_cfg.c` (`hcdCfgStaticStreams`, `hcdCfgStreamsRequest`, `hcdCfgStreamsOpen`, `hcdCfgStreamsCloseHandle`, the stream Set TR Dequeue backstop), `rdcu_hcd_pdo.c` (`UsbdxStreams`, `UsbdxMaxStreams`), `rdcu_hcd_ctl.c` (`hcdStreamDeqApplies`), `rdcu_hcd_io.c` (`OwnClient`), `rdcu_hcd_inj.c` (fault 33), `rdcu_usbdx.h` and `rdcu_usbdx.c`, `rdcuxhci.inf` and `rdcuxhci-amd64.inf` (`RdcUsbXhciStreamDequeueAvoid`); `src/include/rdcu_xfer.h`.
- rdc-usb-core at `89881157a776eccbed19fb650da6a9d0164028a3`, the commit `src/wdm/core.commit` names: `candidate/xhci98/rdcu_streams.h` (the private streams request as it arrived, renamed), `xhci_stream.h` and `xhci_stream.c` (`XhciStreamAckFlags`, which includes `rdcu_streams.h`); its `roadmap.md`, Phase 4.
- rdc-usb-class-drivers at `6f32b62`: `docs/roadmap.md`, tasks 1.4, 4.4 and 4.6, question 6 (xHCI98's `src/uas` adopted for the work as the base of UAS).
- xHCI98 3.6.0.0, commit `044021d0178de83f8c6b0818bc3aa1ecc10cc2f5`: `src/uas/uas_streams.h` and `uas_streams.c` (the one file of its UAS driver that meets the bus's streams); its design record 13, sections 6.12 and 6.13 (the static reading of Windows 8's binaries), and record 17, section 4.12.10 (the controller flag).
- The kits, read, not copied (`docs/media-and-kits.md`): WDK 7.1 (7600.16385.1) `inc\api\usb.h` (SHA-256 `6080d4df69b38f4b105aef0a04a4829fae386c7e46807aa8e7ca3bf4b18fd3fd`), `inc\api\usbioctl.h` (SHA-256 `1a49181009112ab3aa447b56815e8392e57de00aec4eeaa57a1fb769963b9f01`) and `inc\api\usbiodef.h` (SHA-256 `2b5a06f20b0ec798f3d19a54448f0f826f44d163d34d84fa605b2e6246525607`), read for this record; and the Windows 11 kit, 10.0.28000.2526 (the WDK x64 and SDK packages), as `gap-analysis/streams.md` section 1.5 read it, with the files' SHA-256 there. The Windows 8.1 kit is held and read (WDK 8.1, product 8.100.25984): `usb.h` (SHA-256 `7a334bcec5dfb09770a1a3641bf656932c97422f186e621bc63a5275969ba7ef`), `usbdlib.h` (SHA-256 `4f118e47491144260f455c9a83cb9f319e3191897656bff36d30d5db8da0a555`) and `usbspec.h` (SHA-256 `cdf07ecf849df402d2e5661e8f53315d2dbd75ca1fdf0501b1f817619972672c`), as `streams.md` section 1.6 records; no Windows 8 or 10 kit is held, and "Windows 8" for a declaration rests on the `NTDDI_WIN8` guard it sits behind in the 8.1 and Windows 11 kits (`streams.md`, "How to read the sources").
- Read again for section 14: this repository at `72a816cd` (`dev`): `src/include/rdcu_streams.h`, `src/include/README.md`, `tests/host/test_streams_map.c`, `src/wdm/core.commit`; and rdc-usb-core at `d3a3a82` (`dev`), read only: `src/include/rdcustream.h` and its design record 0027; `src/include/rdcuhost.h` (`RDCU_CONTRACT_MINOR` 15 at line 86, `RDCU_XFER`'s `StreamId` at line 397, `RdcuPipeReset` at lines 1803 to 1814, `RdcuDevReset` at lines 1816 to 1844); its design records 0056 (section 6.3, the upper half, row `UsbOpenStreams`: "none", proposal P8 in rdc-usb-class-drivers' record 0008's numbering, "the xHCI core's record; these cores refuse a stream"; question 1159) and 0061 (section 5, the features a host of the contract answers as off, the streams' grant among them); `src/xhci/README.md`, `src/xhci/rdcu_streams.h` and `src/include/README.md`.

## 1. The interface in one view

What a driver above the bus can send to a device's PDO, in four groups:

| Group | What | Who sends it | This record |
|---|---|---|---|
| A. Windows' ordinary USB requests | `IOCTL_INTERNAL_USB_SUBMIT_URB` with the URB functions of each Windows, and the other `IOCTL_INTERNAL_USB_*` requests (`RESET_PORT`, `CYCLE_PORT`, `GET_PORT_STATUS` and the rest) | Every class driver | Stands as it arrived (section 2), with record 0005 for function `0x32` |
| B. The Windows 8 shape | `GUID_USBD_INTERFACE_V1` (the `0x602` contract), the capability request `0x49104B`, `URB_FUNCTION_OPEN_STATIC_STREAMS` and `_CLOSE_STATIC_STREAMS`, transfers on stream handles, `0x220FB3` | Windows' own class drivers on 8 and later; this project's UAS driver on every Windows | Section 3: served on every Windows the bus runs on |
| C. The private extension | One internal request of this project's own, beside group B, for what group B cannot carry: that the bus is this project's, the controller flag, the client's declaration and the bus's acknowledgment | This project's UAS driver | Section 5: new |
| D. The private requests that arrived | `IOCTL_RDCU_OPEN_STREAMS`, `_CLOSE_STREAMS` (`rdcu_streams.h`); `IOCTL_RDCU_TRANSFER_POLICY`, `_TELEMETRY`, `_RESUME_STATE` (`rdcu_xfer.h`) | xHCI98's UAS driver, as it arrives in rdc-usb-class-drivers | Section 2: the transfer requests stand; the streams pair's place is question Q2's, answered: kept until the UAS driver has moved |

The recovery rules (section 4) belong to groups B and C together: one set of behaviour in the bus, and what a client may rely on depending on what the bus answered.

## 2. Which of xHCI98's request handling stands

| Part (as arrived in `src/wdm`) | Stands? | Why |
|---|---|---|
| The URB layer and the ordinary internal device controls (group A) | Stands as it arrived (record 0001); `0x32` as record 0005 | Not about streams; task 2.1 does not reopen what record 0001 carried |
| `GUID_USBD_INTERFACE_V1` at `0x602`, its six routines, the allocations on the bus's own list (`HcdUrbIsUsbdxQuery`, `HcdUrbQueryUsbdx`, `hcdUsbdx*`) | Stands | Windows' own UAS driver needs it (task 5.7), and under the decided shape this project's client uses it too (section 6) |
| The capability request `0x49104B` (`hcdCapabilityIoctl`) | Stands | As above. The streams count it answers is the device's (`UsbdxStreams`: the controller's count, `XhciUsbdxMaxStreams`, at SuperSpeed on a streaming controller; 0 otherwise) |
| `URB_FUNCTION_OPEN_STATIC_STREAMS` and `_CLOSE_STATIC_STREAMS` on the private machinery (`hcdStaticStreamsUrb`, `hcdCfgStaticStreams`), the grant exact | Stands, with one change: an open on an endpoint the client declared on (section 5) passes the declaration to the machinery in place of the 0 it passes today ("Windows 8's client declares nothing") | The change is the extension's whole effect on the public path |
| `0x220FB3` served as `IOCTL_INTERNAL_USB_RESET_PORT` (`XhciUsbdxIoctlAlias`); a short IN transfer on a `0x602` client's bulk or interrupt pipe completed as success (`XhciUsbdxShortOk`) | Stands | Windows 8's storage drivers and stack behave so (`streams.md`, section 2.2) |
| No operating-system gate: group B answered on 98 SE to 10, to whoever asks | Stands, now required | This project's UAS driver uses group B on 98 SE to 7 as well; the question `streams.md` section 4 left ("whether the Windows 8 shape is answered on 98 to 7 at all") is settled by the shape itself |
| The streams machinery behind `IOCTL_RDCU_OPEN_STREAMS` and `_CLOSE_STREAMS` (`hcdCfgStreamsOpen`, `hcdCfgStreamsCloseHandle`), with its recovery rules | Stands, as the one machinery under both group B and the private pair | One set of behaviour to test (section 4) |
| The private pair as a request a client sends (`hcdStreamsIoctl`, `hcdCfgStreamsRequest`) | Question Q2, answered (a): kept as a request until the adapted UAS driver reads on the decided shape, then removed from the interface | xHCI98's UAS driver, adopted as the base there, sends it as it arrives; the decided shape replaces it |
| The handshake in the pair's `Flags` (`RDCU_STREAMS_F_CLIENT_RECOVERS` in, `RDCU_STREAMS_F_ACK_CONTRACT` out), decided by `XhciStreamAckFlags` on a controller `RdcUsbXhciStreamDequeueAvoid` flags | Its meaning stands unchanged; it is carried by the extension (section 5) | The public open has no field for it (`streams.md`, section 2.2, last rows) |
| A grant smaller than asked, on the private pair only | Not carried to the decided shape (question Q4) | The public open is exact, and a client can compute what will be granted (section 3.4) |
| `rdcu_xfer.h`: `IOCTL_RDCU_TRANSFER_POLICY`, `_TELEMETRY`, `_RESUME_STATE` | Stand as they arrived | They are not streams: a High Speed UAS device asks the policy too. They are private requests of this project's own client and stay so; their codes are question Q1's |
| `OwnClient`, the marker that a PDO's client is this project's own UAS driver (set by the private pair and the policy request; it silences the per-URB notes of `hcdXferNotes`) | Stands; the extension's request sets it too | So the marker survives the private pair's removal |
| The check that `StreamInfoSize` equals `sizeof(USBD_STREAM_INFORMATION)` (`XhciUsbdxOpenCheck`), refused as `USBD_STATUS_INVALID_PARAMETER` | Question Q3 | Microsoft's page and xHCI98's reading of UCX disagree (`streams.md`, section 3.2) |
| `rdcu_streams.h` in rdc-usb-core's `candidate/xhci98/` (since its record 0048, `src/xhci/rdcu_streams.h`), included by the core's `xhci_stream.c` | Question Q6, answered as a split, and built: the stream meanings in rdc-usb-core's `src/include/rdcustream.h` (its record 0027); the Windows request codes and structures, with the arrived private pair, in this repository's `src/include/rdcu_streams.h` beside `rdcu_xfer.h`, which the builds stage in place of the core's copy (section 5.6; section 14) | `architecture.md`: the interface is "specified here, used there"; record 0001 section 4.3 left its place to this record |

## 3. The Windows 8 shape, as the bus serves it

### 3.1 The requests and structures

Each with the header that declares it. "Windows 11 kit" is 10.0.28000.2526, read for `streams.md` section 1.5, where each file's size and SHA-256 are given.

| Item | Value or members | Declared in |
|---|---|---|
| `IOCTL_INTERNAL_USB_SUBMIT_URB`, which carries every URB below | `FILE_DEVICE_USB` (`FILE_DEVICE_UNKNOWN`, `0x22`), function `USB_SUBMIT_URB` (0) | WDK 7.1 `usbioctl.h` line 76; `usbiodef.h` lines 48 and 171 |
| `URB_FUNCTION_OPEN_STATIC_STREAMS` | `0x0035` | Windows 11 kit `usb.h` line 196, behind `NTDDI_WIN8` (line 194) |
| `URB_FUNCTION_CLOSE_STATIC_STREAMS` | `0x0036`, in a `struct _URB_PIPE_REQUEST` (the endpoint's handle) | The same, line 197; `_URB_PIPE_REQUEST` WDK 7.1 `usb.h` line 714 |
| `URB_OPEN_STATIC_STREAMS_VERSION_100` | `0x100` | Windows 11 kit `usb.h` line 912 (`NTDDI_WIN8`, line 910) |
| `USBD_STREAM_INFORMATION` | `PipeHandle`, `StreamID`, `MaximumTransferSize`, `PipeFlags`, in that order | Windows 11 kit `usb.h` lines 914 to 919 |
| `struct _URB_OPEN_STATIC_STREAMS` | `Hdr`, `PipeHandle`, `NumberOfStreams` (`ULONG`), `StreamInfoVersion`, `StreamInfoSize` (`USHORT`), `Streams`; union member `UrbOpenStaticStreams` | Windows 11 kit `usb.h` lines 921 to 928 and 997 |
| `UsbBuildOpenStaticStreamsRequest` | An inline builder that sets the version and size; its count a `USHORT` | Windows 11 kit `usbdlib.h` line 172 (`NTDDI_WIN8`, line 168) |
| `GUID_USB_CAPABILITY_STATIC_STREAMS` | `{09051e1f-0dc9-4e6b-8b12-960cbd81aa8f}`; the answer a `USHORT` count | Windows 11 kit `usbdlib.h` line 506 |
| `USBD_CLIENT_CONTRACT_VERSION_602` | `0x602` | Windows 11 kit `usbdlib.h` line 352 |
| The transfers and recovery requests | `URB_FUNCTION_BULK_OR_INTERRUPT_TRANSFER` `0x0009`, `URB_FUNCTION_ABORT_PIPE` `0x0002`, `URB_FUNCTION_SYNC_RESET_PIPE_AND_CLEAR_STALL` `0x001E`; `IOCTL_INTERNAL_USB_RESET_PORT` (function `USB_RESET_PORT`, 1) | WDK 7.1 `usb.h` lines 150, 143, 172; `usbioctl.h` line 94, `usbiodef.h` line 49 |
| `GUID_USBD_INTERFACE_V1` `{deee98ea-c0a1-42c3-9738-a04606c84e93}`, its layout (Size 0x58 x86, 0x98 x64; version `0x602`; six routines), the capability request `0x49104B` and its block (version 1, size 0x20 / 0x28) | | **Declared in no header.** The GUID's bytes are data in the Windows 11 kit's x64 `usbdex.lib` and in the 10.0.22621.0 kit's x86 one (as `GUID_USBD_INTERFACE`), whose code also uses Size 0x58 at `0x602` and a block of 0x20 bytes; the layout and the request are xHCI98's static reading (record 13, section 6.13.1 and 6.13.2) (`streams.md`, sections 1.2 and 1.5) |

The Windows 8.1 kit declares the same: `usb.h` has `URB_FUNCTION_OPEN_STATIC_STREAMS` `0x0035` and `URB_FUNCTION_CLOSE_STATIC_STREAMS` `0x0036` (lines 186 and 187), `URB_OPEN_STATIC_STREAMS_VERSION_100` (line 676), `USBD_STREAM_INFORMATION` (lines 678 to 683), `struct _URB_OPEN_STATIC_STREAMS` (lines 685 to 691) and its union member `UrbOpenStaticStreams` (lines 747 to 750), all behind `NTDDI_WIN8`; `USBD_STATUS_INVALID_STREAM_TYPE` `0xC0000015` and `USBD_STATUS_INVALID_STREAM_ID` `0xC0000016` (lines 294 and 295); `usbdlib.h` has `UsbBuildOpenStaticStreamsRequest` (line 172) and `GUID_USB_CAPABILITY_STATIC_STREAMS` (line 494); `usbspec.h` has the endpoint companion descriptor's `MaxStreams:5` (line 609). There is no structure for the close request in `usb.h` and no builder for it in `usbdlib.h`. The recovery handshake and the controller flag are in no kit header; they are this project's extension (section 5). The file hashes are in `streams.md`, section 1.6. Reading these headers needs no compiler; compiling against them would need the Windows SDK 8.1's `sdkddkver.h`, which is not held.

Sizes (x86 / x64; `streams.md` section 1.2): `_URB_HEADER` 0x10 / 0x18; `_URB_OPEN_STATIC_STREAMS` 0x20 / 0x30; `USBD_STREAM_INFORMATION` 0x10 / 0x18. The bus's own declarations (`HCD_URB_OPEN_STREAMS`, `HCD_STREAM_INFO`) have the same members in the same order, and the amd64 build serves the x64 sizes.

### 3.2 The undocumented parts, recorded

`AGENTS.md` asks that undocumented internals be used only with the reason recorded. The V1 interface and `0x49104B` are such parts: Microsoft documents the client's routines (`USBD_CreateHandle`, `USBD_QueryUsbCapability`, `USBD_UrbAllocate`) but not what they send. There is no other way to serve Windows' own UAS driver (task 5.7): it asks the capability before any stream URB and fails its start at SuperSpeed without it (`streams.md`, section 3.4). For this project's own client the same parts are used so that one client runs on this bus and on Windows' own xHCI stack (section 6); question Q5 asks whether the client should instead read the count from the extension above this bus. What rests on xHCI98's reading is to be read on a running Windows 8 system under task 5.7 (section 12).

### 3.3 What the bus does with each request of the shape

| Request | The bus's answer |
|---|---|
| `IRP_MN_QUERY_INTERFACE`, `GUID_USBD_INTERFACE_V1`, Version `0x602`, Size exactly 0x58 / 0x98 | Filled, at a device or function PDO; any other size or version completed as it came, so the client takes its `0x600` path, as UCX |
| `0x49104B`, `STATIC_STREAMS` | The device's count (1 to 31) at SuperSpeed on a controller with streams; `STATUS_NOT_SUPPORTED` otherwise. A bad block: `STATUS_INVALID_PARAMETER`; the PDO gone: `STATUS_NO_SUCH_DEVICE` |
| `URB_FUNCTION_OPEN_STATIC_STREAMS` | Checked at dispatch (length, version `0x100`, the size, 1 to 31 streams, an array present), then served on the controller's thread. Served only when the plan grants exactly `NumberOfStreams`; the array filled with stream handles, Stream IDs 1 to n, `MaximumTransferSize` the controller's command size (`RdcUsbMaxTransferKB`, 1 MiB when the start read none) and `PipeFlags` 0. The declaration made by the extension, if any, is applied (section 5) |
| `URB_FUNCTION_CLOSE_STATIC_STREAMS` | Every stream's requests cancelled and the streams closed, on the endpoint's own handle |
| A bulk transfer on a stream's handle | Queued on that stream's ring |
| `0x220FB3` | As `IOCTL_INTERNAL_USB_RESET_PORT` |

The private machinery's answers map to URB status as `XhciUsbdxStreamsUsbd` does today: no streams on the controller or the endpoint `USBD_STATUS_NOT_SUPPORTED`; a bad handle `USBD_STATUS_INVALID_PIPE_HANDLE`; a bad request, streams already open or none open `USBD_STATUS_INVALID_PARAMETER`; no resources `USBD_STATUS_NO_RESOURCES` (as the bus's header names them); a failed command `USBD_STATUS_INTERNAL_HC_ERROR`, or `USBD_STATUS_DEVICE_GONE` once the device has left.

### 3.4 What a client can compute before an open

The public open is exact. What the bus grants is the smallest of: the capability's count (the controller's Primary Stream Array less its reserved entry, at most 31), the endpoint's own limit (the SuperSpeed Endpoint Companion descriptor's `MaxStreams`, 2 to the power of that field), and what was asked. A client that asks the smallest of the first two and its own need gets an exact grant unless the controller runs out of resources, which fails the open as it would fail a partial one. So the partial grant of the private pair is not needed by a client that computes its count (question Q4).

## 4. The recovery rules

### 4.1 What the bus does, on both paths

One machinery serves group B and the private pair, so the bus behaves the same whichever opened the streams. On an endpoint with streams open (`rdcu_streams.h`, opening comment, as it arrived):

| Request | What the bus does |
|---|---|
| A transfer on a stream's handle | Queued on that stream's ring, its doorbell rung with the Stream ID |
| A transfer on the endpoint's own handle | Refused, `USBD_STATUS_INVALID_PIPE_HANDLE` (an endpoint with streams has no stream 0) |
| `ABORT_PIPE` on a stream's handle | That stream's requests complete as cancelled; the others run on; every handle stays valid |
| `ABORT_PIPE` on the endpoint's own handle | Every stream's requests complete as cancelled; the streams stay open, every handle valid |
| `RESET_PIPE` (`SYNC_RESET_PIPE_AND_CLEAR_STALL`) on either | The whole endpoint: every stream's requests cancelled, the endpoint reset on both sides (`CLEAR_FEATURE(ENDPOINT_HALT)` to the device), the streams left open, every handle valid |
| `CLOSE_STATIC_STREAMS` (or the private close) | Every stream's requests cancelled and the streams closed; the stream handles go invalid; the endpoint an ordinary bulk pipe again; on an endpoint that carried data, `CLEAR_FEATURE(ENDPOINT_HALT)` first, and if the device refuses it the close fails with the streams still open |
| `IOCTL_INTERNAL_USB_RESET_PORT` (and `0x220FB3`) | The device restored with its streams open, every handle valid, what was in flight cancelled |
| `SELECT_CONFIGURATION`, `SELECT_INTERFACE` of its interface, removal | The endpoint's pipe closes and its streams with it; their handles go invalid |
| An open on an endpoint with requests pending on its own handle | Those requests cancelled first |

### 4.2 What a client may rely on

- **A client that has only group B's answers** (the extension refused: Windows' own xHCI stack, or a bus of another): Windows 8's rules only, as Microsoft's how-to page states them (`streams.md`, section 1.3): no I/O on the endpoint's own handle once streams have been opened, even after they are closed; no abort or reset of a single stream; when a transfer on one stream fails, the client cancels the transfers on every stream itself and then sends `URB_FUNCTION_SYNC_RESET_PIPE_AND_CLEAR_STALL` on the endpoint's handle. The bus's rules of 4.1 are a superset of these, so such a client behaves correctly above this bus too.
- **A client the extension answered:** the rules of 4.1 as written, and, on an endpoint acknowledged to the contract, those of 4.3.

### 4.3 An endpoint held to the contract

The controller flag (xHCI98 record 17, section 4.12.10): on some controllers (the list `RdcUsbXhciStreamDequeueAvoid` selects; written by the INFs at 1, the listed controllers, today `8086:1E31` alone; 0 none, 2 all), after a Set TR Dequeue Pointer for one stream the positions of the endpoint's other streams cannot be trusted. On such a controller, for a client that declared it runs the stream recovery itself, the bus acknowledges per endpoint at the open, and on that endpoint:

- a cancel or abort that takes a transfer off a stream holds the endpoint (no doorbell for it) until the client's `RESET_PIPE` on either handle or its `IOCTL_INTERNAL_USB_RESET_PORT`;
- the bus sends no Set TR Dequeue Pointer naming a stream of it (the backstop counts any it withholds).

This is the order Windows 8's own rules already ask of a client (cancel everything, then reset the endpoint), so a client written to 4.2's first item meets the contract's demands; what the acknowledgment adds is that the client knows the endpoint is held and must reset it, rather than expecting a cancelled stream's neighbours to run on. An endpoint not acknowledged keeps the paths it has today on every controller.

## 5. The private extension

The carrier is question Q5's (answered: one internal device control, the V1 interface and `0x49104B` used on every bus), the codes and names question Q1's (answered: the arrived block, one IOCTL). The declarations below are built in `src/include/rdcu_streams.h` as section 5.2 gives them, the code, the signature, the version, the operations, the bus's new flag and the layout held by `tests/host/test_streams_map.c` on x86 and amd64 (section 14); `rdcuxhci.sys` serves it since task 5.1 (section 9, "As built"). Where its declarations live is question Q6's answer, section 5.6.

### 5.1 What it carries

1. That the bus below is this project's, and the extension's version: group B's answers do not say whose bus it is (`streams.md`, section 3.3).
2. The controller flag, readable: whether this controller would acknowledge a declaring client (`architecture.md`: "a way for the client to read what the controller cannot do"). Reading it binds nothing.
3. The client's declaration, per endpoint, before the open: `CLIENT_RECOVERS`, with the meaning it has in xHCI98.
4. The bus's acknowledgment, per endpoint, after the open: `ACK_CONTRACT`, as the open decided it.

It carries no stream open of its own: the streams are opened and closed by group B's URBs.

### 5.2 The request (one internal device control with three operations)

`IOCTL_RDCU_STREAMS_EXT`: `IRP_MJ_INTERNAL_DEVICE_CONTROL` to the device's PDO, `Parameters.Others.Argument1` a pointer to the structure below; `METHOD_NEITHER`, as every internal USB request. Sent at `IRQL <= DISPATCH_LEVEL` and completed before the call returns (never pended): it touches only the endpoint's fields, under the controller lock, and starts no command. Draft layout, in the arrived requests' style:

| Field | Type | In / out |
|---|---|---|
| `Signature` | `ULONG` | in: `RDCU_STREAMS_EXT_SIGNATURE` |
| `Version` | `ULONG` | in: the highest version the client knows (1); out: the version the bus answered in, the lower of the two |
| `Size` | `ULONG` | in: the structure's size as the client knows it |
| `Operation` | `ULONG` | in: `RDCU_STREAMS_OP_QUERY` (1), `_DECLARE` (2), `_READ` (3) |
| `PipeHandle` | `PVOID` | in: the endpoint's own handle (DECLARE, READ); ignored by QUERY |
| `Flags` | `ULONG` | in, bits 15:0: the client's flags (DECLARE); out, bits 31:16: the bus's, written on every answer |
| `Status` | `ULONG` | out: as `RDCU_STREAMS_*` of the arrived header, the same values and meanings |
| `Streams` | `ULONG` | out: QUERY, the device's count (as `STATIC_STREAMS`); READ, the streams open on the endpoint |
| `Reserved` | `ULONG` | in: 0 |

Size 0x24 on x86, 0x28 on x64 (`PipeHandle` at 0x10 on both).

The bus's flags (draft names): `RDCU_STREAMS_F_ACK_CONTRACT` `0x00010000`, as arrived (READ: this endpoint is held to the contract); `RDCU_STREAMS_F_HC_FLAGGED` `0x00020000`, new (QUERY and DECLARE: this controller acknowledges a declaring client). The client's: `RDCU_STREAMS_F_CLIENT_RECOVERS` `0x00000001`, as arrived.

| Operation | When | What the bus does |
|---|---|---|
| QUERY | Any time | Answers `Version`, `Streams` and `HC_FLAGGED`; `Status` success. Sets `OwnClient` |
| DECLARE | On the endpoint's own handle, no streams open on it | Records the client's flags on that endpoint for every later `OPEN_STATIC_STREAMS` on it, until another DECLARE or the endpoint's pipe closes (a select, removal); answers `HC_FLAGGED`. With streams open: `Status` `ALREADY_OPEN`, nothing recorded. A stream's handle or an unknown one: `INVALID_PIPE` |
| READ | On the endpoint's own handle, streams open | Answers `ACK_CONTRACT` as the open decided it, and `Streams`. No streams open: `NOT_OPEN` |

The IRP's status mirrors `Status` as the private pair's does (`hcdCfgStreamsRequest`): success, `STATUS_INVALID_PARAMETER` for a bad request, handle or state, `STATUS_DEVICE_BUSY` for `ALREADY_OPEN`, `STATUS_NO_SUCH_DEVICE` once the device has left.

### 5.3 A client's sequence on one endpoint

1. QUERY once per device; refused, the client has group B only (4.2, first item).
2. DECLARE `CLIENT_RECOVERS` on each of the endpoints it will open (UAS: status, data-in, data-out), if it runs the recovery itself.
3. `OPEN_STATIC_STREAMS` on each, the count computed as in 3.4.
4. READ on each; the client enters the contract only when every endpoint it opened answered `ACK_CONTRACT` (as xHCI98's UAS driver requires all three, `UasStreamsContract`); one that did not is closed and opened again without a declaration, or the client runs as one not held (the client's choice, as in xHCI98).

### 5.4 The flags' halves and an older bus

The rule of the arrived header is kept: the client sends the bus's half as 0, and a bus that knows the field writes its half on every answer, so a bus that does not know a bit never looks as if it set it. A bus without the extension (the arrival before task 5.1, xHCI98's own) completes the IOCTL with `STATUS_NOT_SUPPORTED` from the default branch of its internal device control, and Windows' own stacks with `STATUS_NOT_SUPPORTED` or `STATUS_INVALID_DEVICE_REQUEST` (as the arrived header states for the private pair); the client then has group B only.

### 5.5 Why not inside the public URB

Two ways to carry the declaration in the open itself were set aside. A private `StreamInfoVersion` or a longer `Hdr.Length` would be refused by UCX or its effect not read, and would make the same client send a different URB on each stack. The header's reserved members (`UsbdDeviceHandle`, `UsbdFlags`) are the stack's, and UCX's use of them is not read. The declaration before the open, and the reading after it, leave the public URB exactly as Windows 8 defines it.

### 5.6 Where the declarations live (question Q6, answered as a split)

The maintainers decided a split (maintainers: "Split as [an independent review] says (Recommended)"; `roadmap.md`, question 123). What this section 5 describes divides as follows.

**In rdc-usb-core, a new OS-neutral header, `rdcustream.h`** (built there by its record 0027, `src/include/rdcustream.h`; section 14). The stream meanings, in core types and names:

- the counts and limits (the count a controller and endpoint allow; 31 streams marked there as the current implementation limit, not as a contract);
- the client's recovery declaration (the meaning of section 5.1, item 3);
- the controller restriction flag (the meaning of item 2: whether this controller would acknowledge a declaring client);
- the per-endpoint acknowledgment (item 4);
- the cancel, reset and handle-lifetime guarantees of section 4.

It carries no IOCTL number, no signature, no Windows version, no URB, no IRP and no pipe handle.

**In this repository, `src/include/rdcu_streams.h`, beside `rdcu_xfer.h`.** The Windows side: the request codes, `IOCTL_RDCU_STREAMS_EXT`, `RDCU_STREAMS_EXT`, `RDCU_STREAMS_EXT_SIGNATURE`, the version, the operations, the layout, the `RDCU_STREAMS_*` status values, and the Windows-facing flags, `RDCU_STREAMS_F_HC_FLAGGED` among them; and xHCI98's arrived private open and close, for as long as question Q2's answer (question 119) keeps them. The values and meanings of everything that arrived stay as they arrived.

**The UAS class core** does not include either header for this. It uses its own neutral lower-edge operations (rdc-usb-class-drivers, design record 0006, section 6; question 38 there), declared in the contract's lower-edge header. An adapter translates them: to the core's API where the core is linked in, and to the Windows requests of sections 3 and 5 where a client runs above this bus or above Windows' own stack.

Risks:

1. **Semantic drift between the two sides.** A meaning in `rdcustream.h` and the Windows flag that carries it can come apart. The adapters' mappings are written out, one row for each flag and status (a flag of the Windows header to the core's meaning and back), and a host test checks each row in both directions.
2. **Frozen Windows values.** The arrived values (`0xF98` to `0xF9C`, the signatures, the flag bits, the status values) are frozen by question 23 and must not move with the move of the header. A check in the build compares the header's values with a recorded list.
3. **Two things kept distinct.** "Controller flagged" (the controller would acknowledge a declaring client: `RDCU_STREAMS_F_HC_FLAGGED`) is not "endpoint acknowledged" (`ACK_CONTRACT`: this endpoint is held to the contract as its open decided). Each has its own name in both headers and in the adapters, and neither is derived from the other: a flagged controller acknowledges only an endpoint whose client declared.

How each risk is met as built (section 14): the mapping is one row per flag and per status in `rdcu_streams.h` (`RDCU_STREAMS_MAP_DECL`, `_ANSWER`, `_STATUS`), declared only where `rdcustream.h` was included first, and `test_streams_map.c` checks every row both ways (risk 1); the same suite holds every frozen value and both structures' layouts on x86 and amd64, in the host suite rather than as a separate build check (risk 2); the core's answer bits have values of their own (`RDCU_STREAM_HC_RESTRICTED` `0x1`, `RDCU_STREAM_EP_ACKNOWLEDGED` `0x2`, against `0x00020000` and `0x00010000` here; rdc-usb-core's record 0027, its question 2), so a word passed through unmapped is caught by the test, and the two meanings have a row each (risk 3). The core's header also carries a reason for each status (`RDCU_STREAM_R_NONE` to `_FAILED`; its record 0027, question 1), which gives the status rows of risk 1 a core meaning to map to.

## 6. How a class driver finds and uses it, on each Windows

The client is written at WDM 1.0 and links no `usbdex.lib` (the x64 library of the Windows 11 kit and the x86 library of the 10.0.22621.0 kit each import six calls neither edition of Windows 98 registers: `streams.md`, sections 1.5 and 3.1); it builds the query interface IRP, the capability IRP and the URBs itself, from its own declarations of the layouts of section 3.1. On every system it does the same steps: `IRP_MN_QUERY_INTERFACE` for `GUID_USBD_INTERFACE_V1` at `0x602`; `0x49104B` for `STATIC_STREAMS`; the extension's QUERY; then section 5.3. URBs for the stream requests from the V1 interface's allocator where the query was answered, as Microsoft's rules for a `0x602` client ask (`streams.md`, section 3.3, last paragraph).

| Windows | Device on | V1 query / `STATIC_STREAMS` | Extension | What the client has |
|---|---|---|---|---|
| 98 SE, ME | This bus | Answered / the count at SuperSpeed | Answered | Group B with the extension: streams, 4.1's rules, the contract on a flagged controller |
| 98 SE, ME | Windows' own USB 1.1 or 2.0 stack, or NUSB | Not answered (xHCI98's scan) | Refused | No streams: High Speed UAS runs without them (UASP 5.3.1); no SuperSpeed there |
| 2000, XP (x86 and x64), Vista, 7 | This bus | Answered | Answered | As on 98 SE |
| 2000 to 7 | Windows' own USB 2.0 stack; on 7 another vendor's xHCI driver | Not answered by Windows' own (xHCI98's scan); another vendor's xHCI driver not read | Refused | No streams; High Speed UAS without them; SuperSpeed UAS does not start (task 5.4's case) |
| 7, with Windows' own UAS driver carried back | This bus | Answered to that driver | Not sent by it | Task 5.7: group B alone, 4.2's first item |
| 8, 8.1, 10 | This bus | Answered | Answered (to this project's client) | As on 98 SE; Windows' own UAS driver uses group B alone (task 5.7) |
| 8, 8.1, 10 | Windows' own xHCI stack (UCX) | Answered by UCX | Refused | Group B alone: streams under Windows 8's rules, no contract, no controller flag |
| 8, 8.1, 10 | Windows' own USB 2.0 stack | Not answered | Refused | No streams; High Speed UAS without them |

Which UAS driver is installed for a device on 8 and later (xHCI98 leaves its own out there) is Phase 11's; the client is written so that it runs on each row all the same. Windows 98 first edition (Phase 20) is as 98 SE once its bus driver loads; the Windows 95 and NT 3.1 to 4.0 drivers build the class cores in and do not use this interface (records 0003 and 0006; UAS is off on NT, record 0006).

## 7. Versioning

- **Group B** is Microsoft's: the contract `0x602`, the V1 Size exact per pointer width, `StreamInfoVersion` `0x100`. The bus answers only those, as UCX, and completes any other V1 size or version as it came.
- **The extension** carries `Signature`, `Version` and `Size`. The bus answers in the lower of the client's version and its own and fills only the fields of that version; a later version only appends fields and flag bits, never changes one. A `Size` smaller than version 1's, or a wrong signature, is refused `INVALID_REQUEST` with `STATUS_INVALID_PARAMETER`, `Status` written only when `Size` covers it (as `hcdStreamsIoctl` today). An unknown operation is `INVALID_REQUEST`.
- **The private pair** (if kept, Q2) stays at version 1, frozen.
- **The header** (Q6, section 5.6): the extension's version is declared in this repository's `rdcu_streams.h`, beside the codes and the layout; the client takes it from the same file the bus builds with. `rdcustream.h` carries no version of a Windows request.

## 8. What the core must provide

rdc-usb-core's Phase 4 brings xHCI98's core behind its adapter; for this interface it must keep, in its own terms:

- streams on a SuperSpeed bulk endpoint: the plan of a count from the controller's Primary Stream Array size, the endpoint's companion descriptor and the bound of 31; the Stream Context Array and one ring per stream; a transfer queued on a stream with the doorbell's Stream ID;
- the cancel of one stream's transfers, of all of an endpoint's, and the endpoint's reset with its streams left open, as 4.1 needs;
- the controller flag: the decision from `RdcUsbXhciStreamDequeueAvoid` and the controller's id (today `XhciQuirkOn(..., XHCI_QK_DEQ_AVOID)` read into `StreamSetDeqUntrusted`), and the acknowledgment decision (`XhciStreamAckFlags`);
- on a contract endpoint, the hold after a cancel until the client's reset, and no stream Set TR Dequeue Pointer (the backstop and its counter);
- the count the capability reports (`XhciUsbdxMaxStreams`'s input, the array size), and the pure checks of `rdcu_usbdx.c` where they move.

The meanings of these, as the core states them to every host, are declared in rdc-usb-core's `rdcustream.h` (section 5.6): the limits (31 as the current implementation limit), the client recovery declaration, the controller restriction flag, the per-endpoint acknowledgment, and the cancel, reset and handle-lifetime guarantees. The core's code keeps to that header and to the contract's lower-edge operations; it knows no Windows request.

What changes for the core: its `xhci_stream.c` (now `src/xhci/xhci_stream.c`) includes `rdcu_streams.h` today for three flag constants; with the split (Q6) it includes `rdcustream.h` instead and takes its constants from there, and the bus maps between those and the Windows flags of this repository's `rdcu_streams.h`, as section 5.6 sets out. That switch waits for the executor's move (rdc-usb-core's `src/include/README.md`); until then the builds here stage this repository's `rdcu_streams.h` in place of the core's copy, every code, value and layout of which this repository's keeps, the extension added (section 14). What the core's contract must add for streams before `rdcuxhci.sys` reaches the controller only through it is section 14.3.

## 9. What changes in `src/wdm` (task 5.1)

1. The extension's request in the internal device control's switch, served at dispatch under the controller lock (section 5.2); a per-endpoint field for the declared flags, cleared where the pipe closes.
2. `hcdCfgStaticStreams` passes the endpoint's declared flags in place of 0, so an open of group B is acknowledged as the private open is today.
3. The Windows header of the extension, `src/include/rdcu_streams.h` (Q6), with its codes (Q1, answered) and the adapter mappings of section 5.6; the core's `rdcustream.h` is a change in rdc-usb-core. Both built (section 14.1).
4. The private pair as Q2 decides.
5. The `StreamInfoSize` check as Q3 decides.
6. The notes and counters: the extension's operations noted as the stream opens are (`usbdx.open`, `usbdx.contract`).

**As built (task 5.1; items 1, 2 and 6, by question Q7's option (a)).** Items 3 to 5 are as they were (item 3 built before, section 14.1; items 4 and 5 unchanged, as Q2 and Q3 decide).

- **Item 1.** `IOCTL_RDCU_STREAMS_EXT` is a case of the device PDO's internal device control in `src/wdm/rdcu_hcd_urb.c`, served by `hcdStreamsExtIoctl` at dispatch and completed before it returns, never pended. Its decisions are a pure unit, `src/wdm/rdcu_sext.c` and `.h`: the header's check (a `Size` below version 1's, a wrong `Signature`, `Version` 0 or an unknown `Operation` is `INVALID_REQUEST`; a `Size` that does not reach `Status` is refused with nothing written), the version (the lower of the client's and 1), each operation's answer as section 5.2's table gives it, the bus's half of `Flags` (`HC_FLAGGED` on QUERY and DECLARE, `ACK_CONTRACT` on a READ served), and the IRP status each answer mirrors. What an answer needs is read in one hold of the controller lock: whether the handle is an open endpoint pipe of this PDO's (the core's `hcdCfgEndpointPipe`, so a stream's handle and the default pipe are not), its streams (`Streams`, `Live`, `Count`) and `StreamContract`, the device's `Gone`, and the controller's `StreamSetDeqUntrusted` for `HC_FLAGGED`. QUERY's `Streams` is the count `0x49104B` answers for `STATIC_STREAMS`, by the same function (`XhciUsbdxCapability`). Every request that reaches the device sets `OwnClient`.
- **The declared flags.** A DECLARE served keeps, on the PDO, by the endpoint's DCI, the endpoint pipe, the device record, the pipe's interface and the client's half of `Flags` (`StreamDeclPipe`, `StreamDeclDev`, `StreamDeclIface`, `StreamDeclFlags` in `rdcu_hcd.h`), under the controller lock. They are kept on the PDO, not on the pipe record, which is rdc-usb-core's (`xhci_rec.h`). "Cleared where the pipe closes" is met after each select the PDO serves (`HcdStreamsDeclDrop`, called by the thread in `HcdCfgSlowRun`, its rule `RdcuSextDropMode` and `RdcuSextEntryKept` in the pure unit). A `SELECT_CONFIGURATION` that answered success replaced every pipe, so every entry of the PDO is dropped; a `SELECT_INTERFACE` that answered success, the entries of that interface. A select of either kind that was refused may have closed pipes before it failed, or none: it drops only the entries whose pipe is no longer the one open at its DCI on that device record, and keeps the others, whose pipe the client still holds by the same handle (a pipe's handle is its address). At the PDO's `IRP_MN_REMOVE_DEVICE`, every entry is cleared with the notes (`hcdPdoNotesReset`). Besides, an entry is used only while it names the very pipe that is open at its DCI on the PDO's device record, so no entry is read against a pipe the select gave in its place.
- **Item 2.** `hcdCfgStaticStreams` (`src/wdm/rdcu_hcd_cfg.c`) passes `HcdStreamsDeclTake`'s answer, the endpoint's kept flags or 0, where it passed 0. The arrived machinery then decides the acknowledgment as it does for the private open (`XhciStreamAckFlags` in the core's `hcdCfgStreamsOpen`), and READ answers it from `StreamContract`. A declaration is not used up by an open: it holds for every later open of the endpoint until another DECLARE or a select.
- **Item 6.** Each DECLARE and READ whose header passed and whose device was referenced is noted `usbdx.ext` (operation << 24 | status << 16 | endpoint address << 8 | the bus's flags >> 16, each field saturated at 8 bits), within the PDO's stream notes (`NoteStreams`, the first `XHCI_USBDX_NOTE_STREAMS_MAX`); a QUERY is not noted. Every request of a PDO with a controller is counted: those served by operation, those refused together, on the controller (`StreamsExtServed`, `StreamsExtRefused`) and written with the counters as `streams.ext.query`, `.declare`, `.read` and `.refused`. The open an acknowledgment comes from is noted as before (`usbdx.open`, `usbdx.contract`).
- **Tests.** `tests/host/test_sext.c`, on x86 and amd64 in `tests/run-host-tests.ps1`, holds the pure unit (`docs/testing/streams-extension.md`). The dispatch, the lock and the select's drop are not host-tested; with section 10's test client they are guest readings, none read yet.

## 10. Tests

- **Host tests** (the pure halves, no guest): the extension's checks (signature, version, size, operation, state) as functions of `rdcu_usbdx.c`'s kind; the acknowledgment through group B (declared and flagged, declared and not, not declared); the version rule; the mapping of answers to URB and IRP status. Each run and recorded with the others of `src/wdm`'s host suite.
- **A test client in `tests/guests`**, in the style of `tests/guests/urb32`: QUERY, DECLARE, open, READ, the cancel and reset sequence of 4.3, a close and reopen, on a SuperSpeed UAS device. Read on 98 SE, XP and 7 with this bus, in QEMU (its xHCI with a UAS device; a reading on an emulator, called that), with fault 33 of the test build counting the controller as flagged so that the contract path is read without the listed hardware.
- **Windows' own UAS driver** above this bus on 8.1 or 10 (task 5.7): its drive appears as a disk, its opens are exact, and the extension is never sent.
- **This project's UAS driver above Windows' own xHCI stack** on 10: the extension refused, streams opened under Windows 8's rules, I/O and a forced recovery read.
- **The contract on the listed hardware**, an Intel 7 Series xHCI (`8086:1E31`), where one is available; until then the contract is described as read on an emulator only.
- Nothing is described as tested that was not; each reading single until repeated.

## 11. Order of work

1. This record agreed, with the questions of section 13 answered. Depends on nothing else. Done: agreed under the maintainers' blanket decision (status line).
2. The headers in their places (Q1, Q6): `rdcustream.h` in rdc-usb-core (a change there, by its own record or task) and `rdcu_streams.h` here with the extension's declarations, the adapter mappings and the frozen-value check of section 5.6; checked by both builds. Done: rdc-usb-core's record 0027 and this repository's `src/include/rdcu_streams.h` with `tests/host/test_streams_map.c` (section 14).
3. The extension in `src/wdm` and the open's declared flags (section 9, items 1 and 2), with the host tests; checked by the host suite.
4. The test client and its readings in QEMU (section 10).
5. rdc-usb-class-drivers' task 4.4: the UAS driver's `uas_streams.c` moved to group B with the extension (the one file of xHCI98's UAS driver that meets the bus's streams); read above this bus and above Windows' own xHCI stack.
6. The private pair as Q2 decides, once step 5 has read.
7. Task 5.7's readings with Windows' own UAS driver.

## 12. Not read

- A Windows 8 or 10 kit; the declarations rest on the 8.1 and Windows 11 kits' `NTDDI_WIN8` guards. The "no 8.x kit" gap is closed for 8.1 (`streams.md`, section 1.6).
- The V1 interface's layout and `0x49104B` on a running Windows 8 system: still xHCI98's static reading. Read under task 5.7, with a client of this project's own above UCX.
- Whether UCX accepts a stream URB from the client's own pool, and what it does with a wrong `StreamInfoSize` (Q3); `USBD_STATUS_INFO_LENGTH_MISMATCH`'s value.
- What the `0x603` interface (Size 0x70) carries, which the 10.0.22621.0 kit's x86 `usbdex.lib` asks before `0x602` (`streams.md`, section 1.5); this bus completes it as it came (section 3.3), so such a client takes `0x602`.
- Whether another vendor's xHCI driver for Windows 7 answers the V1 query.
- "Best Practices: Using URBs", the page of the `0x602` contract's rules.

## 13. Questions for the maintainers

Each with its options and the recommendation this record made, marked as such. Q1 to Q6 are answered by the maintainers, each answer below it; Q7, added with section 14, is decided under the maintainers' standing instruction.

- **Q1. The extension's codes and macro names** (roadmap question 118; question 23 left them to this record).
  - (a) In the arrived block: device type `0x22` (`FILE_DEVICE_UNKNOWN`, which `FILE_DEVICE_USB` is), the next function code `0xF9D`, `METHOD_NEITHER`, `FILE_ANY_ACCESS` (the code `0x00223E77`); `IOCTL_RDCU_STREAMS_EXT`, `RDCU_STREAMS_EXT` for the structure, `RDCU_STREAMS_EXT_SIGNATURE` `0x58434452` (the bytes `RDCX`), `RDCU_STREAMS_OP_QUERY`, `_DECLARE`, `_READ`, `RDCU_STREAMS_F_HC_FLAGGED`; declared in the streams header. The arrived codes `0xF98` to `0xF9C` and their values unchanged, the signatures that read `X98S`, `X98P`, `X98T`, `X98F` and `X98R` in memory among them, as question 23 decided ("the codes and values unchanged"); the new signature is the only one that does not.
  - (b) As (a), with one code per operation: `IOCTL_RDCU_STREAMS_QUERY` `0xF9D`, `_DECLARE` `0xF9E`, `_READ` `0xF9F`, and no `Operation` field.
  - (c) A device type of this project's own from the range Microsoft leaves to others (`0x8000` and up), with function codes from `0x800`, for the extension and the arrived codes alike; a change to codes question 23 kept.
  - Recommended: (a). One request is one entry in the switch and one check routine; the block `0xF98` to `0xF9F` holds no code of the USB headers read (WDK 7.1 `usbiodef.h`'s functions end at 276) and keeps the private requests together.
  - Answered: (a) (maintainers: "Arrived block, one IOCTL (Recommended)"; `roadmap.md`, question 118), put to them as: "Request interface (record 0011, Q1): the new private extension (recovery handshake + controller flag) needs a request code and names. Which?"
- **Q2. xHCI98's private open and close beside the extension** (roadmap question 119).
  - (a) Kept as a request until rdc-usb-class-drivers' UAS driver reads on group B with the extension (step 5 of section 11), then removed from the interface; its machinery stays as the one under group B.
  - (b) Kept for good beside the extension, for a client that wants a partial grant or no V1 interface.
  - (c) Removed with task 5.1, the UAS driver adapted before it runs on this bus.
  - Recommended: (a). xHCI98's UAS driver, adopted as the base there, sends the pair as it arrives; keeping it until the adapted driver reads lets the two repositories move in either order, and removing it afterwards leaves one interface and one set of rules to test, which is what the decided shape asks.
  - Answered: (a) (maintainers: "Keep until UAS moved (Recommended)"; `roadmap.md`, question 119), put to them as: "Request interface (Q2): xHCI98's own private stream open/close requests: keep them beside the new Windows 8 shape + extension? (Task 5.1 = the bus driver building stream support on bulk endpoints per this record; task 5.7 = Windows' own UAS driver shown working above it.)"
- **Q3. A wrong `StreamInfoSize`** (roadmap question 120).
  - (a) Refused `USBD_STATUS_INVALID_PARAMETER`, as arrived: Microsoft's page says the request fails (with a status whose value no header gives).
  - (b) Accepted, the array written at `sizeof(USBD_STREAM_INFORMATION)` per entry, as xHCI98's reading says UCX does (it tests no `StreamInfoSize`).
  - (c) (a) until task 5.7's reading on Windows 8 or later shows what UCX does, then as it does.
  - Recommended: (c). `AGENTS.md` asks for evidence that the system's own stack refuses an input before the bus refuses it; the documentation is evidence of a refusal and the static reading of none, and no known client sends a wrong size, so the arrived check stands until a reading on a running system decides it.
  - Answered: (c) (maintainers: "Refuse until read (Recommended)"; `roadmap.md`, question 120), put to them as: "Request interface (Q3): a client sends a Windows 8 stream open with the wrong StreamInfoSize. Microsoft's page says refuse; xHCI98's reading suggests Windows' own xHCI stack accepts it."
- **Q4. A grant smaller than asked** (roadmap question 121).
  - (a) None: group B's open is exact; the client computes its count (section 3.4).
  - (b) The extension's DECLARE takes a flag that allows a smaller grant, and READ answers the count granted, the stream array filled to that count.
  - Recommended: (a). Every input of the grant is readable to the client, Windows' own UAS driver cannot take a partial grant either, and (b) would make the public URB mean something else above this bus.
  - Answered: (a) (maintainers: "No partial grant (Recommended)"; `roadmap.md`, question 121), put to them as: "Request interface (Q4): a client asks for more streams than the controller has. Grant fewer (partial grant)?"
- **Q5. The extension's carrier, and how this project's client learns the count above this bus** (roadmap question 122).
  - (a) One internal device control with QUERY, DECLARE and READ (section 5.2); the client uses the V1 interface and `0x49104B` on every bus, the extension beside them.
  - (b) As (a), but above this bus the client takes the count from QUERY and does not use the V1 interface or `0x49104B`, which it uses only where QUERY is refused.
  - (c) A private `IRP_MN_QUERY_INTERFACE` interface of this project's own, with direct-call routines for the three operations, in place of the device control.
  - Recommended: (a). One path in the client, the same one Windows' own UAS driver drives through the bus's V1 code, so both clients test it; (b) narrows the client's use of undocumented parts to Windows' own stack at the cost of a second path; (c) adds an interface's reference counting and a GUID for three calls that need no speed.
  - Answered: (a) (maintainers: "One IOCTL; V1 + 0x49104B (Recommended)"; `roadmap.md`, question 122), put to them as: "Request interface (Q5): how does this project's own UAS client learn the stream count and reach the extension?"
- **Q6. Where the streams header lives** (roadmap question 123; record 0001 section 4.3 left it to this record).
  - (a) In this repository's `src/include`, beside `rdcu_xfer.h`, as the interface's one declaration, with the extension in it; rdc-usb-core keeps constants of its own for the flags, the bus mapping them.
  - (b) In rdc-usb-core's `src/include`, as it stands in the candidate folder, the extension added there.
  - Recommended: (a). `architecture.md` says the interface is "specified here, used there"; rdc-usb-class-drivers then takes it from this repository with `rdcu_xfer.h`, and the core no longer straddles a Windows interface.
  - Answered: a split, neither (a) nor (b) as written (maintainers: "Split as [an independent review] says (Recommended)"; `roadmap.md`, question 123), put to them as: "Request interface (Q6): where does the streams header live? You leaned to rdc-usb-core so everybody can use it; [an independent review] recommends a split: the stream meanings (counts, recovery declaration and acknowledgment, cancel and reset guarantees) in a new rdc-usb-core rdcustream.h for every host; the Windows request codes, structures and signature in rdc-usb-windows' rdcu_streams.h; the UAS class core with its own neutral operations and adapters." The words in brackets stand in for a name in the label and question as given.
- **Q7. Task 5.1 while rdc-usb-core's contract has no stream entry** (roadmap question 1432; section 14).
  - (a) Task 5.1 builds the extension and the open's declared flags on `rdcuxhci.sys`'s own path as section 9 says, the arrived core serving the streams through the bus driver's host names as it does today; the bus converts between the core's meanings and the Windows values through `rdcu_streams.h`'s rows; the stream entries the contract lacks are proposed to rdc-usb-core (section 14.3) for its xHCI record, and the extension moves onto them with `rdcuxhci.sys`'s move to the contract (task 2.3).
  - (b) Task 5.1 waits until the contract has its stream entries and `rdcuxhci.sys` reaches the controller through it.
  - (c) The stream entries are added to the contract first, by a change in rdc-usb-core made for this, and task 5.1 is built on them, the bus driver's own path left as it is.
  - Recommended: (a). Streams and UAS are parity work and in the first release; the arrived machinery serves streams now, and the extension changes only the bus driver's dispatch and one argument of the open (section 9, items 1 and 2), so nothing built for it is lost at the move: the Windows half (the request, its checks, the mapping) is the same over either path. (b) holds parity work on a move whose stream part is not designed; (c) designs the contract's stream entries before the one host that would use them has read the shape.
  - Decided, not by the maintainers' own choice but under their standing instruction (maintainers: "If agent raises a question or you need to make a decision, you may take the recommended option and consult [an independent review] with it."): the recommended option, (a), taken. The words in brackets stand in for a name in the instruction as given.

## 14. Against rdc-usb-core's contract and the headers as built

Read for the 14.2 close-out, after this record's questions Q1 to Q6 were answered. Sections 1 to 13 stand; this section says what has been built of them since and where rdc-usb-core's contract stands for streams.

### 14.1 What is built

- **rdc-usb-core's `src/include/rdcustream.h`** (its record 0027, built): the first Stream ID and `RDCU_STREAM_LIMIT` (31, the cores' implementation limit, not a contract), the client's declaration (`RDCU_STREAM_DECL`, `RDCU_STREAM_CLIENT_RECOVERS`), the core's answer (`RDCU_STREAM_ANSWER`: `RDCU_STREAM_HC_RESTRICTED`, `RDCU_STREAM_EP_ACKNOWLEDGED`), the reasons a stream operation is refused (`RDCU_STREAM_R_*`), and the guarantees G1 to G10 in its opening comment. It is held by the contract's compile-only checks; no core includes it yet (rdc-usb-core's `src/include/README.md`).
- **This repository's `src/include/rdcu_streams.h`**: the extension of section 5.2 as declared there (question Q1's code `0x00223E77`, `RDCU_STREAMS_EXT` of 0x24 and 0x28 bytes, the signature `RDCX`, version 1, the three operations, `RDCU_STREAMS_F_HC_FLAGGED`), the arrived private pair unchanged (question Q2), the statuses and flags, and the mapping rows of section 5.6; `tests/host/test_streams_map.c`, in `tests/run-host-tests.ps1` with an amd64 leg, holds the frozen values, both layouts and every row both ways. The builds stage this header in place of rdc-usb-core's `src/xhci/rdcu_streams.h` (`scripts/common.psm1`, `Get-SupersededCoreFiles`), so `src/wdm` and the core's `xhci_stream.c` compile against it.
- **Section 4's rules are the core's guarantees.** Section 4.1's rows are G1 (a transfer on a stream), G2 (on the endpoint's own handle), G3 (`ABORT_PIPE` on a stream), G4 (on the endpoint), G5 (`RESET_PIPE`), G6 (a close), G7 (`IOCTL_INTERNAL_USB_RESET_PORT`), G8 (a select or removal) and G9's cancel of what is pending on the endpoint itself (an open with requests pending), G9's refusal on a controller or endpoint without streams being section 3.3's; section 4.3's hold is G10. The words differ (an endpoint and its streams in place of pipe handles); the rules do not.
- **Built since**: the extension's service in `src/wdm` and the open's declared flags, with the notes and counters (section 9, items 1, 2 and 6, "As built"; task 5.1). Not read in a guest.

### 14.2 What the contract says of streams, at 0.15

- A transfer carries `StreamId` (`RDCU_XFER`, 0 for none), passed through unchanged (`rdcuhost.h` line 397 and the transfer description's comment).
- `RdcuPipeReset` on an endpoint with streams is G5 (section 4.1's `RESET_PIPE` row).
- `RdcuDevReset` is not G7: either kind closes every pipe but the default pipe and the streams open on them, every stream's identity invalid; the header says G7 is a reset "which a host of the xHCI core makes for its own client outside the device layer and no entry of the device layer gives", and that a core whose pipes take streams states how its `RdcuDevReset` meets G7 before it fills `DevReset`. So section 4.1's `IOCTL_INTERNAL_USB_RESET_PORT` row has no entry of the contract yet.
- The cancels are per pipe (`RdcuXferCancelRequest`, `RdcuXferCancel`): every transfer of the pipe, which on a stream endpoint is G4. No entry cancels one stream's transfers alone (G3).
- No entry opens or closes streams: rdc-usb-core's record 0056 leaves `UsbOpenStreams` to "the xHCI core's record" (section 6.3, proposal P8), and its cores on the contract answer a transfer whose `StreamId` is not 0 `RDCU_E_NOT_SUPPLIED` (question 1159). Its xHCI adapter (record 0061, section 5) answers the streams' grant as a feature off (`HcdStreamsGrantOk` refusing) on a host of the contract.

So streams reach a client today only through `rdcuxhci.sys`'s own path, the arrived xHCI core built with the bus driver's host names at the commit `src/wdm/core.commit` names, not through the contract (task 2.3 is open). Question Q7 decides how task 5.1 goes on meanwhile.

### 14.3 What the contract needs for this record: proposals to rdc-usb-core

Not decided here; each for rdc-usb-core's xHCI record that proposal P8 names, in `rdcustream.h`'s names, so that `rdcuxhci.sys` can serve this record over the contract:

- **S1. Open and close.** An entry that opens streams on an open bulk pipe: in, the count asked and an `RDCU_STREAM_DECL`; out, an exact grant or a refusal with its `RDCU_STREAM_REASON` (question Q4: no partial grant here, which `rdcustream.h` leaves to the host's request), the endpoint's `RDCU_STREAM_ANSWER`, and each stream's identity in the form `RDCU_XFER`'s `StreamId` takes; and an entry that closes them (G6). Work context, as `RdcuPipeOpen`.
- **S2. The query.** The count the device's endpoint would be given and the controller's restriction (`RDCU_STREAM_HC_RESTRICTED`), readable with no stream open, for the extension's QUERY and the capability `0x49104B`.
- **S3. The device reset that keeps streams** (G7), or `RdcuDevReset`'s statement of how it meets G7, which the header already asks of a core whose pipes take streams.
- **S4. One stream's cancel** (G3), beside the pipe's cancel (G4), with G10's hold on an acknowledged endpoint.

The host's half stays here: the DECLARE recorded per pipe until the pipe closes (section 9, item 1), the Windows statuses and flags converted by the rows of section 5.6, and the URB and IRP status of section 3.3.

### 14.4 Task 14.2

The streams part of the gap analysis (`gap-analysis/streams.md`) gave what this record needed (Phase 14's exit, its third clause). What it left (its section 5: no Windows 8 or 10 kit; what only a running Windows 8 shows) is carried by section 12 here and read under task 5.7. Whether task 14.2 is ticked on that is roadmap question 1431.
