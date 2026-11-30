# The NT boot piece's pure part, host-tested

Design record 0068, section 7; roadmap task 19.5; questions 1689 to 1698. Host-only: nothing here is run in a guest, and nothing of it is visible in one yet (the kernel half of `rdcuboot.sys`, its build, its disk and its readings are later steps of the record's section 9).

## What was run

- `tests/host/test_ntboot.c` against `src/ntboot/rdcubtp.c`, built with the build host's gcc (`-std=c89 -pedantic -Wall -Wextra -Werror`) and run: 53 checks, 0 failures. It covers the resource name of a carried file (seven checks), the resource walk over a built image, eight planted faults and two image-boundary cases (a type entry that is no directory, a directory offset past the section, a language entry pointing at a directory, a name longer than the section, a count of entries past it, no PE signature, no resource directory entry, empty data; data or the section past the image), the key list's lines (each form, a comment, an empty line, the default value; four refusal checks covering five invalid lines), the order with the host (three cases), the kind of start (KeyboardClass0 found, not found, two other failures), the hosted keyboard port (the stand-in's own port accepted by `FILE_DEVICE_8042_PORT` and `\Driver\RDCUHDU`, `FILE_DEVICE_KEYBOARD`, i8042prt's port, names differing in length, no service or name, a name cut in the prefix refused), `ConnectMultiplePorts` (absent, not a DWORD, 0, 2 written; 1 left), `WDMHOST.SYS` beside the piece (found, no folder, no room, exact room) and the provider's mark (found at an odd offset, a file ending inside it, a last character differing).
- The suite is listed in `tests/run-host-tests.ps1` and its sources staged by `scripts/build-programs.psm1`; the whole runner was not run on this branch (its MSVC 6.0 and Open Watcom builds of the suite are the batch's).

## Altered copies

Six copies of `rdcubtp.c`, each with one change, built and run against the same suite:

| Copy | Change | Result |
|---|---|---|
| 1 | a range checked by its start alone | 2 failures |
| 2 | a resource name matched by its first characters | 1 failure |
| 3 | a data entry with the directory flag not refused | 0 failures: survived; the fixture's bounds check also refuses the flagged offset, a resource section of 2 GB or more not being built |
| 4 | every failure of the lookup taken as a boot start | 1 failure |
| 5 | a driver name longer than `\Driver\` and the service accepted | 1 failure |
| 6 | a `ConnectMultiplePorts` of another type left as it is | 1 failure |

Five of six fail; the sixth survives, as stated.

## Question 1932: absent disk class after the late host

A single NT 4.0 SP1 text-mode Setup emulator reading supplied by the
maintainers used 99a33c40 with its log copied to port E9, an IDE CD-ROM,
no IDE disk, and the USB disk on xHCI. After the host logged its 4034 ms
quiet wait and successful load, Disk was absent, Cdrom and atapi present,
DiskCount 0 and ScsiPortCount 1. Setup found no hard disk; Disk never
appeared. This is evidence for the earlier image, not a guest run of the
change below. The supplied diagnosis is at the local path
`E:/rdc-usb-scratch/bootmore/diag2/REPORT.txt`.

The revised pure part passed `test_ntboot`, MSVC 6.0 `/W3 /WX /Za`:
174 checks, 0 failures. It adds the complete late/boot/unknown, host,
lookup, object-type and resident/absent load-decision combinations;
the two SystemRoot paths in order; CD and partitioned boot-device paths;
and missing, truncated, invalid and bounded path inputs.

Seventeen altered copies of rdcubtp.c were built against the unchanged
suite and caught: five load-gate changes (start kind, host completion,
name lookup, object type, resident class), swapped candidate order,
partition dropped, prefix comparison reversed, capacity too strict,
wrong disk filename, and seven resident-rescan guards changed (start
kind, host completion, lookup, object type, image base, address wrap,
upper boundary). Each produced 1 to 5 failed checks. A candidate that
weakened the per-character capacity check survived because the final
capacity check still refuses the result; it was replaced by the stricter
capacity case. The temporary copies were not tracked.

Both builds used `scripts/build-ntboot.ps1`, with `-Winwdm
E:/rdc-usb-scratch/bootmore/diag/ww`, `-Msvc
E:/rdc-usb-scratch/kits/MSVC600`, and `-Ddk
E:/rdc-usb-scratch/src-nt/nt4ddk-x/ddk`:

- `out/ntboot-fix2/rdcuboot.sys`: 1,448,608 bytes, 0 warnings.
- `out/ntboot-fix2-e9/rdcuboot.sys`: 1,448,672 bytes, 0 warnings. Log's
  bytes and newline were temporarily written with WRITE_PORT_UCHAR to
  port E9 after DbgPrint; this source change was reverted after building.

`python -I scripts/check-ntboot.py --self-test --built out/ntboot-fix2
--winwdm E:/rdc-usb-scratch/bootmore/diag/ww` passed, 14 altered inputs
caught, 35 imports held to all four kernel columns. The diagnostic image
passed the same built-image checks with only its deliberate extra
HAL WRITE_PORT_UCHAR import temporarily allowed (also exported by all
four kernels); that allowance was reverted. No new guest run was made.
Neither kernel configuration count is changed by this work.

All 104 x86 host suites passed, 123,492 checks, 0 failures, using MSVC 6.0
and the same core checkout as the previous run. The initial full runner
also requested unavailable amd64 tools; the x86-only rerun used an
untracked copy of tests/run-host-tests.ps1 with its Amd64 leg expansion
disabled and its script directory held to tests. No suite definition or
source selection changed. The corrected test_ntboot source was rebuilt.
`check-lists` passed: 164 ticked tasks, 207 task numbers, 35 fragments.

## Question 1933: a separate Setup disk class image

A single NT 4.0 text-mode Setup xHCI emulator reading supplied by the
maintainers used 48566815's E9 build. After the host was done it logged
DiskCount 0, ScsiPortCount 1, Disk absent, service open 0x00000000,
ImagePath query 0x80000005 (STATUS_BUFFER_OVERFLOW), and load status
0xc000010e (STATUS_IMAGE_ALREADY_LOADED). Setup found no hard disk.
This is evidence for 48566815, not a guest reading of the change here.

The new pure part passed MSVC 6.0 /W3 /WX /Za: 170 checks, 0 failures.
It retains all load-gate combinations and resident rescan bounds, and
replaces the original-image candidates with Floppy0 and Floppy1's
RDCUDISK.SYS, testing order, filename, invalid indices, null output,
zero capacity and exact terminator space for both paths. Sixteen altered
copies were caught, each with 1 to 6 failed checks: five load gates,
floppy order, missing second candidate, stricter capacity, wrong filename,
and seven resident rescan guards. An additional weakened index guard
allowed an invalid array access and crashed rather than reporting checks;
the recorded missing-second-candidate copy exercises the guard safely.
The temporary copies are not tracked.

Both images were built with scripts/build-ntboot.ps1, the same -Winwdm,
-Msvc and -Ddk inputs as question 1932 above, with zero warnings:

- out/ntboot-fix3/rdcuboot.sys: 1,448,400 bytes.
- out/ntboot-fix3-e9/rdcuboot.sys: 1,448,464 bytes. Each log byte and its
  newline were temporarily written to port E9 after DbgPrint; the source
  change was reverted after the build.

check-ntboot --self-test --built out/ntboot-fix3 --winwdm
E:/rdc-usb-scratch/bootmore/diag/ww --disk out/disk-fix3 passed:
14 altered inputs caught, 35 permitted imports held to all four kernel
columns, resources and keys matched. The diagnostic build and disk passed
the same built-image and disk functions with only hal.dll!WRITE_PORT_UCHAR
added in memory to the allowed imports, also held to all four columns.
The tracked import list was unchanged. check-ntboot does not inspect the
disk script, so its self-test requires no new parameter fixture.

The user's CD file was extracted with:

    7z e D:/isos/usb-dev/winnt3x-4/winnt40-wks-4.00.1381-sp1-en.iso I386/DISK.SYS -oE:/rdc-usb-wt/bootmore-win2/out/nt40-cd-i386 -y

DISK.SYS is 14,928 bytes, SHA-256
98cbf241592485fc84a765d719d38789c5c6a2db38bc4c27e9465c5f255e88e4.
Nothing of this CD is tracked or placed in downloads. The disk script ran
with -Package out/ntboot-fix3 (then out/ntboot-fix3-e9), -Winwdm
E:/rdc-usb-scratch/bootmore/setup/in/ww, -CdI386 out/nt40-cd-i386, and
-Out out/disk-fix3 (then out/disk-fix3-e9). Each folder holds the three
package files, WDMHOST.SYS and the byte-identical renamed RDCUDISK.SYS.
They total 1,703,644 and 1,703,708 bytes respectively; no 1.44 MB image
of either full disk was requested.

Separate script fixtures refused missing DISK.SYS and twelve invalid
inputs before changing the output: short, compressed, missing MZ,
truncated section header, bad PE offset/signature, other machine,
no sections, short optional header, PE32+, non-native subsystem and
raw section outside the file. A small package fixture made a FAT12 image
whose RDCUDISK.SYS bytes matched the CD; txtsetup.oem has no entry for it.
A rerun without -CdI386 removed the stale RDCUDISK.SYS and kept an
unrelated file. All fixtures remained under ignored out/.

All 104 x86 host suites passed, 123,488 checks, 0 failures, with MSVC 6.0
and E:/rdc-usb-wt/rdc-usb-core. The untracked x86-only runner has the
same suite definitions and staging as tests/run-host-tests.ps1, with only
its amd64 leg disabled and its script directory held to tests, as before.
check-text passed 1,618 files; check-lists passed 164 ticked tasks,
207 task numbers and 35 fragments. No guest reading of these builds was
made; Setup's disk census remains to be read. Neither kernel configuration
count is changed.

check-settings completed with two pre-existing stale allowance errors in
scripts/settings/not-arrived.allow: RdcUsbUasFastReset and
RdcUsbUasNoAtaPassThrough are already written by
src/wdm/class/rdcumscw.inf. The allowance, INF and installer table are
unchanged from 48566815; no new ntboot error was reported. These unrelated
allowances were left unchanged.
