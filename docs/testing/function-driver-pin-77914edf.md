# Function-driver pin 77914edf

The Windows package pins rdc-usb-function-drivers at
`77914edfee8af17e9bb91f8502647b145bd1f4f6`, the head of its 0.1.2.0
branch at the pin move. Its `releases/` tree, including
`releases/MANIFEST.md`, is byte for byte the same as at the
[previous pin](function-driver-pin-ed39bc44.md). The source pin advances
and the packaged function-driver release remains 0.1.1.0 with
`DriverVer=11/30/2026,0.1.1.0`. The source changes after the previous pin
are outside the packaged release payload.

The release ZIP identity is recorded at the previous pin. The
[Windows package inventory](../../scripts/class-release-files.sha256)
identifies the new commit and retains its existing destination mappings
and SHA-256 values.

## Host reading

A Git comparison of the two commits found no added, removed or modified
paths under `releases/`. The pin refresh verified the size and SHA-256
of the mapped release blobs against the manifest. The inventory covers
63 Windows package paths mapping to 61 distinct release files, with
32 INF references before the installer offer selection is applied.

The staged payload passed the release DriverVer check with all 32
pinned INF references. The 98 SE and ME offer check read 25 files,
including 11 PE images and 13 INFs. The class release INF suite
passed 11 cases. The release video step verified the pinned images
and staged the Windows-owned INF. The import check held all 25
staged binary destinations to their lists.

The signing fixture copies the pin and inventory together so that its
scratch package can reach the catalog date and signature assertions.
With WDK 7.1, 21 fixture cases passed. The symbolic link case was
unavailable on the host.
