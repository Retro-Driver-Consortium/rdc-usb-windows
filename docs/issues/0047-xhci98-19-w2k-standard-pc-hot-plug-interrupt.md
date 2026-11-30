# 0047 - Carried from xHCI98: on Windows 2000 with the Standard PC computer type an NVMe drive hot-added behind a tunnel gets no interrupt

**State:** fixed in xHCI98 (its 3.3.0.0, the drive running polled); applies here in part: the interrupt is rdc-usb-windows', the polled Stor98 half has no counterpart here. Source: xHCI98 3.6.0.0, https://github.com/yeokm1/xhci98, commit `044021d`, `docs/issues/19-w2k-standard-pc-hot-plug-interrupt.md` (xHCI98's issue 19).

## What xHCI98 recorded

On Windows 2000 with the Standard PC HAL (the emulator only, QEMU's q35 with the ASM4242 USB4 model), an NVMe drive plugged in behind a tunnel after the start stayed at Code 10: its Interrupt Line reads 0, Windows 2000's `pci.sys` gives a hot-added function the IRQ its Line holds, so the drive got none and SCSIport refused the start. Fixed by the connection manager's child filter adding the tunnel port's own wire's interrupt for a function whose pin, swizzled up through the bridges, arrives on the port's pin; Stor98 then polls the drive, since its Line still reads 0.

## Whether it applies here

- In part: rdc-usb-windows' `src/wdm/cm/rdcu_cm_reenum.c` (`CmRegIrqWire`) discovers the wire, `src/wdm/cm/rdcu_cm_filt.c` adds it to the requirements and strips it from the start forwarded to `pci.sys`, and `src/wdm/cm/rdcu_cm_irq.c` (`CmIrqWire`, `CmIrqReqAdd`, `CmIrqStartStrip`) with `src/wdm/cm/rdcu_cm_reg.c` (`CmReadIrqGate`) add the provable interrupt behind the Standard PC HAL gate; the added interrupt is stripped from the start passed to `pci.sys` while SCSIport receives it, which is why Stor98 still polls. Held by `tests/host/test_cm_irq.c` (`test_hal`, `test_wire`, `test_req`, `test_start`, `test_sequences`). The polled Stor98 half has no counterpart: this project ships no NVMe driver (`docs/roadmap.md`).

## Controller types

PCI interrupt routing (the Standard PC HAL's `pci.sys`), which by cause hits any PCI function hot-added on that HAL, not a USB controller type.

## Held here

The host tests named above; no guest reading.
