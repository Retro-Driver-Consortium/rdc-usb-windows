# 0191 - Uninstall stale SCSI disk entries

Status: Agreed (maintainers), taken under the overnight rule.

## Defect and scope

On Windows 98 SE and ME in Map mode, IOS can retain a disk instance
under `HKLM\Enum\SCSI` after the disk is detached. RDCUINST asks RDCUDI
to remove the instance. RDCUDI reports `FOUND 0` and `RESULT not-found`,
which RDCUINST maps to `INST_DI_OUT_ABSENT`. RDCUINST still finds the
registry entry, keeps the Add/Remove Programs entry for a retry, and
exits 4.

The emulator readings are Windows ME only. The detached Map-mode
uninstall reading is in
`E:/rdc-usb-scratch/uasmap/r4c/uasmap-r4/uasmap-r4.uasmap.me-map-uninstall/me/helper-map-uninstall-detached.timed.tsv`,
lines 1411-1496.

The xHCI98 analogy is limited to the 9x installer check at
`D:/OneDrive/git-projects/xhci98/xhciinst/inst_eng.c:29585`. It accepts
`INST_DI_OUT_ABSENT` as a helper outcome while still requiring
`enum9x_exists(id) == 0`. The xHCI98 check was read-only.

## Scope correction

The stale `Enum\SCSI` fallback applies only in Map mode, where a live
`RDCUUAS\DISK` mapper child has an `Enum\SCSI` descendant on
`USBMPHLP.PDR`. Own-IOS, the shipped default, registers the UAS disk
under `Enum\ESDI` beneath `RDCUUAS\IOSDISK` and has no `Enum\SCSI`
descendant.

This scope correction narrows the record to what the evidence shows and
makes no new decision.

The detached own-IOS uninstall and the mapper binding check after the
setting was written used the package built from Windows commit
`f437e60aa` with function-driver pin `77914edf`. The Map-mode
stale-instance reading cited above used the earlier mapper-enabled
function-driver candidate package (SHA-256 prefix `d3cc2bb9`).

In the detached own-IOS uninstall, the Enum keys for the USB function
and `RDCUUAS\IOSDISK` instances went from present to absent.
`CM_Locate_DevNodeA` returned `CR_NO_SUCH_DEVNODE` (13) for those two
instances both before and after the registry removal. The UAS disk
was under `Enum\ESDI`, so there was no SCSI disk instance to locate.
RDCUINST exited 3 without logging `removed (stale entry)`.
See
`E:/rdc-usb-scratch/uasmap/r10fc/uasmap-r10f/uasmap-r10f.uasmap.me-map-uninstall-fixun-own-r1/me/helper-map-uninstall-detached-retry.timed.tsv`,
line 2067 for the disk, lines 2244-2245 and 2675-2676 for the `NODE`
checks, and lines 2267-2673 for `UNIN.LOG`.

Record [0142](0142-uas-windows-map-mode-selection.md) defers the Map
mode installer switch in 0.1.2.0. After the mapper setting was written,
the live child stayed `RDCUUAS\IOSDISK` on `RDCUASIO.PDR`. The shipped
0.1.2.0 package logged no
`rdcuasfd: mapper mode, RdcUsbUasMapper 1 (hardware key)` line.
The `uninstall-detached` phase records the binding in `binding`
and `MAPPER-NOT-BOUND` in `fixun.reason` in
`E:/rdc-usb-scratch/uasmap/r16fc/uasmap-r16f/uasmap-r16f.uasmap.me-map-uninstall-fixun-mapper-r1/result.json`.
The stale SCSI path is unreachable in the shipped 0.1.2.0 package.

## Decision

Share the fallback between `un9x_remove` and the ranked removals in
`remove_9x_devnodes`. Use it only for a package-owned SCSI instance
already selected by the caller.
The instance must be under the mapper's `RDCUUAS\DISK` child.
Require a 9x path, an absent helper outcome, a readable Enum entry
that still exists, and an explicit `INST_CR_NO_SUCH_DEVNODE` from
`CM_Locate_DevNodeA`.
A missing Locate entry point, a different result, or an unreadable
Enum entry leaves the existing removal checks in charge. NT continues
to use its own removal path.

Use the 9x `RegDeleteKeyA` to delete the instance and its subkeys.
Delete its SCSI device parent only after reading a zero subkey count.
Require a fresh Enum read to confirm the instance is gone before
reporting `removed (stale entry)` and recording a change. Preserve the
existing removal failure when deletion or instance verification fails.

## Verification

The installer host suite checks the absent, existing, no-devnode
decision and rejects its inverse cases. The tests must fail with the
decision forced to always drop and with it forced to never drop.

Guest proof of the fallback is still open and requires a
Map-mode-enabled build. In a Windows ME emulator, confirm the live
mapper binding and its `Enum\SCSI` descendant, then detach the disk
and uninstall. Check for `removed (stale entry)` in the log,
disappearance of the stale Enum key, preservation of any SCSI
sibling, and completion without the stale entry causing exit 4.
