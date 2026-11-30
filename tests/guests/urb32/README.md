# tests/guests/urb32

Test scaffolding, not part of anything this repository ships: a test-only kernel driver and its console client that put `URB_FUNCTION_CONTROL_TRANSFER_EX` (0x32) on a real USB device stack, as a client driver does, and report what the stack answers. It serves design record 0005 and its readings, `docs/testing/urb32-control-transfer-ex.md`. Every run is an emulator reading and is recorded as one (`AGENTS.md`, "How work is done").

The test driver `urb32t.sys` is a WDM function driver for QEMU's `usb-storage` device (`USB\VID_46F4&PID_0001`), installed in the place of `usbstor` for the reading. At its start it selects the device's first configuration, so that it holds a pipe handle to pass. On `IOCTL_URB32_RUN` from the client it builds one URB from the request (function, `Timeout`, transfer flags, pipe handle or the default-pipe flag, a change to the header's `Length`, buffer length, SETUP packet), sends it down its stack with `IRP_MJ_INTERNAL_DEVICE_CONTROL` / `IOCTL_INTERNAL_USB_SUBMIT_URB` from an IRP of its own, waits for it (cancelling the IRP if 30 s pass), and gives back the IRP's status, `IoCallDriver`'s return, the URB's `USBD_STATUS`, the bytes moved, the time from the call to the completion in microseconds (`KeQueryPerformanceCounter`), and the first bytes of the buffer. The client `U32CLI.EXE` runs each case of its table twice and prints one `R U32` line per run.

The test filter `urb32f.sys` is a pass-through WDM lower filter, set by the guest script as the class lower filter of the USB and HIDClass setup classes, so that it sits between each USB device's function driver and the device's PDO (after a restart also below hubs and the controller). It changes no IRP; for each 0x32 going down it writes one line to I/O port 0xE9 (QEMU's `isa-debugcon`) at completion: the device's first hardware id, the driver directly above it, the SETUP packet, `Timeout`, `TransferFlags`, the header's `Length`, whether the pipe handle is NULL, the IRP's and the URB's status, the bytes and the time. It shows which of Windows' own drivers send 0x32 and what they send.

Everything takes its paths as arguments: the guest images, the kits and the work folder are the user's own and are never named here.

## Files

| File | What it does |
|---|---|
| `driver/urb32t.c`, `urb32io.h`, `sources`, `makefile` | The test driver, built with WDK 7.1's build environment: x64 for Windows Vista (`WLH`), where the kit's `usb.h` declares 0x32; x86 for XP (`WXP`, WDK 7.1 has no Windows 2000 target), with 0x32's number and layout given where the kit lacks them and nothing called that Windows 2000 lacks, so it also loads there |
| `driver/urb32t.inf` | Its INF, for x86 and x64, with an undecorated models section for Windows 2000; the DriverVer date is a placeholder written by `make-urb32.ps1` |
| `filter/urb32f.c`, `sources`, `makefile` | The test filter, built the same way |
| `guest/u32cli.c` | The client and its table of cases; with arguments, the cases named, in the order named |
| `guest/U32LEG.CMD` | The guest side, put on the medium as `RLEG.CMD` for `tests/guests/rdcu-nt`'s poller: the test certificate added; with `--hc xhci` this project's driver installed on `qemu-xhci` first (`RDCUDEV update`); with `U32\WATCH.ON` on the medium (`--hc msxhci`, `--watch`) the filter installed (`sc create`, the classes' `LowerFilters`, what they held before read first) and the keyboard, mouse and stick asked for one by one, and the lock keys asked for (`R WANT leds`); on Windows 2000 and XP this project's driver installed as Have Disk installs it (`RDCUDEV havedisk`), and a restart taken and the rest done after it when the install asks for one; `urb32t.sys` installed on the stick (`RDCUDEV update` with the INF, on every system); the device read (`RDCUDEV show`, `tree`); `U32CLI.EXE` with the cases of `U32\CASES.TXT` if the medium holds one; switched off. If the client cannot open the device, a restart, the stick asked for again where it is plugged on request, and the same again |
| `build-urb32.cmd` | Builds `urb32t.sys` and `urb32f.sys` (free, x86 and x64) with WDK 7.1, `U32CLI.EXE` for x86 with MSVC 6.0 (so that it runs on Windows 2000) and for x64 with WDK 7.1, from a copy of the sources in the output folder |
| `make-urb32.ps1` | The package: per architecture the INF (date written), the two images, the client and a catalog made with WDK 7.1's MakeCat; the x64 images and both catalogs signed with a throwaway self-signed SHA-1 code-signing certificate made in the current user's store, used once by WDK 7.1's SignTool and deleted with its key, as `tests/guests/rdcu-nt/make-package.ps1` does; its public half kept as `urb32t.cer` |
| `run_urb32.py` | One reading on one guest: `tests/guests/rdcu-nt/run_rdcu.py`'s set-up start and boot loop, imported, with this folder's medium and machine: `--hc ehci`, QEMU's `usb-ehci` with the stick on its port 1, served by Windows' own `usbehci` and `usbport`; `--hc msxhci`, `qemu-xhci` (`p2=4,p3=4`) with nothing plugged at the start, served by Windows' own `usbxhci` (Windows 8 and later), the filter set and the devices plugged when the guest asks; `--hc xhci`, `qemu-xhci` with the stick on port 4, served by this project's driver from `--package`, or with `--watch` as `msxhci` but on this driver. `--cases` names the cases and their order. With `--hc msxhci` or `--watch` the keyboard is plugged with QEMU's packet capture (`pcap`, `kbd-<start>.pcap`), and when the guest asks the host presses Caps Lock, Num Lock and Scroll Lock twice each through QEMU's keyboard input; `result.json`'s `kbd_led_reports` lists each HID SET_REPORT(Output) the capture holds, with its data byte (the LED bits: 1 Num Lock, 2 Caps Lock, 4 Scroll Lock) and its completion's status. Two profiles beside `run_rdcu.py`'s: `w10i` and `w10i64`, Windows 10 images installed on an i440FX machine with an IDE disk (their set-up start through `RELEV.VBS`) |

`run_urb32.py` imports `run_rdcu.py`, `qemuguest.py` and `screens.py` from `tests/guests/rdcu-nt` and copies that folder's `RSETUP.CMD`, `RPOLL.CMD`, `RRUN.VBS`, `RSETNT.REG`, `RINFO.VBS` and `RELEV.VBS` onto the medium unchanged; `RDCUDEV.EXE` is that folder's tool, built by its `build-rdcudev.cmd`. On 64-bit Windows the set-up start sets test-signing mode (`RSETUP.CMD`); no boot option that disables signature enforcement is chosen.

## The cases

| Case | URB |
|---|---|
| c01, c02, c03 | 0x32, GET_DESCRIPTOR(device), 18 bytes, the default-pipe flag; `Timeout` 0, 5000, 1 |
| c04 | 0x08, `URB_FUNCTION_CONTROL_TRANSFER`, the same request, for comparison |
| c05 | 0x32, GET_DESCRIPTOR(device) with `wLength` 255 and a 255-byte buffer, short transfer allowed |
| c06, c07, c08 | 0x32, a vendor IN request the device does not know (`C0 5A`, 8 bytes); `Timeout` 5000, 1, 0 |
| c09 | 0x32, OUT with no data stage: CLEAR_FEATURE(DEVICE_REMOTE_WAKEUP) |
| c10 | 0x32, a vendor OUT request with 8 data bytes the device does not know (`40 5A`) |
| c11 | 0x32, GET_DESCRIPTOR(device) on the first pipe's handle (a bulk pipe), no default-pipe flag |
| c12 | 0x32, GET_DESCRIPTOR(device) with a NULL pipe handle and no default-pipe flag |
| c13, c14 | 0x32, GET_DESCRIPTOR(device) with the header's `Length` 8 bytes short, 16 bytes long |
| c15 | 0x32, GET_DESCRIPTOR(device) with the OUT direction flag |
| c16 | 0x32, GET_DESCRIPTOR(device), `Timeout` 0xFFFFFFFF |
| c17, c18, c19 | 0x32, GET_DESCRIPTOR(device) on the first pipe's handle, no default-pipe flag; `Timeout` 1000, 1, 0: where the stack sends it to the bulk endpoint and it stays pending, these read the timeout |
| c20 | c02 again, after the bulk-pipe cases |
| c21, c22 | c15 with `Timeout` 1000 and 0: where the stack sends the OUT data stage and the transfer stays pending, these read the timeout on the default pipe |

On Windows 10's `usbxhci`, c15, c21 and c22 lose the device (every device on the controller is enumerated again and the test driver's stack is left on a device that has gone), so each goes last or alone (`--cases`).

## Running it

```
tests\guests\urb32\build-urb32.cmd <WDK 7.1 folder> <build folder> <MSVC 6.0 folder>
powershell -NoProfile -ExecutionPolicy Bypass -File tests\guests\urb32\make-urb32.ps1 -Bin <build folder> -Out <package folder> -Wdk <WDK 7.1 folder>
python tests\guests\urb32\run_urb32.py --guest <profile> --base <image> --hc ehci|msxhci|xhci --u32 <package folder> --tool <rdcudev folder> --work <work folder> [--package <rdcu-nt package>] [--watch] [--cases c01,c02,...] [--name N] [--port N]
```

`--guest` takes `run_rdcu.py`'s profiles. A run writes `<work>/<name>/` as `run_rdcu.py` does, with `result.json` holding every COM1 line, the `R U32` lines apart, and the lines of each start's port 0xE9 log that name function 0x32 or come from the filter. Nothing of it is tracked. QEMU's processes are started and ended by the script; `pids.txt` lists each one.
