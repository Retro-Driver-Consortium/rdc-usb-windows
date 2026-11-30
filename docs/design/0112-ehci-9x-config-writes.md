# 0112. EHCI PCI configuration writes on Windows 98 SE and Me

Status: Proposed. The live NTKERN completion and S5 readings are open.
Roadmap: 18.6 and 18.6-R.

## What it was written from

On Windows 98 SE and Me the HAL's HalSetBusDataByOffset entry returns
STATUS_NOT_IMPLEMENTED without writing. NTKERN.VXD's PCI configuration
branches (LE object 6, 1827h on 98 SE and 177Ah on Me) call the CONFIGMG
enumerator with SET_DEVICE_INFO. They leave IoStatus.Information as set by
the caller and can return success without the enumerator's result.

- Windows 98 SE NTKERN.VXD, SHA-256
  fc635ee394f3bde5823c6b900e5ca4739a3f326b8fa611beb9122a0fc54e672e.
- Windows Me NTKERN.VXD, SHA-256
  ab2d01dd05f9dbd3c09970c4b69702826701c166684a53b72f221ee19a66b950.
- The PCI PDO request and the early Win9x wait return are described by
  the xHCI host in src/wdm/rdcu_hcd_svc.c at
  e9b7d5c5cf6cd61cea862bbe9934d91923fc0876.
- rdc-usb-core record 0086 defines the use of RDCU_E_PCI_UNCOUNTED.

## Request and completion

The EHCI host sends its own writes through IRP_MN_WRITE_CONFIG to its
PCI PDO on VMM. Release 1 uses this route on Windows 98 SE and Me.
The route also applies on other VMM versions where the driver is used,
outside this release's reading. NT and companion controllers keep the
HAL write path. Reads use the HAL on all systems.

Ownership, D0 header repair and the removal bus-master fence share this
route. A reported zero count differs from an omitted count. The core verifies
uncounted writes as its record 0086 describes. Header repair and the fence
check the resulting header. The fence refuses a proof when the config
write is busy or times out, even if a read would report the function gone.
If the first read reports it gone, a pending PDO write also prevents
a proof.

Each pending write has a 100 ms wait budget, measured on the driver's
monotonic clock. An early unsatisfied Win9x wait yields before retrying
for the remaining time. Start, resume and hand-back can release the work
gate when the budget expires. The core's separate HCRESET stall bound
is 250 ms. The timeout covers the pending wait after PDO dispatch.

A timeout leaves the IRP and its copied nonpaged buffer with the PDO
until completion. A reference for each of the caller and the completion
keeps the request alive, with device references and the driver's unload
drain protecting the callback. A second write for the FDO fails while
the first remains pending. A permanently outstanding request therefore
retains one request. A timeout disables driver unload for the rest of
the boot so that a late completion can always return into the image and
a stuck PDO cannot block the unload drain. The work gate and the power
path can proceed.

## Order of work and open reading

Pin the EHCI build to contract 0.37 or later. The host suite exercises the
real routing and completion with a fake PDO, including a timed-out write
that completes after the caller returns, and gone reads with and without
a write pending. Record live PDO completion, ownership and hand-back before
D3 on Windows 98 SE and Me under 18.6-R. For a write with a visible
register effect, record whether the PDO reported zero bytes or left the
count unset. Check whether the wait on a pending write can return
STATUS_TIMEOUT before the monotonic deadline. Check whether the forced
BIOS Owned clear is confirmed if the fallback runs. Confirm that NTKERN keeps the
driver image loaded and the referenced FDO extension valid while the PDO
write is pending across removal.
