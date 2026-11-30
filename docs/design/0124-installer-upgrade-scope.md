# 0124. Installer upgrades in 0.1.1.0

Status: release scope decided by the maintainers.

## Driver-store and image upgrades

On Windows Vista through 10, the driver-store trap advises an explicit
INSTALL.BAT /restage. The switch retains the driver-store replacement
and device reinstall route, which requires all bound devices to be
plugged in. The automatic driver-store route is deferred to 0.1.2.0.

In ordinary Setup, the installed-image check continues to replace
eligible same-version core and helper images and the outdated UAS image,
as in 0.1.0.0. A stale UAS image must match the package or have a
verified replacement queued before Setup commits the new selection.
If the old image remains on Vista through 10, Setup keeps the selection
and advises /restage.

The generic NT release-row image apply is deferred on those systems.
Setup publishes the media and advises Device Manager Update Driver for
a verified binding whose installed image is older than the package
image. The advice is also shown in /list. Setup reports when it cannot
verify whether the installed image needs an update. Gamepad keeps its earlier
per-device SetupAPI reinstall. Windows 2000, XP, 98 SE and Me retain
their image upgrade routes.

UAS x64 files retain the function-driver signature and Setup adds the
shared certificate when installing the pinned UAS x64 set or a
selected FD-signed x64 offer. On XP x64 an OEM device still using an
affected service keeps the certificate because Setup cannot query the
registered catalog there. The storage WININIT fallback remains
available. The uninstall preview keeps the storage selection and its
files together while a WININIT replacement remains.

## INF-only binding refresh

On NT, Setup refreshes a present device only after proving its existing
INF belongs to the row through the original INF name, a known release
digest, or an installer-owned staging receipt. It records the selected
copy before running the per-instance install. It preserves newer bindings. An old OEM copy
still referenced by a device stays recorded and can be retired when
its last reference goes away. This includes absent devices and bindings
that cannot yet be verified after an install requiring restart.
New legacy CLASS staging receipts use the row's transaction journal.
The older CLASS receipt remains while devices use its copy. Recovery
of a completed selection keeps the older receipts for the next run.

On 98 SE and Me, Setup preserves newer bindings, verifies the local
offer and records all affected instances before the first helper
install can change the shared INF. It keeps retry receipts through
failed or restart-dependent installs. Readback after a successful
install clears the receipt. Deselection or uninstall clears receipts
after successful withdrawal.

## Verification

Host fixtures exercise the Vista fallback and older-system apply
routes, matching queued UAS replacements and true deletions, old OEM
copies retained while referenced, and INF refresh retries. The 98-up
installer build and release download checks cover package integration.
