# Function-driver pin db1a4ad4

The Windows package pins rdc-usb-function-drivers at
`db1a4ad4148dc651d31402dedc5dcb33316259f4`, its release 0.2.1.0, tagged
`v0.2.1.0`. The packages take their files from its `releases/` tree,
`DriverVer=12/23/2026,0.2.1.0`, held by
`scripts/class-release-files.sha256`. The folders for Windows 95 and
Windows NT 3.1 to 4.0 take `rdcuser.sys`, `rdcumsc.sys`, the HID
minidriver and `hidclass.sys` from this repository's own class build
(`scripts/make-packages.ps1`).

## What changes for the packages since 0.2.0.0

- `rdcuser.sys` for Windows 98 and later, its two Windows 2000 and XP
  INFs, and the 64-bit set in `USBDRV\serial\nt-x64`, which is new:
  Windows XP x64 and 64-bit Vista and 7.
- `rdcumsc.sys`: USB CD drives on Windows NT 3.1 to 4.0.
- `rdcuvdu.sys`, the webcam driver.
- Every other image differs by its version stamp, and every INF has a new
  `DriverVer`. Setup's trust digests and the list of shipped printer port
  monitor DLLs follow.

## The package that was read

The readings were made with a package built at this branch before the two
release commits existed: the pin was `97c365b0` and the core pin
`4d0392e6`. They hold for the final pins:

- `git diff --stat 97c365b0 db1a4ad4 -- releases src` in
  rdc-usb-function-drivers names `releases/MANIFEST.md`,
  `releases/README.TXT` and `releases/release-notes.md` and nothing else:
  no source and no packaged file.
- `git diff --stat 4d0392e6 384fe298` in rdc-usb-core names two test
  scripts (see [the core pins](core-pins-384fe298.md)).

| File of that package | SHA-256 |
|---|---|
| `USBDRV\serial\98-me\rdcuser.sys` | `2cbd081f5d6ab7fff6c6a8861110422114239c7d347e34eab37607ec9dae89b9` |
| `USBDRV\serial\nt-x64\rdcuser.sys` | `7df0137ce3529c1154b17fd576035c08e6743c6d7af32dd6b8070c425bc5c1d1` |
| `98-me\rdcumsc.sys` | `19e0a3d629fb1a96ca6af310b6bbf737352cccb82923d037a513e3aed293fdf3` |
| `USBDRV\video\98-me\rdcuvdu.sys` | `39f156348d79a62682d32d65e1f035151f8374ab6d2b48fe05d04b40d4d5a4c9` |
| `tools\rdcuinst\RDCUINST.EXE` | `850a92f0dcbb2814e72e4f0c0e93ff515d31e7c2310343cf6745ef3895dbb9ca` |

## Guest readings

Emulator readings in QEMU, one run each. No real hardware.

- Serial, `USB\VID_0403&PID_6001`: Windows 98 SE, 28 rows pass; Windows XP
  SP3, 17 rows pass; XP x64 SP2, 17 rows pass, with test-signed controller
  files and Windows' Logo prompt answered by the rig. On XP x64, after the
  devices were removed, Uninstall ended with exit 3 and left no driver key.
- XP x64, Uninstall with the unplugged adapter still recorded: exit 2, the
  `rdcuser` package kept, as design record 0280 has it. The readme's steps
  for that case, then Uninstall again:
  - XP x64: the adapter and its port removed, exit 3, no driver key left;
  - 7 x64: both removed, exit 3, the certificate removed. `rdcuser.sys`,
    the `rdcuser` service and Windows' copy of the adapter's INF stay;
  - 7 x64, the port alone removed: exit 2 again, the package kept and
    Device Manager named. Setup keeps the package while the adapter still
    has the driver.
- Upgrade on Windows 98 SE from 0.2.0.0 with a disk mounted: every
  required check passed.
- Stress on Windows 98 SE (`98se-ehci`, `98se-xhci`, `98se-load`,
  `98se-load-clean`) and Windows XP (`xp-load`): passed.
- Install, unplug during a copy and uninstall (the install gate):
  Windows 2000 SP4 and 7 x64 passed. Windows ME failed once: a fatal
  exception 0D after the stick was unplugged during the copy (issue 0076).
  Of three later runs of the same leg on this package, two passed with no
  fault and one hung at the desktop of its first start, the guest clock
  stopped, before any unplug. Released 0.2.0.0 did the same in one of three
  runs.
- Webcam on Windows 98 SE: found, 30 frames, a snapshot, stop and start,
  BMP and JPG saves. Unplugged with the preview open, the viewer stayed
  and the shutdown was not observed: the function drivers' known issue
  0009, listed for 0.2.0.0 as well.

Not read:

- Storage on Windows 98 SE with the function drivers' class rig: the rig
  rebuilt for this showed no drive letter with the released 0.2.0.0
  `rdcumsc.sys` either. The disk legs above read storage.
- The camera on Windows XP.

## Known limit: a serial port removed without its adapter

Setup's Uninstall tests the adapter's binding only where Setup holds its own
record of the function drivers' certificate, on 64-bit Windows. On 32-bit
Windows, and on 64-bit Windows where the certificate was in the stores before
Setup ran, it tests only the serial port INF it staged itself. With the port
removed in Device Manager and the adapter not, Uninstall then ends complete:
the adapter's device, its INF copy, `rdcuser.sys` and the `rdcuser` service
stay. Read once on 7 x64 with the certificate imported before Setup; on 32-bit
it follows from the code and was not read. The readme's steps remove both.
Task 11.66 of [roadmap-release-2.md](../roadmap-release-2.md).

## Build and host checks

The gate at this branch's code head `197d8daa8`, core `384fe298` and the
function drivers `db1a4ad4`, on a second machine:

- the full build and the import report of every image. Against the gate
  before the pin moved, the only changes are in `rdcuser.sys`: one more
  import, `RtlQueryRegistryValues`, and the new 64-bit image;
- every host suite, no case skipped, with
  `tests\guests\upgrade\x98\test_rig.py` left out by name (it cannot run
  there);
- `test-release-cut.py`, `test-cut-run.py` and
  `test-checks.ps1 -DownloadsOnly`.

On the building machine at the same heads: `test_rig.py`, 107 tests; the
import check of `rdcumsc.sys` against rdc-winwdm's `WINWDM.386`
(`5b97f66e`), all 73 imports supplied; and a release rehearsal. Every step
up to signing passed; the repack refused the readme passed to it, which had
LF line ends. The repack and every later step, the record included, then
passed on a copy of the same run with that readme in CRLF.
A second, complete rehearsal at `190a3363c` passed every step; its one
warning is that the guest gates run on the signed download.

At `190a3363c`, which changes documents only: the readme, settings,
draft-marker, download and source checks.

