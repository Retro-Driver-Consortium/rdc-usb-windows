# 0085 - The optional RDCUMSBV.VXD Own body

Status: Agreed under the maintainers' standing instruction (questions
2010 to 2013).

## 1. What moves

The maintainers decided that the optional Own body of RDCUMSBV.VXD moves
from rdc-usb-function-drivers to rdc-usb-windows. This repository already
pins rdc-usb-core and rdc-usb-function-drivers and makes the Windows 9x
packages. Booting Windows 9x from a USB disk stays in release 1. The
core-free probe build and its tests stay in rdc-usb-function-drivers
(its design records 0051, section 6, and 0049, section 13).

The Own body, its VMM host and its host decisions go in `src/vxd/msbv`.
The host test goes in `tests/host`. Its standalone runner and altered-copy
helper are `scripts/test-msbq.ps1` and `scripts/altpar.ps1`. The builder is `scripts/build-msbv-own.ps1`.

## 2. Sources and contract

The adapter, class binding and storage glue are copied from rdc-usb-dos's
`src/adapt`. Its record 0040 describes that split. The three
adapter and binding C files, their three headers and the storage glue pair
go in `src/vxd/msbv/adapt`. This keeps the existing body with two
dependency pins. The file origins are in `docs/legal-provenance.md`.

The builder takes the probe sources and definition file, the boot support,
storage unit and slot sources, and the shared helpers and headers from
the checkout named by `src/wdm/class.commit`. It compiles the probe with
`RDCUMS_OWN`. It takes the core's headers, enumeration and polled
controller sources from the checkout named by `src/wdm/core.commit`.
The minimum core contract is 0.25 (rdc-usb-core record 0073). The Windows
pin bcb947168 is already at 0.26.

The default checkout paths and environment variables follow the other
Windows builders (`RDCU_FUNCTION_DIR`, `RDCU_CORE_ROOT` and the sibling
checkouts). The builder checks those checkouts against the pins. An
explicit `-ClassDir` or `-CoreDir` may name a development checkout and
the builder reports when it differs from the pin. An older core is an
error that reports the minimum and points to `-CoreDir`.

## 3. Build and readings

The Own builder remains a standalone build. The whole build never runs
it and packaging never stages its image. The release's USB-boot plan and
the probe's default build stay as decided.

Run the moved host suite on MSVC 6.0 and Open Watcom, with the WDK 7.1
amd64 leg where its kit is available and the suite's altered copies.
Build both Own images with the same core and kit, using the previous
builder with the pre-split adapter, and compare the images byte for byte,
accounting for any differences. Run the text, list and host-suite checks.
Record the results in `docs/testing/msbv-own-body.md`. These are host
readings of the move.
