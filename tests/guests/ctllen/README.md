# tests/guests/ctllen

Test scaffolding, not part of anything this repository ships: a test-only kernel driver that sends vendor control transfers of a table of lengths down a USB device's stack and reports what the stack and the device made of each, and the script that runs the guests. What was read with it is in [`docs/testing/control-transfer-lengths.md`](../../../docs/testing/control-transfer-lengths.md). Every run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done").

## The emulator

It needs a QEMU altered locally; nothing of it is in this repository. An unaltered QEMU stalls every control request whose `wLength` is above 4,096 (`include/hw/usb/usb.h`, `data_buf`; `hw/usb/core.c`). The changes, by behaviour:

- `data_buf` is 65,536 bytes.
- A device `usb-ctllen` (`USB\VID_46F4&PID_C71E`, control packets of 64 bytes, one configuration, one interface of class FFh with no endpoint), with the properties `high` (true: full and high speed; false: full speed only) and `mask`. It answers: vendor IN `C0 C1`, `wLength` bytes of a pattern, byte *i* being `(i * 7 + (i >> 8) * 13 + wValue)` modulo 256; vendor OUT `40 C2`, the same pattern checked; vendor IN `C0 C3`, the last OUT as checked (its number, length, count of wrong bytes and the first of them, four 32-bit words); vendor IN `C0 C4`, `mask`, a bit for each length the driver is to run.
- `hw/usb/core.c` writes a line for each vendor SETUP, each STATUS stage reached, each stall in the data stage and each SETUP that comes before the last request's end, with the bytes moved.
- `hw/usb/hcd-ohci.c`, `ED_LINK_LIMIT` 4,096 instead of 32: an OUT data TD is served a packet at a time and each packet is counted against that limit within one frame, so that an unaltered QEMU stops the controller ("Too many endpoint descriptors in loop") at an OUT of more than about 30 packets.

The hub of `plug --hub` is the high-speed hub model of `docs/testing/ehci-split-hs-hub.md`, in the same build.

## Files

| File | What it does |
|---|---|
| `driver/ctllen.c` | The test driver `ctllen.sys`, one x86 WDM image for Windows 98 SE to XP (and for the cancel program 2000 to 7), importing nothing of `usbd.sys`. On QEMU's `usb-ccid` it runs the cancel program instead (below). At its start it selects the configuration, reads `mask` and, in a thread of its own, sends for each length an IN and an OUT, first as `URB_FUNCTION_VENDOR_DEVICE`, then as `URB_FUNCTION_CONTROL_TRANSFER` with the default-pipe flag (0x08) and no pipe handle. Each waits 20 s, is then cancelled, and is called stuck when the cancel does not end it in 20 s more: then the run ends and what the request holds is left to it. The image stays loaded until the system restarts, so a changed `ctllen.sys` needs one |
| `driver/ctllen.inf` | Its INF: `usb-ctllen` and QEMU's `usb-ccid` (`USB\VID_08E6&PID_4433`) |
| `build-ctllen.cmd` | Builds it with MSVC 6.0 and the Windows 2000 DDK's headers, `ntoskrnl.lib` and `hal.lib` |
| `ctl.py` | `new`: an overlay of an installed image (only read) and the medium. `start`: QEMU, with any of UHCI, OHCI, EHCI and xHCI. `plug` and `unplug`: the device on one controller, `--full` at full speed, `--hub` behind a high-speed hub, `--mask` the lengths. `wait`, `shot`, `keys`, `type`, `run`, `hmp`, `quit` |

## What it writes

To port 0xE9 (QEMU's `isa-debugcon`), a line a transfer: its number, which is also the pattern's seed and so differs for each; the URB's function, direction and length; `irp` and `usbd`, the IRP's and the URB's status; `count`, the URB's `TransferBufferLength` afterwards. For an IN, what the buffer holds: `good`, bytes of the pattern asked for; where not all, `first` the first other byte's offset and, of the others, `ee` those still as filled before (EEh), `zero`, and `other`, with how many of them carry the pattern of one other seed (`ofseed`), an earlier transfer's number; `PASTEND` where bytes past the length changed. An untouched buffer shows a `good` of one byte in 256: EEh where the pattern has it. For an OUT, the device's own answer afterwards (`dev.seq`, `dev.len`, `dev.bad`). After each, a 64-byte IN must succeed, else `PROBEBAD`, once more, then the port is reset.

## The cancel program

On QEMU's own `usb-ccid` (`USB\VID_08E6&PID_4433`, in every QEMU: no altered build needed), whose bulk IN and interrupt IN answer NAK while the reader has nothing to say (`hw/usb/dev-smartcard-reader.c`, `ccid_handle_data`), the driver reads the device descriptor's ids at its start and runs this instead of the length table: it selects configuration 1 with its interface's three pipes and, on the bulk IN, leaves a 64-byte `URB_FUNCTION_BULK_OR_INTERRUPT_TRANSFER` pending for 2 s and then ends it, in turn by `IoCancelIrp` (`cancel-bulk`), by `URB_FUNCTION_ABORT_PIPE` (`abort-bulk`), `URB_FUNCTION_RESET_PIPE` and `IoCancelIrp` again (`cancel-bulk-after-reset`), then the same `IoCancelIrp` on the interrupt IN (`cancel-int`; an IN the device answers within the 2 s is said, `early-irp`/`early-usbd`, and sent again, up to three times); last, `READY-FOR-UNPLUG` and an IN on the bulk pipe left until the device is unplugged (`unplug-bulk`, at most 240 s; then cancelled). A line a case to port 0xE9: `CT CANCEL <case> pipe=<endpoint>`, how it was ended and the time to its end in ms (`ended-ms`, `ended-after` from the IN's start for the unplug; `abort-irp`, `abort-usbd`, `abort-ms` for the abort itself), then the IN's `irp` and `usbd` status and its `count`. An IN that the cancel does not end in 10 s is `STUCK`: its memory is left to it and the program stops. `tests/guests/matrix`'s cancel leg runs it on this project's controller and on Windows' own UHCI driver (`README.md` there, "The legs").

## The EHCI terminating-packet program

The 46F4:5A50 test sink has one high-speed bulk OUT endpoint (01h).
The driver requests the QEMU flavour's private terminating-packet flag for
both a 512-byte OUT and a 511-byte OUT. The sink ACKs each USB transaction
and completes a logical transfer when it sees a short packet. Vendor IN
request D1h reads four little-endian words: completed transfer count,
payload length, byte sum and packet count. The driver requires counts of
two packets for the exact multiple and one for the short transfer. It logs
the URB and sink results and writes `CT ZLP PASS` only when both agree.

## Running it

```
tests\guests\ctllen\build-ctllen.cmd <MSVC 6.0 folder> <Windows 2000 DDK folder> <output folder>
python ctl.py --qemu EXE --firmware DIR new --base IMG --dir DIR --drv <output folder> [--extra <controller driver's folder>] [--tool RDCUDEV.EXE]
python ctl.py --qemu EXE --firmware DIR --port N start --dir DIR --tag a1 --system 98|2000|xp --hc uhci,ohci,ehci
python ctl.py --port N plug uhci --full
```

The driver is installed by the system's own wizard (98 SE, ME: "Specify a location", `D:\CTL`) or with `tests/guests/rdcu-nt`'s `RDCUDEV update` (2000, XP); it runs at every plug. `--layout dvorak` before the command for xHCI98's NT images. `IMG`, `EXE`, the kits and the work folder are the user's own and are never named here.
