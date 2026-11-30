# tests/guests/split211

Unattended QEMU readings of rdcuxhci.sys on Windows 95 OSR2 and NT 4.0
under rdc-winwdm, and on Windows 98 SE and ME. Each command reads one
case using a fresh overlay. It takes its QMP port from --port or
GUESTQ_PORTBASE. The native rig also reserves the next port for VNC.

A run is built, not read, until a record in `docs/testing/` says what it showed.

## Windows 95 OSR2 and NT 4.0

run_hosted.py uses run_clswdm.py from rdc-usb-function-drivers. It uses
that class rig's storage drivers, floppy setup, xHCI placement and
Windows 95 boot floppy. The NT 4.0 path uses the same Administrator
logon and floppy command as the class rig. On Windows 95 the stick is
attached after the firmware has had time to boot from IDE. On NT 4.0
the guest also writes its progress markers to the floppy.

- unplug uses a release image. The guest starts a 128 MiB copy to the
  stick. QEMU throttles writes to that stick so the runner can remove
  it after observing partial write traffic while the copy is still
  running. Once the guest observes that the volume is gone, the runner
  re-adds the device over the same block node. The guest finds the
  volume, compares its original data, and writes and compares a new
  file. The runner reads that file back from the stick image.
- fault uses --fault-driver in place of the package's release image.
  After the guest reads the stick, it writes the matrix's inj05 trigger
  to RdcUsbQemuInject and then clears it. The runner checks the qemu
  trace for one firing and for the controller's reset self-test and
  slot invalidation before the guest's post-fault compare. The guest
  also writes and compares a new file, which the runner reads back.
  If the guest never reaches POST, the runner reports controller
  recovery separately and marks its timing relative to POST unread.
  It reads the stick after QEMU closes, including on timeout, and
  records the readback status and the guest progress markers.

Both hosted guests require --base, --package, --work and --clswdm.
Both Windows 95 OSR2 cases require --boot with the same DOS boot floppy
as run_clswdm.py. The hosted and native fault cases require
--fault-driver. Pass --qemu or --port to override the defaults.

The OSR2 fault package also needs RDCU95F.EXE. Build it with
`python -B -I tests/guests/split211/build_w95_fault.py --msvc6 <kit> --out <out>`.
The probe checks the registry arm and clear by reading back the value,
and locates the volume by comparing TESTDATA.BIN with the seeded copy.
STRUN.BAT reports entry, return and the rediscovered letter on COM1.
On timeout the runner saves run-timeout.png while QEMU is still open.
The regression wrapper run_95_fault.ps1 checks the binary and base pins
in w95-fault-pin.json, including the exact tested RDCU95F.EXE. A new
helper build needs its own SHA-256 before it is staged. The wrapper's
staging folder holds the binaries under pkg and
the Windows rig under rig/windows. It takes the class rig and machine
runtime from the sibling split211/regress staging lane.

## Windows 98 SE and ME

run_9x.py uses the matrix's installer, overlay, poller, dialog handling
and cold starts. Pass the matrix's release --package and --e0cm. Pass
--cdrom on Windows 98 SE when its USB HID class files are on the system
CD. Each reading compares the installed driver with the intended image.

- tablet adds a USB tablet to the xHCI controller and checks that it is
  QEMU's active pointer. As in the matrix, the host sends QMP pointer
  events and saves guest screenshots. The existing class rig's
  RDCUHIT.EXE (supplied with --cursor) reports GetCursorPos on the
  debug console at three absolute targets.
- fault installs the release package and uses WININIT.INI on the
  overlay to install --fault-driver on the next cold start. The guest
  compares the stick before and after the same inj05 trigger, and
  the runner checks the trace and the file on the stick image.

## Evidence and host checks

Each run keeps COM1 and debug console logs, screenshots and result.json
under its work directory. Exit 0 means the run completed without error
and all its checks passed.
With the default boot limits, the hosted cases are expected to finish
within 55 minutes and the native cases within 85 minutes.

Run python -B -I tests/guests/split211/selftest.py for the host checks.
Use hosted or native to select one rig and the shared fault checks.
