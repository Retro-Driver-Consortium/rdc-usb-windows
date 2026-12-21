# Windows core pins at 227085d9

Both Windows core pins select rdc-usb-core 0.2.1.0, commit
`227085d95605aebc980b376ac15c500206a91c5a`, host contract 0.45.
The Own storage VxD uses the xHCI WDM pin. The
[preceding pin record](core-pins-ebe727a9.md) covers the settings table
and queue policy brought in at `ebe727a9`.

## Core record 0118

The core tracks endpoint doorbells to detect stale Stopped contexts,
bounds Stop Endpoint and Set TR Dequeue retries, and confines eligible
dequeue refusal recovery to the affected device. Windows xHCI WDM
clears the renamed `EndpointDeqRefused` and `EndpointDeqCycled`
fields at start. Its arrival evidence records those field names.

The host contract, settings table and service signatures are
unchanged. The core adapter takes the clock resolution from the
existing start field and uses the existing sleep and clock services.
The xHCI WDM build already stages `xhci_stopstate.h` with the other
core xHCI headers. The header is internal to the xHCI core. The EHCI
staging list and the Own storage VxD require no changes. The core's
permitted adaptations describe changes to the core's own arrivals.

## Host readings

One focused Windows host run used MSVC 6.0 for x86 and WDK 7.1 for
amd64. The runner exited 0. All 12 legs reported zero failures and
none was skipped.

| Suite | Checks |
|---|---:|
| `test_ehci` (x86 and amd64) | 98,485,965 each |
| `test_hcddrain` | 248 |
| `test_msbv_abort` | 163 |
| `test_xhci_start`, `test_xhci_start_qemu` | 410, 418 |
| `test_perf`, `test_hcdmap`, `test_isofill` | 99, 3,164, 114 |
| `test_xhci_work` (x86 and amd64), `test_xhci_work_free` (amd64) | 318, 412, 408 |

No full build or guest readings were performed.

Both arrival checks exited 0. The manifest refresh checked 326 rows
across 14 manifests and updated the row for `rdcu_hcd_ctl.c`. The
arrival evidence check found no differences in 423 Windows Git objects.
