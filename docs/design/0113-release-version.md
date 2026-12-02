# 0113 - Release 1 version stamping

Status: Agreed by the maintainers in the release 1 version decision.

The maintainers selected 0.1.1.0 for Windows release 1, superseding the
unpublished Windows 0.1.0.0 candidate. The package pins function-driver
release 0.1.1.0, whose INFs carry DriverVer=11/30/2026,0.1.1.0.

The Windows release has one version source, src/include/rdcu_version.h.
The build reads it for its INF and application assembly identities. File
resources, program text, driver reports and the VxD device descriptor
take it through the header. The VxD descriptor carries its major and
minor components in two byte fields. The legacy compatibility shim,
outside the scope of release 1, keeps major zero so Windows' own usbd.sys
sorts above it (question 685). Its other components come from the Windows
version header, giving the shim version 0.1.1.0 for this release.
Setup compares the four version parts in order. At the same major and
minor, the patch increase makes 0.1.1.0 newer than the 0.1.0.0 shim.
Future versions must keep the shim version monotonic even when the
Windows release major changes, because the shim's major stays zero.
Setup keeps an installed RDC shim whose version equals the package's
version. Rebuilding a shim at the same release version leaves that
version comparison equal.

The default DriverVer date is the local build date, taken once by the
top-level build. RDCU_DRIVERVER_DATE can supply an explicit cut date.
Packaging uses the staged host INF's date for Windows-owned INFs and
INX files. The maintainers decided that function-driver-owned INFs must
match the pinned function-driver release byte for byte, including their
DriverVer date and version and their comments. The package copies the
selected FD payload from the pin's flat releases/ tree, including the
pre-signed x64 UAS driver, catalog and certificate. The separate class
build checks source and imports. Windows owns the webcam INF even
though it is staged alongside the function-driver image under USBDRV.
Standalone release packaging checks the Windows date against
RDCU_DRIVERVER_DATE. When
packaging a build from an earlier day, set RDCU_DRIVERVER_DATE to the
build's cut date. Protocol versions and historical test
inputs keep their own meanings.

The normal build checks the version header, resource fields, INF and
manifest templates, and the source consumers of the release version.
Package checks compare each staged function-driver file against the
release hash recorded for its package path. The default staged DriverVer
scan requires the recorded function-driver commit to match the release
inventory pin before checking package INF hashes. The source and explicit
path scans retain their date checks. Fixtures check a matching copy,
changes to the date, version and other bytes, absent files and a different
committed pin. Build with the existing toolchains and read the resulting
metadata.

## Installer image upgrades in 0.1.1.0

The maintainers decided to close the upgrade gaps in 0.1.1.0. On Vista
through 10, Setup checks the installed image against the package for
present devices bound to RDC's service and INF. A verified difference
requests a reinstall in either front end. If the store holds different
files behind the same INF, the existing restage journal, movability
checks and staged-media verification govern replacement. Otherwise Setup
can reuse or stage the current INF and reinstall from it. The signed
amd64 UAS set is staged and verified with its catalog. The existing
component, version, ownership, takeover and restart rules apply.

EHCI is offered on 98 SE, Me and eligible 32-bit 2000 and XP. Its
already-owned controller can have a same-version image that the normal
device reinstall leaves in place. Compare the bytes and queue the 9x
replacement through WININIT or use the NT image replacement routine.
Use the normal device install for a new controller.

Automatic restage keeps a newer live image and keeps a versionless UAS
image whose bytes Setup cannot recognise from the media or its ownership
records. Ownership of a device's INF proves only the binding. A helper
marked for deletion contributes no automatic restage request. The plan
describes automatic replacement only after checking that the store can
be moved and that a reinstall can run. If automatic staging cannot verify
a store it did not remove, leave that INF's devices and continue staging
the other INFs. A removal with a journal still requires verified recovery.
The raw stale-file checks defer to the store for a planned owned reinstall
or a successful install call, subject to the existing trap and failure
guards.

On 2000 and XP the EHCI plan and summary name a same-version image
replacement. Reuse a queued replacement when its source has the package
bytes and the pending list leaves it as the final operation on the target.
On 98 SE and Me an unread byte comparison leaves the ordinary device
install available, as does an unrelated or unreadable rename entry for an
already matching image. A verified mismatch still requires a safe queue.

See [record 0159](0159-vista-10-upgrade-automation.md) for the enabled
Vista through 10 routes and verification in 0.1.2.0.

Host fixtures check matching, different and unavailable images, INF
ownership, the plan recheck, the UAS catalog and the legacy EHCI
replacement and restart paths.
