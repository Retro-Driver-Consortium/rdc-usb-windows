# QEMU kept-child fault injection

Design record 0229. Directed test-flavour work.

The Windows 8.1 x64 guest reading in [testing record 0228](../testing/cm81-w81-kept-child.md)
reached inline destruction. The queued release and work-item allocation
refusal need separate stimuli.

On amd64 with XHCI_FLAVOUR_QEMU, DriverEntry reads two machine-wide
REG_DWORD values under Services\RdcUsb once when CmKeptOn is selected.
Both default to zero. A nonzero RdcUsbCmQemuForceQueuedRelease converts
a DESTROY decision to QUEUE in cmKeptLast. Other decisions stand.
RdcUsbCmQemuFailWorkItemAlloc supplies one driver-wide count. The
registration lock serializes consumption across parents. The first kept
children created while the log domain is available, after the connection
manager starts, spend the count. In the Windows 8.1 x64 guest reading these
are the plugged enclosure's children. Boot-time creations before the log
domain exists always proceed to allocation. A creation that spends the
count takes the existing NULL allocation path before attachment without
calling IoAllocateWorkItem. The release flavour and other architectures
keep the existing paths.

Before each work-item allocation decision, cm.kept.switch carries the
force-queue flag in bit 31 and the low 16 bits of the refusal count before
this attempt consumes it. Bits 16 through 30 are zero. It uses the chain's
log domain, or the image's port-0xE9 log if no domain has registered yet.

The host runner checks the source guards and runs the extracted last-release,
worker, destroy and child-create bodies. The queue test checks the exact
order of the notes and work-item and device disposal, including a worker
that runs before submission returns. The allocation test requests two
refusals and checks that creations without a log domain leave the count
intact. The next two creations with a domain emit cm.kept.allocfail and
skip allocation and attachment. The third proceeds with allocation and
attachment once the count is exhausted. The test checks the switch note
value on both logging paths. The guest reading is separate.
