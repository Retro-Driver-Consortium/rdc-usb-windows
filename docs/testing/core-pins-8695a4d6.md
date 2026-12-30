# Windows core pins at 8695a4d6

Both Windows core pins select rdc-usb-core commit
`8695a4d6c54cc54c3123ed33fa9cf67ad5d99dfb` (rdc-usb-core 0.2.6.0), host
contract 0.50. The Own storage VxD uses the xHCI WDM pin. The preceding
pin was [`949435b3`](core-pins-949435b3.md) (rdc-usb-core 0.2.3.0, contract
0.47). The settings table (12 rows at version 6) does not change.

## What changes for Windows

- A machine that stood still is no evidence against a controller (core
  design record 0125). The frame counter's watch of UHCI, OHCI and EHCI, the
  waits for a register, a root port's and a hub's reset, a control
  transfer's wait and the xHCI command watchdog count the time that passes
  between two looks only up to a limit, or wait once more. Before, a pause of
  the whole machine of 250 ms could fail a controller.
- A failed memory allocation refuses one thing and leaves the rest working
  (core design record 0122): each xHCI pipe keeps its own transfer node, a
  start that cannot have its scratch page is refused, the pages of a failed
  open are given back on UHCI, OHCI and EHCI, and a device whose reset had
  no memory to open its pipes again is dropped, to be enumerated again.
- An OHCI controller taken out during a port reset is seen as gone.
- An xHCI transfer cancelled while its pipe is being closed leaves no part
  behind that only the work entry could clear.

## What the Windows hosts had to change

- `rdcuehci.sys`: the restore after a device reset answers no memory, and
  not an I/O error, where the core had none for a pipe's open.
  `test_ehciiso` checks the answer; the core's `test_ctdev` checks that the
  device is then dropped.
- `rdcuxhci.sys`: since contract 0.49 the core fences a pipe that is opened
  again after a port reset with its streams kept, and only
  `RdcuPipeStreamsClose` lifts the fence. This driver opens and closes
  streams through the queued configuration work, so its close would have left
  the pipe refusing every transfer. The restore lifts the fence; while the
  streams are open, the submit refuses the pipe without it.
  `test_xhci_reset` runs the restore with the core's own fence and test,
  and an altered copy that leaves the fence set.
- `rdcucm.sys`: the PCI hot plug grant on Windows NT 3.1 to 4.0 stays at
  contract 0.49. From 0.50 on the core can withdraw a stop and tell it as
  kept, which this host does not act on.

Not used here: `RdcuPciHpClaim` (0.48), the streams entries (0.49) and
`RdcuPciHpStopRefused` (0.50). Each is optional.
