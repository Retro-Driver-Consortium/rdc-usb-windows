# Windows core pins at 49396dba

Both core pins name rdc-usb-core 0.2.1.0, commit
`49396dba3fe13c3fc754401dce9ec5d955f85556`, host contract 0.44.
The Own storage VxD follows the same pin.

## What changed

- Core record 0063, section 14, admits wide isochronous xHCI ESIT payloads,
  reports the admitted byte and packet limits, and defines the staged IN
  buffer lifetime. The host stages the shared start validator header.
  EHCI WDM and Own already include the core's common directory.
- All controller starts supply nine indexed settings with table version 4.
  xHCI WDM reads the ETE opt-in through its existing registry precedence.
  The three xHCI INFs write the default of 0. EHCI WDM and the Own storage
  VxD supply the row as absent with value 0. Own uses compiled start
  settings and has no registry source for them. It can start xHCI, and its
  storage class uses bulk and control transfers. Design record 0277 records
  the Own exemption from the named read.
  The core enables ETE only for value 1 on a capable controller.
- xHCI WDM samples effective staging while opening the controller's mapping
  resources. Wide staged IN uses explicit bounce before the HAL map queue.
  The core gets the bounce pages and CPU view. Completion copies successful
  and short packet Actual ranges at their original offsets. Unstaged IN
  retains the HAL flush.
- Live SSP bandwidth uses up to 512 USB packets per service interval.
  The device pages still estimate descriptor-only endpoints when ESIT is
  unknown. The existing display cap applies to the accumulated figures.
- EHCI WDM's lower edge stores both isochronous limits in ULONG. The Own
  class adapter compares the client's fixed count with the pipe's limit.
  The UHCI long-interrupt change in core record 0117 uses the host's
  existing serialized request path and aggregate Actual. The host still
  applies its existing short-transfer policy.
- Core record 0103 independently bounds xHCI start register polls,
  firmware settle and port-power waits. xHCI WDM's existing sleep can
  return elapsed after supplying the remaining minimum in stalls while
  the clock sample stays fixed. The regular sleep on EHCI WDM waits for
  the kernel tick, and the Own VxD uses its advancing VTD or system clock.
  A retained-state xHCI resume keeps the staging mode of the open pipes.
  A full restart samples it again when opening the mapping resources.

## Host readings

| Suite | Result |
|---|---|
| `test_hcdmap`, `test_isofill` | Exit 0. A wide staged IN that fits the HAL map queues bounce with no HAL register acquisition or flush. The mapped IN control case flushes and copies back. The copy fixture also checks successful, short and failed packet ranges, gap and tail sentinels, and the narrow 31-, 32-, 62- and 112-packet cases and the pool and page over-counts. |
| `test_perf` | Exit 0. At MPS 1,024, ESIT values 49,152, 49,153, 65,536, 65,537 and 524,288 bytes contribute 48, 49, 64, 65 and 512 USB packets before capping. The descriptor fallback and final cap are also checked. |
| `test_hcddrain`, `test_xhci_start`, `test_xhci_start_qemu` | Exit 0. The staged xHCI start producer supplies table version 4 and distinguishes absent, found and invalid ETE values. The start and unwind suites exercise the existing start path with host doubles. |
| `test_ehci` and `test_wsvc`, x86 and amd64, and `test_ehciiso`, `test_trlgx`, `test_trset`, `test_hcdperf`, x86 | Exit 0. Covers companion settings and transfer handling, the xHCI WDM wait with a stopped sample, and the settings tables and host diagnostic paths. |
| `test_msbv_abort` | Exit 0. The Own adapter opens at and refuses one above the mocked core counts of 62 and 112 narrow, and 2, 5 and 29 wide. The Own settings fixture checks the indexed absent ETE row. |
| `test_upgset`, `test_infours`, `test_w95`, `test_ntinst` | Exit 0. Installer settings, INF and installation paths ran against the updated inventory. |
| Pinned core `test_xhci_fwhalt` and `test_xhci_waitbudget` | Exit 0. The start fixture supplies a fixed clock and a sleep that can return elapsed, as xHCI WDM does. Cases reach the independent register-poll, firmware-settle and port-power bounds and exercise completion and cancellation precedence. |
| Pinned core `test_uhci_ct`, `test_ohci_ct`, `test_ehci_ct`, `test_xhci_adapt`, `test_pipe`, `test_xhci_stagecopy` | Exit 0. The companion start and transfer fixtures and the xHCI settings, endpoint and staging fixtures ran on the new pin. |
| Image builds | Exit 0 for the x86 release xHCI bus and helper, the x86 release and test EHCI images, and the Own storage VxD. |
| Altered copies of the WDM fixtures | Bypassing explicit bounce made `test_hcdmap` fail (exit 1). Copying failed packets or copying Length instead of Actual made `test_isofill` fail (exit 1 each). SSP ceilings of 48 and 64 made `test_perf` fail (exits 8 and 4). |
| Arrival evidence and working-tree hashes | Exit 0. The arrival inventories include the touched imported files. |
| `test_xhci_work`, x86 and amd64, and `test_xhci_work_free`, amd64 | Exit 0. Staging is sampled again when mapping resources reopen. The dispatch classification sends wide staged IN to the bounce worker even when a HAL map would fit. The fixture checks allocation failure, cancellation before core submit, completion, DMA block disposal and drain. It models the Windows dispatch and core submit boundaries. |
| `test_perf` | Exit 0 on the follow-up run. ESIT `0xffffffff` at MPS 1,024 contributes 512 packets before the display cap. |
| Pinned core `test_xhci_isobudget`, `test_xhci_isofill`, `test_xhci_isopub`, `test_xhci_isowrap`, `test_xhci_isomap`, `test_xhci_iso` | Exit 0. The core fixtures exercise pool and page ring budgets, publication, ring-space refusal and busy retries. |
| WDM source-check header-only fixture | Exit 0 for the assertion. The WDM build exits 1 before kit discovery when the pinned paths differ only in `rdcustart.h`. The case ran in isolation with prebuilt fixture data and read-only Git commands. |

The Windows `test_isofill` links the core's packet parser. It has no
controller allocation or transfer-ring submit units. The Own adapter
fixture doubles the contract's pipe information and submit calls. Real
ring readings above are from the pinned core's suites.

## Readings still owed

Task 13.20 still owes the full image matrix, host suites and source checks.
Task 13.21 has stopped-clock readings above. Its final host suite and source
check verification is still owed. The host readings use modeled devices and
registry values. No
guest or hardware was read for this pin move, including wide staged
isochronous IN and a long UHCI interrupt URB.
Wide staged isochronous IN bounce allocation rate and failure on
Windows 98 SE and ME under memory fragmentation.
The earlier frame-query migration in core record 0063, section 9 step C,
remains separate. This pin keeps the xHCI URB and bus-interface frame
query providers and their current IRQL behavior.
