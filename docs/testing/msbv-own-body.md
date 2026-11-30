# The optional RDCUMSBV.VXD Own body

Host readings for roadmap task 8.10 and design record 0085. The Windows
worktree was based on c293d299. The moved test and Own sources came from
rdc-usb-function-drivers. The adapter, class binding and storage glue came
from rdc-usb-dos. See the [file provenance](../legal-provenance.md#the-optional-rdcumsbvvxd-own-body).
Both sides of the image
comparison used rdc-usb-core bcb947168 (contract 0.26) and MSVC 6.0.

## Host suite

Run `scripts/test-msbq.ps1 -AlterJobs 1` with the MSVC 6.0, Open Watcom 2
and WDK 7.1 kits. The altered copies ran serially on MSVC 6.0.

| Compiler and build | Checks | Failures |
|---|---:|---:|
| MSVC 6.0 x86, C, unoptimized | 30,155 | 0 |
| MSVC 6.0 x86, C, optimized | 30,155 | 0 |
| Open Watcom 2 x86, optimized | 30,155 | 0 |
| WDK 7.1 amd64, optimized | 30,155 | 0 |

The suite caught all 55 altered copies. The core-free probe builder
compiles rdcumsbv.c and rdcumsbp.c and has no dependency on rdcumsbq.c
or the moved test.

## Own images

The Windows builder used the 6aff3be1 class checkout through `-ClassDir`
and used the Windows core pin through `-CoreDir`. The comparison build
ran the unchanged function-drivers builder from 6aff3be1 in a scratch
copy, with rdc-usb-function-drivers' adapter, binding and storage glue
from b721f7e6. The scratch copy also used b721f7e6's rdcumssn.h for the
glue declarations removed from the class headers by record 0051.

A third build used the Windows builder with both default pins
(class ff11b329 and core bcb947168), pointing the checkout environment
variables at those commits. The builder rejected the development class
checkout when it was supplied through the default environment variable
without an explicit `-ClassDir`.

The three builds each passed the preprocessed scan check for BIOS
sector reads and the LE checks for module name RDCUMSBV, zero imported
modules and the single export `_RDCUMSBV_DDB`. The three images were
byte-identical as produced, including the raw headers. Each image was
567,537 bytes, with 542,901 virtual bytes and 544,768 bytes of locked
image pages. SHA-256:

`9bfe61e1ef9ff25ebe589e09e415208e5f4788d6d75f8915df45cbb9109ae7c6`

## Repository checks

The text check, list check and host suite registration check passed.
The lists check counted 164 ticked tasks and 209 task numbers. The
suite registration check passed 29 self-test cases and checked 103
suite files and 104 rows through the runner's stage-only mode. The
moved standalone suite ran separately as recorded above.

These are host and build readings. No guest boot reading was made.
