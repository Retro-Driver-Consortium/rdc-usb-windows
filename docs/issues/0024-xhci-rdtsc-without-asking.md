# 0024 - `rdcuxhci.sys` on x86 runs CPUID and RDTSC on processors without them

**State:** fixed (design record 0027), built; read in QEMU on Windows 98 SE with its 486 model, which has CPUID and no counter (emulator reading, single); not read on a processor that faults on either instruction. Found by reading this repository after WINUSB's issues 2 and 5 (`https://github.com/ages2001/WINUSB/issues/2`, `https://github.com/ages2001/WINUSB/issues/5`), where a driver refused processors that have a time stamp counter; here the fault is the other way round.

## The defect

`src/wdm/rdcu_hcd_io.c`, x86: `HcdTscRead` ran RDTSC and `hcdCpuId` ran CPUID leaf 1 with no question asked first. `HcdTscStamp` runs both at each transfer's steps (rdc-usb-core's `src/xhci/xhci_xferio.c`), and `rdcu_hcd_ctl.c` reads the counter at a controller's start, so both are reached in ordinary use, not only under a setting. `rdcu_hcd.h` gave as its reason that every processor the targets run on has the counter. Windows 98 and ME run on a 486, and on x86 systems on a chip, that have no CPUID, no counter, or neither. There each instruction is an invalid opcode in the kernel, which stops Windows.

The amd64 image is not affected: every processor it runs on has both. `rdcuehci.sys` and the other images run neither instruction; `src/wdm/msi4nt.h` asks for CPUID first, and `src/tree/rdcu_tr_snap.c` asks whether EFLAGS' ID bit can be changed.

## The change

Design record 0027. `hcdCpuAsk`, x86 only: CPUID where EFLAGS' ID bit can be changed and leaf 0 answers a highest leaf of 1 or more, RDTSC where leaf 1's EDX bit 4 is set; asked once and kept. Without CPUID the processor's number in a stamp reads 0, and without the counter the counts read 0. A stamp of 0 is already stored as one count (`HcdTscStamp`), so "stamped" keeps its meaning and every interval reads 0: the elapsed timing values are 0, the sample counts and the other statistics continue to accumulate, and no transfer is treated otherwise. A processor whose CPUID and counter work although its ID bit is fixed (WINUSB's issue 5 reports a Vortex86 that behaves so) loses the counter-based timing measurements and nothing else.

## How it was tested

- The x86 release and qemu images build (`scripts/build-wdm.ps1`, the Windows 2000 DDK and MSVC 6.0); the arrival check has 0 differences, with three permitted regions of their own.
- The function, taken from the file and built by MSVC 6.0 (`/O2 /FAs`) into a host program: `has 7`, twice, on a processor with both; its listing saves and restores EBX, EBP and the flags.
- **Read in QEMU with `-cpu 486`** (QEMU 11.1.0, TCG, `tests/guests/rdcu-9x/vm9x.py` with `--qemu-arg=-cpu --qemu-arg=486`, the rest of its machine as `docs/testing/rdcuxhci-first-reading-9x.md` has it; the 98 SE image of that record, SHA-256 `827f89f593c70f0cc310dd3a73b8c8f5c4ddebfb45c2ed5aed4fb876150d56ee`, on an overlay; the qemu flavour built at this branch's code, `rdcuxhci.sys` SHA-256 `5e901c8fc3c6b2775231e1881ce68e4f7c37174fc3aff7dde665fbe32d489ada`). System Properties named the processor `GenuineIntel 80486`; QEMU's 486 model answers CPUID with leaf 1's EDX bit 4 clear, so the driver took the no-counter path. The INF installed, the driver started after the restart (292 lines on port 0xE9, no failure among the counters), a `usb-storage` stick was enumerated and installed by the system's `USBSTOR.INF`, and `RDSTICK.BAT` wrote 1 MiB to it and compared it (`RD CHECK stick-write PASS`, `stick-read PASS`); after the shut down `RAND1.BIN` on the stick's image matched `RAND.BIN`'s SHA-256. Emulator reading, single. It shows the driver working with the counts at 0; it cannot show the fault avoided, since QEMU's interpreter runs RDTSC on any model and the build before would not have stopped either.
- Not read: a processor that faults on CPUID or RDTSC. QEMU's interpreter runs both whatever the `-cpu` says; 86Box has such processors (`docs/testing/86box-usb-controllers.md`, "386 and 486, and the time stamp counter") but no xHCI controller. A processor whose ID bit is fixed was not read either.

## What would close it

Windows 98 SE on a 486-class machine with PCI and an xHCI card: the driver starts, a stick is read. By question 653 an emulator that has both would serve.
