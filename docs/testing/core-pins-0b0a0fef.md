# Windows core pins at 0b0a0fef

On the release 2 branch, `src/wdm/core.commit` and `src/wdm/ehci/core.commit` both name rdc-usb-core 0.2.0.0, commit `0b0a0fefec868ff55628358713537f5be487e31e`, host contract 0.43. The Own storage VxD uses the same core pin.

## What changed

- The Own storage VxD grants `RDCU_CAP_DMA_ZEROED` from host contract 0.43 because its page allocator zeroes each fresh DMA block. EHCI WDM's `RdcuSvcDmaAlloc` in `rdcu_ehci_os.c` explicitly zeroes whole blocks and leaves the grant clear because only the xHCI core reads it. The EHCI image does not start that core. The xHCI WDM allocator in `rdcu_hcd_csvc.c` gives no zeroing guarantee and leaves the grant clear.
- All three hosts leave `RDCU_CAP_SEGMENT_BOUNDED` clear, so eligible polls have an initial stall window of up to 1 ms from contract start. On the first xHCI WDM start, the mode 4 quiet handoff runs before `RdcuCtlStart` with no stall budget. The core extension starts with zero budget (`xhci_core.c`) and the adapter sets `StartPollStallUs` during contract start (`xhci_adapt.c`).
- EHCI WDM cleans up an abandoned line start without retrying in polling mode. On initial start, EHCI WDM carries GONE through hand-back and removal cleanup. This suppresses firmware return after release clears cancellation. CANCELLED and other failures retain the present-controller policy. Power restart has no failed-start hand-back. xHCI WDM releases a start that returned `RDCU_E_GONE` without owing firmware hand-back. Other failed contract starts, including `RDCU_E_CANCELLED`, still owe hand-back.
- UHCI, OHCI and EHCI now accept ordered bulk and interrupt queues. Each pipe in the EHCI WDM request layer and the Own class adapter still gives the core one such transfer at a time. Both completion paths already account for bytes transferred before an error.
- The xHCI WDM host signals PDO removal through `PortPdoRemoved`. The Own VxD uses the core's off provider, which now asks the running enumeration passes to recheck withdrawal tickets on Gone ports.

## Host readings

| Suite | Result |
|---|---|
| `test_ehci`, x86 and amd64 | Exit 0 on both. The staged `HcStart` returns `RDCU_E_CANCELLED` unchanged, closes and releases the controller, and does not retry in polling mode. Removing the CANCELLED guard made the functional case and the wiring check fail on both architectures (exit 1). The source checks cover the start grants and the one-transfer admission guards in both request layers. |
| `test_trlgx`, x86 | Exit 0, 1050 checks. The staged production `CoreAdd`, `HandBack` and `CoreRemove` run with host doubles. GONE skips the firmware-return call and reaches cleanup as gone. CANCELLED and an ordinary failure reach firmware return and cleanup as present. Before the fix, both GONE checks failed (binary exit 2, runner exit 1). |
| `test_xhci_start` and `test_xhci_start_qemu`, x86 | Exit 0, 410 and 418 checks. The staged failed-start path releases with no firmware hand-back owed for GONE and with hand-back owed for CANCELLED and other failures. With the original unconditional assignment, each suite failed the GONE case (exit 1). |
| `test_msbv_abort`, x86 | Exit 0, 50 checks. Exercises the class adapter's abort path with host test doubles. |
| Arrival evidence and working-tree hashes | Exit 0 for both checks. The working-tree manifests carry the changed files' hashes. |

## Guest readings not read yet

- xHCI WDM starts, stop and removal on the pinned core.
- UHCI, OHCI and EHCI WDM starts, bulk and interrupt completion, cancellation and restart.
- Own storage VxD starts and storage I/O, and xHCI root and hub port replug after a deferred withdrawal.

The full image build and hardware readings are also open.
