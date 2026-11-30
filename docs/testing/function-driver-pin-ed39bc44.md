# Function-driver pin ed39bc44

The Windows 0.1.1.0 package pins rdc-usb-function-drivers 0.1.1.0 at
`ed39bc441930a9c79db48326c42ab758d42fb8ec`. The [previous pin](function-driver-pin-6899f6f6.md)
has the same release file set. The rebuilt files carry version resources,
including the sound driver subtype for audio, MIDI and the UAC1 test
driver. The pinned INFs retain DriverVer=11/30/2026,0.1.1.0.

The FD pin's `releases/MANIFEST.md` records the payload hashes and sizes.
The FD ZIP, `rdc-usb-function-drivers-0.1.1.0.zip` from that repository's
releases page, has SHA-256
`4852042e2f80a080efc0c4b62b5c39730dfc80b232f368cadd1c12f42c515ba1`.
The Windows [package inventory](../../scripts/class-release-files.sha256)
maps the pinned files to their package destinations, including the one
shared certificate at `USBDRV/rdc-usb-function-drivers.cer`.

## Host reading

All 56 package paths in the inventory matched the SHA-256 and size
from the manifest when read from pinned Git blobs. They map to 54
distinct release files. The 29 INF entries retained the pinned bytes.
