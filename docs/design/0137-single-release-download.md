# 0137 One Windows release download

From 0.1.2.0 each Windows release has one download,
rdc-usb-windows-<version>.zip, with readme.txt at the root (maintainers).
It carries the controller and function-driver payload of the base download.
The 0.1.2.0 download carries no EXTDRV\ folder, so Setup has no
external drivers to offer from it. At the time of the packaging decision,
Setup could still offer external drivers from a validated EXTDRV\ folder.
Decisions about external packages installed by a previous release
belong to the installer.

## Setup in 0.1.2.0

External drivers removed in 0.1.2.0 (maintainers). Setup ignores vendor
folders in the extracted download. Upgrade keeps external drivers
installed through earlier Setup, including their publication and
uninstall records. Explicit uninstall uses those records to remove
owned files, DevicePath entries and NT publications. Missing, changed
or in-use evidence is handled by the existing ownership checks.

The parser refuses /ext, /noext, /drv:<kind>/<chip> and
/nodrv:<kind>/<chip>. Function-driver choices and their DevicePath
entries are governed by record 0002, section 9.11.

Exercise 98 SE and NT upgrade and uninstall with old receipts, and
check that a foreign or changed file survives uninstall. Verify that
the installer builds and its tests run with and without the former
packaging inputs.

## Earlier packaging-only guidance

Draft wording for the maintainers, superseded by the Setup decision
above. If you need one of those drivers, install it by hand from its folder under EXTDRV\ in your 0.1.1.0
external download, or get it from its maker. Do not run 0.1.1.0 Setup
over 0.1.2.0. It is an older release and skips drivers newer than its
own. With `/force` it would put back older drivers. Do not copy `EXTDRV\`
into the extracted 0.1.2.0 folder. Setup would offer the 0.1.1.0 external
drivers from it.

Build, candidate and cut scripts use no external checkout, pin or hash
inventory. Keep the external pin, table and checker as installer host test
inputs until those tests stop using them. The release checks reject EXTDRV
in the payload, archive and manifest, and an additional external archive
or its checksum sidecar. Release cuts reject the current version's
retired download name in the cut readme. Published readmes are checked
with their historical external download labels allowed.

Keep the published 0.1.1.0 release records and files. Comparisons with a
previous release use its base snapshot inventory. The cut still checks the
native outputs and archives for imports, paths, keys, provenance, dates,
hashes and signatures as applicable.

Exercise the build package checker, archive verifier, release audit and
readme validation with mixed-case EXTDRV paths and retired download names.
Check that the archive verifier rejects a stray external checksum sidecar,
that the base ZIP check catches missing, extra, duplicate, renamed and
changed entries and corrupted sums, and that the tracked 0.1.1.0 release
readme still passes its check. Check that repack writes the single release
archive and its hash sidecar and that retired arguments are rejected.

## Windows 98 SE and ME offer check

Package assembly and the release cut check the staged function-driver
offers (maintainers). Setup flattens the selected ordinary offers into
`USBDRV\98-ME` as described in record 0002, section 9.11. Check every
direct file in `USBDRV\<kind>\98-me` and `USBDRV\test\<offer>\98-me`.
Include the Realtek storage offer in the package check even though Setup
stages it separately. Skip README files as Setup does. The basic
top-level `98-me` family supplies the install root separately.

Reject duplicate basenames without regard to case or contents. Setup
rejects a collision before any shared offer is copied. To catch
non-98 variants, require i386 (0x014C) for every PE image and a
`$Chicago$` or `$Windows 95$` signature in each INF's `[Version]`
section. The package also uses i386 PE images and INFs across Windows
families, so matching bytes in an NT folder are allowed. Package
inventory checks cover declared paths and pinned function-driver
bytes. The installer build checks its source table and the archive
checks compare the zip with the checked staging tree.

Test a mixed-case duplicate, an amd64 image, an NT-only INF and a
clean offer set. Run the check against the staged release payload.

The release cut requires at least one counted offer file.
Package assembly and download checks require one when the pinned
function-driver inventory lists a counted offer. This uses the expected
inventory so an empty staged tree cannot waive the check. The standalone
checker accepts zero offers by default for development trees and
fixtures. With -RequireOffers it names the offers folder and exits 1
on zero counted files.

Check that an empty root fails with -RequireOffers and passes without
it, that README files alone do not satisfy the requirement, and that a
populated staged release passes.
