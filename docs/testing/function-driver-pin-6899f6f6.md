# Function-driver pin 6899f6f6

The Windows 0.1.1.0 package previously pinned rdc-usb-function-drivers
0.1.1.0 at `6899f6f6d7b303ce522d8d0ddce6e55264b06e4f`, with controller
core pin `622b111018dabfe81b90ab7063fbe5a3281bed01`. See the [later
controller pin move](core-pins-685c3924.md). The superseding pin
has its [own record](function-driver-pin-ed39bc44.md). The earlier pin
is recorded in [770293e6](function-driver-pin-770293e6.md).

The FD pin's `releases/MANIFEST.md` identifies its release payload.
The FD ZIP, `rdc-usb-function-drivers-0.1.1.0.zip` from that repository's
releases page, has SHA-256
`dc68a0033827bca17665b6ebfeb541bcdb5b68b9a62a3d5a37bbff60823f57cc`.
The Windows package inventory for this pin mapped the files it took to
their paths in the flat FD release tree. The 19 included FD INFs carried
DriverVer=11/30/2026,0.1.1.0. Windows stamped its own webcam INF. The x64
UAS driver and catalog retained the FD release signatures. The Windows
package at this pin carried their certificate as `nt-x64/rdcufd.cer` and
excluded `rdcumidm.inf`.

## Host reading

The 98-up class build passed at the exact FD pin with zero warnings.
The package inventory's 34 rows matched 32 distinct release files
read from the FD Git objects and checked against its release manifest.
Host packaging with prebuilt Windows 98-up inputs matched all 34 paths.
The DriverVer check matched 19 FD INFs and 15 Windows INFs with the
Windows fixture date 11/29/2026. The staged base ZIP passed its SHA-256
and archive checks. All 10 FD fixtures and all 200 download fixture
cases passed.
