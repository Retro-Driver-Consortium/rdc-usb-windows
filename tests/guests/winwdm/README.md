# Older NT conversion observation

`ntconvert.py` runs design record [0106](../../../docs/design/0106-older-nt-conversion-observation.md)
on installed FAT16 Windows NT 4.0 and NT 3.51 IDE guests. It copies the
base disk, installs the inventory-capable WDMHOST and rdcuxhci for system
start on the copy, and puts the package, disk identity probe and HOSTCTL
on the copy. QEMU's default USB controller is disabled and a single
qemu-xhci is added at 00:05.0.

The floppy batch records the DOS links and partition data, HOSTCTL's
version 1 machine inventory and tree, and the converter's
`/convert /list` result. The rig matches the disk identity against the base
MBR. It requires the xHCI inventory row to name a started rdcuxhci PCI
function with the same node and vendor/device ID in the tree. Node 0 is
valid. The rig checks debugcon for host and driver startup, and requires
the converter to refuse the IDE disk with its own inventory skipped.

## Self-tests

From the repository root, with Python 3 and an existing writable scratch
directory:

```
python -B tests/guests/winwdm/selftest.py --work <scratch>
python -B tests/guests/winwdm/ntsysusb.py selftest --work <scratch>/ntsysusb
```

The observation self-test checks the exact NT 4.0 inventory, tree and
debugcon data and exercises refusals with modified copies. The tree
fixture uses CRLF in the repository. The replay restores the extra CR
that HOSTCTL stdout emitted before each CRLF. It uses the NT 4.0
controller capture for both offline leg paths and uses each system's
disk identity and converter refusal capture. The replay uses a small
MBR fixture for each disk, reads back the generated floppy, and replaces
guest startup and guest disk preparation with test doubles. A separate
case runs the observation host install on synthetic NT 3.51 and NT 4.0
FAT16 disks and reads back both driver images, both FATs and the hive.
It checks the default control set for WDMHOST Start=1, the image paths
and the rdcuxhci hardware IDs, and checks that atapi, Scsidisk and Atdisk stay at Start=0.
The `ntsysusb.py` suite runs the FAT16 and SYSTEM hive helper tests
for NT 3.5, NT 3.51 and NT 4.0 disk preparation.

The helper sources `ntboot.py`, `ntsysusb.py` and `ntusbrig.py` are the
Retro Driver Consortium copies used by the observation stage.
`ntconvert.py` uses this repository's `tests/guests/nt/ntvm.py` and
`floppy.py` through the tree passed as `--windows`.

## Queue inputs

Provide the installed FAT16 base, an RDC package with BOOT/CONVERT
and SHA256.TXT, `RDCUID.EXE` built from `guest/rdcuid.c` for x86
NT 3.51 and 4.0, and a separate SHA256.TXT-verified observation host directory
containing WDMHOST.SYS, HOSTCTL.EXE and RDCUXHCI.SYS. The observation
WDMHOST and HOSTCTL are from rdc-winwdm commit
`f26463a0fcae8f021ff264687a133a4dc6df2a03`. Keep the BOOT package's
WDMHOST pin in place. Stage this directory and the two NT helpers on
both queue machines. Prepare the floppy in an existing media directory:

```
python -B tests/guests/winwdm/ntconvert.py --windows . --media <media> --make-floppy
```

Submit the leg through the guest queue. The launcher passes
`--system nt40` or `--system nt351`, `--controller xhci`,
`--base`, `--pkg`, `--probe`, `--host`, `--windows`, `--media`,
`--qemu`, `--run` and the queue-assigned `--port`. The run directory
holds `result.json`, the converter and probe outputs, and the startup logs.

The [test record](../../../docs/testing/older-nt-conversion-observation.md)
identifies the saved artifacts for the two guest readings.
