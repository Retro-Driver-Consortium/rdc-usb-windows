# 0103 - Observe private controller fixtures

**Status:** Proposed.

The QEMU test flavours add observations for the held INTx and EHCI
transfer fixtures. The xHCI ISR logs its first declined all-ones USBSTS
using the last status recorded by the core ISR. EHCI logs DMA allocation,
free and keep so the dead-controller reading can check ownership.

For the private EHCI sink on bulk OUT endpoint 1, the fixture client
requests a terminating packet through TransferFlags bit 31. The host
sets RDCU_XFER_ZERO_PACKET on the final segment. Check the sink sees
512, zero and 511 bytes, with the two readbacks in order. Check the held
INTx run sees one decline and keeps its outstanding DMA allocations.

These aids serve the QEMU controller readings under the host-controller
contract. Build and check the imports of the QEMU flavour and compare
the release driver code with the ordinary build.
