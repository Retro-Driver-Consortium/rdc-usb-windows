# 0144 - UAS build paths and image set

**Status: Agreed** (maintainers).

rdc-usb-function-drivers moved UAS from the class set to the basic set at
`4c872cba` (maintainers). The four files in that set are `rdcuas.sys`,
`rdcuas.inf`, `rdcuasio.pdr` and `rdcuasio.inf`.

Windows builds UAS under `obj\basic\uas` and stages it under
`out\basic\uas` (maintainers). The build reads the UAS source directory
from the pinned tree, checking `src/basic/uas` first and falling back to
`src/class/uas` for older pins. The package reads the new staging path
when using local UAS build outputs and keeps its `USBDRV\uas` layout.
The Windows import check reads the UAS lists from `out\basic\uas`
for built and packaged copies. The current function-driver pin, pinned
release payload handling, installer UAS selection and other build folders
stay as they are.

Check both source layouts with pinned fixtures. Use the package fixtures
to verify the new staging path, the UAS set label and the existing
`USBDRV\uas` paths. Verify the x86 and amd64 import list lookup.
Run the build-check self-tests, boot-package tests, host route tests, and
text and lists checks.
