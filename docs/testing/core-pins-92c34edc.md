# Windows core pins at 92c34edc

Both Windows core pins select rdc-usb-core 0.2.1.0, commit
`92c34edc3488667e4bc47a3d34901dea69801863`, host contract 0.45.
The [preceding pin record](core-pins-227085d9.md) covers the xHCI
dequeue recovery of core record 0118.

## Core record 0120

A poll during a cancel no longer reports the cancelled transfer as
finished: isochronous transfers on EHCI, UHCI and OHCI, and control
transfers on EHCI, the ones the driver cancels at a timeout included.
A transfer that finished before the cancel keeps its status and count.
The changes are in `hcehci.c`, `hcuhci.c` and `hcohci.c`.

The host contract, settings table, service signatures and xHCI files are
unchanged. No file of the Windows drivers changes. The manifest refresh
read 326 rows across 14 manifests and updated none, and no
permitted-difference row changes. The arrival evidence check found no
differences in 423 Windows Git objects.

## Host readings

The Windows host suites used MSVC 6.0 for x86 and WDK 7.1 for amd64.
Every leg reported zero failures and none was skipped.

| Suite | Checks |
|---|---:|
| `test_ehci` (x86 and amd64) | 98,485,965 each |
| `test_ehciiso`, `test_ehcipci`, `test_ehcistage` | 20,877, 689, 298 |
| `test_usbd` (x86, amd64), `test_usbdx` | 33,165, 31,123, 79 |
| `test_hcddrain`, `test_hcdmap`, `test_hcdperf`, `test_perf` | 248, 3,164, 209, 99 |
| `test_msbv_abort`, `test_isofill`, `test_platxhci` | 163, 114, 56 |
| `test_xhci_start`, `test_xhci_start_qemu`, `test_xhci_keepbot` | 410, 418, 9 |
| `test_xhci_suspbridge` (x86, amd64) | 446, 485 |
| `test_xhci_work` (x86, amd64), `test_xhci_work_free` (amd64) | 318, 412, 408 |
| `test_xhci_fdo_work` (x86, amd64) | 36, 91 |
| `test_hcd_clientstate` (x86 and amd64) | 3,259 each |

These suites cover the Windows side of the cores. The three changed core
files are exercised by rdc-usb-core's own `test_ehci_ct`, `test_uhci_ct`
and `test_ohci_ct`. No full build or guest reading was made.
