# 0027 - The processor asked before CPUID and RDTSC in `rdcuxhci.sys`

**Status: Agreed** under the maintainers' blanket decision (`AGENTS.md`, "How work is done"), an independent review agreeing it; built. Issue 0024. No question: nothing a user sees or sets changes. The images are built, the function was run on the build host, and the driver was read on Windows 98 SE in QEMU's 486 model (section 6).

**Roadmap:** task 2.2 (the xHCI bus driver's x86 image), and issue 0024's closing reading.

## 1. The fault

`src/wdm/rdcu_hcd_io.c`, on x86, ran RDTSC in `HcdTscRead` and CPUID leaf 1 in `hcdCpuId` without asking whether the processor has them. `HcdTscStamp` calls both at each transfer's steps (rdc-usb-core's `src/xhci/xhci_xferio.c`), and `rdcu_hcd_ctl.c` and `rdcu_hcd_door.c` read the counter at a controller's start and at a snapshot, so both run in ordinary use. On a processor without them (a 486, some x86 systems on a chip, each of which Windows 98 and ME run on) the instruction is an invalid opcode in ring 0, and Windows stops. `rdcu_hcd.h` said every processor the targets run on has the counter; that is not so for Windows 98 and ME.

## 2. The change

`hcdCpuAsk`, x86 only, written new in `rdcu_hcd_io.c`, in inline assembly (new assembly, which `AGENTS.md` asks a record for: this one):

1. **The ID bit.** EFLAGS bit 21 is flipped, read back and put back as found; CPUID exists where it changed (Intel's application note AP-485, "Identifying a processor that supports CPUID"). EBX is saved and restored by hand around the CPUID instructions, since MSVC 6.0 does not see that the emitted bytes write it (the reason `hcdCpuId` already gives).
2. **Leaf 0 before leaf 1.** Leaf 0's EAX is the highest standard leaf; leaf 1 is asked only where it is 1 or more, so a processor whose CPUID has leaf 0 alone is not asked a leaf it does not answer.
3. **The counter.** Leaf 1's EDX bit 4 (TSC).
4. **Kept.** The answer is stored once in `hcdCpuHas` (bit 0 asked, 1 CPUID, 2 TSC) and read from there after. Two processors that ask at once compute the same value and each writes it whole; nothing depends on which write lands. Callable at any IRQL: no lock, no wait, no memory but the static word.

`HcdTscRead` returns 0 in both halves where there is no counter; `hcdCpuId` returns 0 where there is no CPUID, as it already did for a processor without an APIC.

**The amd64 image is not changed:** every processor it runs on has both instructions, and it uses the compiler's intrinsics as before.

## 3. Why the zero counts are safe

The counter feeds only the extended statistics (rdc-usb-core's `src/xhci/xhci_xstat.c`, task 36.21) the staging copy's cost figure (`xhci_staging.c`), the clocks' pair of the statistics' snapshot (`rdcu_hcd_ctl.c`, `rdcu_hcd_door.c`) and the time a class driver's telemetry is taken (`rdcu_hcd_urb.c`, `TscLo` and `TscHi`). A stamp of 0 is stored by `HcdTscStamp` as 1, so a stamp still reads as stamped, and every interval between two stamps is 0: the elapsed timing values are 0, and the sample counts and the other statistics continue to accumulate. The staging figure counts 0 units; the snapshot's and the telemetry's counts read 0. No timeout, poll, wait or transfer decision reads the counter: the driver's clocks for those are the system time and the kernel's timers (`KeQuerySystemTime`, `KeDelayExecutionThread`, the core's logical timers), which this change does not touch.

## 4. The other sites, read

- `src/wdm/msi4nt.h` (`MsgIrqpHaveCpuid`, `MsgIrqpCpuid`): asks the ID bit before CPUID; it runs no RDTSC. Not changed.
- `src/tree/rdcu_tr_snap.c` (`cpu_tsc_invariant`, the USB Tree, user mode): asks the ID bit and the extended leaf's range before CPUID; it runs no RDTSC. Not changed.
- `rdcuehci.sys`, `src/vxd`, `src/nt` and the installer: neither instruction.
- A processor whose CPUID works although its ID bit is fixed (a Vortex86 as WINUSB's issue 5 reports one) is taken to have neither, and loses the counter-based timing measurements alone.

## 5. What stays

The statistics' layout, the stamps' meaning, the snapshot's fields, the amd64 image, every setting.

## 6. How it is tested

- **Built:** the x86 release and qemu images (the Windows 2000 DDK and MSVC 6.0) and the amd64 images (WDK 7.1); the arrival check with the function's three permitted regions; the text, settings, import and names checks.
- **The function on the build host:** taken from the file, built by MSVC 6.0 with `/O2`, run twice: `has 7` (asked, CPUID, TSC); the listing saves and restores EBX and EBP.
- **A guest without the counter**, in this order of preference:
  1. QEMU (TCG) with `-cpu 486`, where Windows 98 SE starts there: QEMU's 486 model answers CPUID with family 4 and leaf 1's EDX without TSC, so the driver takes the no-counter path. QEMU's interpreter runs RDTSC on any model, so this reading shows the driver working with the counts at 0, not the fault avoided: the build before would not stop there either.
  2. 86Box, which has processors without CPUID or the counter (`docs/testing/86box-usb-controllers.md`), but no xHCI controller: the image cannot start a controller there.
  3. A machine: a 486-class board with PCI, an xHCI card and Windows 98 SE.
- What was read is in issue 0024: option 1, Windows 98 SE on QEMU's 486, the driver started and a stick written and read, emulator reading, single.
