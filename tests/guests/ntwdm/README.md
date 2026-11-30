# The test driver on the older systems

`wdmold.py` takes task 25.4's first reading through rdc-winwdm, using
`run_wwusbd.py`'s guest, NT logon, floppy and overlay helpers and
`run_oldinf.py`'s Windows 95 host registration. It needs Python 3's standard
library and the neighbouring `nt` and `winwdm-usbd` folders. It does not
compile anything. Example, with caller-supplied paths:

```
python tests/guests/ntwdm/wdmold.py --system nt31 --base BASE --pkg PACKAGE --run NEW_FOLDER --qemu QEMU --port PORT
```

Systems: `nt31`, `nt35`, `nt351`, `nt40`, `w95rtm`, `w95osr2`, `w95supp`.
Windows 95 also needs `--boot DOS_BOOT_IMAGE`. The package has
`RDCUWTST.SYS`, `RDCUWCTL.EXE`, `WDMHOST.SYS`, `HOSTCTL.EXE` and
`WINWDM.386`, named in upper case. The boot image and installed base are
only read. An existing run folder is refused. The overlay remains in the
run folder for diagnosis. There are no passwords in the rig: its NT logon
is the existing rigs' Administrator account with an empty password.

The same test image is used everywhere. Its imports are checked against
`scripts/imports/rdcuwtst.sys-x86.allow` before starting the guest. Its
SHA-256, host binaries' hashes, imports and base hash are in `inputs.json`.
Its log is written byte for byte through port 0xE9 to `debugcon-bN.log`.
On NT the `log` command also reads it through its user-mode device control.
On Windows 95, optional `GATETEST.EXE` uses the gateway built into
WINWDM.386 (rdc-winwdm record 0029 and `docs/using/vmm-gateway.md`).
The existing WDMKIT registration installs that host; there is no separate
gateway driver. GATETEST opens WDMKIT, binds RdcuWtst0, reads control
00222400 with 16384 output bytes, and closes. The checker decodes its hex
reply only after validating the bound handle, control and byte count.
Without that client, user-mode reads are NOT READ with a reason and a
separate strict step reads the driver's debugcon stream.
`RDCUWCTL`'s retired-shim `plug`, `unplug`, `slog` and `state` commands
are never used.

The machine is the older INF rig's system-specific NT machine, or its
Pentium Windows 95 machine, with one `pci-testdev` at PCI slot 7. The test
driver touches no hardware. Matching this PCI function replaces the
retired shim's synthetic root enumerator. On NT, `HOSTCTL install` records
that hardware ID explicitly and `HOSTCTL boot` selects system start.
Only the test driver is registered, so its host node is 0. On Windows 95,
the DOS preparation installs WINWDM.386 and the test image and seeds the
PCI devnode and class key in the layout the neighbouring rig uses. The
disk's own DOS imports these entries before Windows loads. Its loader is
`*WDMKIT`; the USB supplement's NTKERN is never selected for this device.
This preparation does not exercise either system's INF wizard. The test
INF's root hardware ID, device properties and registry path consequently
differ from the Windows 98 reference; the driver image is unchanged.

Four starts share one fresh overlay:

1. Install and start; read the log; orderly removal; last-device unload
   observed separately; start again where supported; shutdown.
2. Start with the system; read the log; refuse a query-remove and require
   cancellation with the device kept; clear refusal. Record removal without
   query as NOT READ: neither HOSTCTL's PCI control nor GATETEST offers it.
   Shutdown.
3. Start with the system; read the log; request a restart and require its
   reboot exit as well as the test driver's S5 request.
4. Start again after that restart; read the log; shutdown.

NT removal uses `HOSTCTL eject 0`, re-add uses `HOSTCTL restart 0` on the
removed node. Windows 95 uses `GATETEST remove` with the PCI instance:
WK_GATE_REMOVE asks CONFIGMG for safe removal. Refusal is set and cleared
through control 00222404 with little-endian ULONG 1 and 0. The checker
requires the gateway's removal reply and the driver's request sequence.
Windows 95 has no CFGMGR32.DLL. RDCUDI's SETUPX DIF_REMOVE job has no
no-query option, so removal without query is NOT READ. GATETEST also has
no reenumeration command: re-add within b1 is NOT READ, and the next
system start is checked separately. The b1 shutdown still requires the
driver's S5 request; an absent request after removal remains a failed
reading. Without GATETEST, removal steps are NOT READ with reasons.
Every command has a batch on the floppy, a distinct completion marker and
an output file. Markers are cleared between starts only while QEMU is
closed. A missing marker fails the step and ends that boot's attempt; cleanup
closes QEMU and the next scheduled start is still attempted. Other failed
checks retain their evidence while the remaining steps continue.
NT command exits use IF ERRORLEVEL (also on NT 3.x). On Windows 95 the
driver's requests and the command's output establish what happened. Shutdown requires an S5
request, and retains the final screen. A forced end of QEMU is cleanup,
not evidence of a shutdown or restart.

`steps.json` retains the debug lines for each step, command output and
completion evidence. `checkold.py NEW_FOLDER` prints one PASS/FAIL per
step and the request sequence. An unsupported step prints PASS with an
explicit NOT READ explanation, meaning the capability was accounted for,
not that removal was read. Initial starts also print the SE/FE reference
order from `docs/testing/ntwdm-win98-reference.md` and a comparison. A
difference is retained for interpretation rather than rejected as a bad
driver. Raw logs keep statuses, resource fields, IRQL, power actions and
self-test answers for request-for-request comparison. To print a saved
reference's sequence use `checkold.py LOG --reference`.

Record 0013 section 13: this covers the start portion of item 1, item 2's
load/add/start and comparison, item 3's log device control, item 4's
removal paths where available, and item 6's shutdown and restart. The
host starts with the registered test device; a host-only boot of item 1
is not attempted. Pool accounting and image freeing are not inferred
from an unload line. Items 5, 7, 8 and 9, malformed images, multiple
processors and power-request stress are outside this first reading.
No roadmap reading is closed merely by creating this rig.
