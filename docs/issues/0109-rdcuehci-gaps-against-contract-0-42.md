# 0109 - rdcuehci.sys: places where the driver differs from host contract 0.42

Copyright (c) 2026 Retro Driver Consortium. Licensed under CC BY 4.0 (SPDX-License-Identifier: CC-BY-4.0); see LICENSE-docs.md.

State: open: found by reading the code against `rdcuhost.h` 0.42 of rdc-usb-core 0.1.7.0. No field report names one. Items 1 to 6 are older than the pin to 0.1.7.0. Item 7 came with it.

## The list

1. **A hub's own descriptor and the sleep.** The worker reads a hub's descriptor once after its FDO starts (`DoorReadHubDesc`, `rdcu_ehci_door.c`). If the controller is suspended first, the read fails: a UHCI or OHCI core answers `RDCU_CTL_NOT_SENT` at once, and an EHCI one can wait for its time limit. The hub's node information then shows its port count with no characteristics, power-good time or current read from the hub, until the hub starts again. Keeping the read queued until the wake was tried and taken back: the queued read holds the hub's door, and a hub removed after its ancestor then depends on item 2.
2. **The door's drain waits once.** `DoorDrain` ignores the answer of its wait. Windows 98's NTKERN can end such a wait early (design record 0125), and `CoreEnter` loops for that reason.
3. **A PnP stop between the bus driver's D0 and the resume.** `IRP_MN_STOP_DEVICE` does not wait for the queued device power work. If it runs first, the controller is in D0 while the driver still records the low state, and it is stopped as gone, which masks nothing.
4. **A stop in a low state is made as gone** (design record 0015, question 415). The contract now has a stop as present for a sleeping UHCI or OHCI. It reads no register either and keeps the memory too.
5. **The hand-back to the firmware at a removal** (design record 0015, section 5.3.1). The contract names a removal among the places where it is not to be made. `docs/testing/rdcuehci-hand-back.md` records the hand-back at such points on emulators.
6. **A failed suspend can be stopped twice.** The core can answer failed with its own stop made, or, for an EHCI refused at entry, without one. The answer does not tell, so the host always stops. Where the core had stopped, the second stop counts again and can mask the interrupt again, but finds nothing more to halt.
7. **A closed register window.** What design record 0015, section 5.4.4.1, lists under "What is left".

## What would close it

Each item needs its own decision. Items 5 and 7 may need a change of the contract in rdc-usb-core instead.
