# Windows core pins at ebe727a9

Both core pins name rdc-usb-core 0.2.1.0, commit
`ebe727a99165f98306803fa16d50a8b4b369c5d2`, host contract 0.45.
The Own storage VxD uses the xHCI WDM pin.

## Start tables and queue policy

Core record 0063, section 15, adds `RDCU_SET_ISO_QUEUE_MS`
(`RdcUsbIsoQueueMs`) at index 9. Each Windows start supplies ten indexed
entries with settings table version 5. xHCI WDM's `hcdStartContract`
initializes every row as absent with value 0 and only overrides the
Extended TBC row. EHCI WDM's start settings have no registry mapping
for slot 9 and supply the compiled default. The Own storage VxD fills
slot 9 from the compiled default and only marks the maximum PCI bus
row found. Entry 9 reaches every controller start as ABSENT with value 0.

Windows keeps the existing isochronous queue capacities and has no
registry read for this setting. OHCI keeps its default 63-packet grant.
xHCI WDM keeps its event segment selection and ERDP handling. The deep
queue allocation, event budget and restore path are core behaviour
for hosts that opt in. The xHCI WDM stage already picks up the new
`xhci_adapt_work.h` from the core's xHCI directory.

Core record 0117's queued bulk and interrupt transfer requirements
continue to be covered by the serialized Windows request paths
described in [design record 0277](../design/0277-windows-core-contract-043.md).
That record is unchanged in the core pin range. The core's release and
test notes, arrival evidence and permitted adaptations describe its
own changes. The DOS unit inventory adds the new header. The core diff
from `49396dba` has no further Windows integration requirement.

## Host readings

One focused Windows host run used the pinned core with the local
MSVC 6.0 x86 and WDK 7.1 amd64 toolchains. The runner exited 0.
Each leg reported zero failures and none was skipped.

| Suite | Checks |
|---|---:|
| `test_ehci` (x86 and amd64) | 98,485,965 each |
| `test_hcddrain` | 248 |
| `test_msbv_abort` | 163 |
| `test_xhci_start`, `test_xhci_start_qemu` | 410, 418 |
| `test_perf`, `test_hcdmap`, `test_isofill` | 99, 3,164, 114 |
| `test_xhci_work` (x86 and amd64), `test_xhci_work_free` (amd64) | 318, 412, 408 |

The new queue-row assertion raises the `test_msbv_abort` result from
162 to 163. This was a host run without a full build or guest readings.

The text, lists, settings, draft markers, arrival evidence, arrival
SHA-256 and generated settings reference checks all exited 0. The
arrival refresh checked 326 rows across 14 manifests with no updates.
