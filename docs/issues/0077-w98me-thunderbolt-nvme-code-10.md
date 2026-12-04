# 0077 - Windows 98 SE and ME, an NVMe drive in a Thunderbolt or USB4 enclosure is set up but its NVMe driver cannot start it (Code 10)

**State:** Resolved by `rdc-nvmewin` 3.5 (maintainers), read on real hardware on Windows 98 SE; one known remaining item (Fast Polling fallback) below. The 3.4 failure was in the NVMe driver, not in this package. Windows ME shares the driver and was not read on hardware.

## What was seen

A maintainer's real laptop under Windows 98 SE with the 0.1.2.0 release candidate, an NVMe drive in an ASMedia 246x Thunderbolt 3 and USB4 enclosure on an Alpine Ridge controller:

- RDC's connection manager approved the enclosure; the PCIe tunnel came up (Gen3 x2); the bridges and the NVMe function were enumerated with resources (memory `E0000000` to `E0005FFF`, IRQ 10).
- The NVMe miniport, `NVMEW9X.MPD` of `rdc-nvmewin` 3.4, then failed to start with problem code 10, and no drive letter appeared. The NVMe function's PCI status read `0810`, Signaled Target Abort set.
- With the enclosure attached at power-on, a cold boot stopped with a fatal exception 0E at `01A7:BFF72170` (the `KERNEL32` range).
- The same drive worked under xHCI98 3.6.0.0 with its Stor98 driver.

The part this repository supplies (approval, tunnel, enumeration, resources) worked as far as the readings go (the same drive started under xHCI98 3.6.0.0); the NVMe driver returned Code 10 after enumeration, on a hot-added, tunnelled controller. The cause of that, and of the cold-boot crash, was not established at first. This package carries no NVMe driver of its own (a deliberate narrowing of parity with xHCI98's Stor98).

## Cause of the 3.4 Code 10

Not isolated. A BAR2-first theory (the driver taking the second base address register instead of the NVMe controller's first) was suggested, but on the 3.5 boot of the same laptop the resource list showed BAR0 (`E0000000`) first, so the resource order seen does not confirm it. What changed between 3.4 and 3.5 is recorded in the `rdc-nvmewin` repository: constrained discovery of the controller's registers and resources under Windows 98, release of the claim, guards against all-ones reads and a missing interrupt, a full-dword command-register read, and polled operation when no interrupt is available. Which of these cured the Code 10 was not separated by a reading. The cold-boot crash has not been seen again with 3.5.

## Resolution

`rdc-nvmewin` 3.5 started the drive on the maintainers' laptop on Windows 98 SE both hot-plugged and attached at power-on, with a drive letter (real hardware). In the emulator, a Thunderbolt tunnel with the NVMe behind it started on Windows 98 SE and ME, hot-plugged and cold-attached. This package's connection manager (RDC USB for Windows 0.1.3.0) starts such a controller without an interrupt only when `rdc-nvmewin` 3.5 or later is installed: Thunderbolt/USB4 NVMe on Windows 98 SE and ME needs RDC NVMe driver 3.5 or later.

## Known remaining item

With 3.5 the driver can fall back to Fast Polling when its clear of the PCI interrupt-disable bit does not stick on Windows 98 (the NVMe's command register read `0406`, INTx disabled, with IRQ 10 assigned). That gives a constantly blinking enclosure LED and a lower speed (400 to 700 MB/s against about 1000 MB/s for Stor98 on the same drive). A fix is in progress in `rdc-nvmewin` (not yet read on hardware).

## xHCI98

Stor98 started the same drive on the same machine. `rdc-nvmewin` may reference Stor98's code with its notices kept (maintainers).

## Workaround

With 3.4: none known. Install RDC NVMe driver 3.5 or later. Before 3.5, do not attach such an enclosure at power-on on Windows 98 SE or ME.

## Fix

`rdc-nvmewin` 3.5 (maintainers). See also issues 0046 and 0047.
