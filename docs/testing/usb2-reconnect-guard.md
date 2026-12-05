# The USB 2 reconnect-loop guard and Disable: readings

Design record [0225](../design/0225-usb2-reconnect-loop-guard-and-disable.md);
the core's half is rdc-usb-core's record 0102 and its test record
`xhci-usb2-reconnect-loop-guard`. Every guest reading here is an emulator
reading in QEMU (`AGENTS.md`); the report's own machine has not read the change.
Each guest reading is single: one run per system.

## What was run

- Host: rdc-usb-core's full host run with MSVC 6.0 and Open Watcom (the state
  machine, the root port path, the expiry, the tolerance reset, the
  unreadable-expiry case) and the same in this repository (the Tree's hold note and
  settings rows, the settings audit, `check-settings`, the arrival checks, the
  rigs' self-tests, 163 suite runs, exit 0; 6 cases skipped for want of a
  function-driver checkout).
- Guests, the fixed build's qemu flavour (`rdcu-nt` rig, `--flap-read`): a
  full-speed mouse on root port 2 deleted and added again by the host every
  0.15 s, a connect about every 0.3 s, for 2 to 3 minutes, on Windows 7 x64,
  Windows 10 x64 and Windows XP SP3.
- Guests, the release flavour (`settle-flap` rig, leg d): the same loop through
  Setup's first settle on Windows XP SP3 and Windows 98 SE.
- Control: the loop with `RdcUsbUsb2FlapGuard` 0 (XP); a normal replug on the
  port that was held, and a keyboard, after every loop.
- Disable: `--disable-read` on Windows 7 x64, XP SP3 and Windows 10 x64, with
  and without a drive and a keyboard, with the earlier driver; once more on
  Windows 7 x64 with the final build; and a control with Windows' own EHCI.

## The guard (`--flap-read`)

Checks the guest and the host make, all PASS on Windows 7 x64, Windows 10 x64
and Windows XP SP3 with the final build:

- `flap-tree-steady`: the device tree read twice, five seconds apart, during the
  loop is identical, with both reads exiting 0.
- `flap-guard-noted` and `flap-port-on-hold`: the Tree's report (the 64-bit
  Tree on 64-bit guests) carries the `usb2.flap.guard` note and the line
  "[Port 6, USB 2] the device failed enumeration (on hold)".
- `flap-backoff-ended`: a second report, taken well after the back-off, carries
  `usb2.flap.release` with reason 4, or shows the guard engaged again (a port
  found empty at the moment the back-off ends is released with no note and the
  loop then engages it again, as it did on XP).
- `flap-replug-enumerated` and `flap-kbd`: after the loop stops, a mouse plugged
  in on the same port enumerates and moves the pointer, and a keyboard types a
  token into the guest.

The log stays small: on Windows 7 x64 the loop of 788 transitions (about 127 s)
made 11 Enable Slot commands in the driver's trace; on XP with the guard 967
transitions made 14, and with the guard off, 1186 transitions made 104 (the
emulated guest enumerates slower than the device reconnects, so the unguarded
count is bounded by the guest, not by the loop). One `usb2.flap.guard` note per
engagement and one `usb2.flap.release` per release are the whole of the guard's
output in the driver's notes.

The first XP and 7 x64 runs of the final build ended with the release check
failing on XP only, twice; the cause was that check (a release note is not
written when the port is empty at the expiry), not the driver, and the check was
changed to the form above. XP and Windows 7 x64 were then read again and every
check passed.

## Setup's first settle (leg d)

With the loop running from the installer's start to its first-settle marker
(121 cycles on XP, 121 on 98 SE, longest gap 0.17 s and 0.23 s, no failed QMP
attempt), the first settle logged `[settled after 3282 ms]` on XP and
`[settled after 3014 ms]` on 98 SE, no unsteady decision, and Setup finished
(exit 0 on XP, 3 on 98 SE). Without the guard the same loop at 2 s intervals
stops the first settle (legs a and b of task 11.40-R); the loop at 0.3 s without
the guard was not run through Setup.

The release flavour writes no driver log, so these legs do not show the guard's
notes; the `--flap-read` readings do.

## Disable

Status (`DN_DISABLEABLE` is `0x2000`) of the controller and the root hub, read by
`RDCUDEV show`; Disable and Enable done as Device Manager does them:

| System, state | Controller | Root hub | Disable | After Enable |
|---|---|---|---|---|
| Windows 7 x64, nothing attached | `0180600A` | `0180200A` | not tried | |
| Windows 7 x64, a drive | `0180600A` | `0180200A` | done | drive letter back, file written before and after reads back |
| Windows 7 x64, a drive and a keyboard | `0180400A` | `0180000A` | error 0xE0000231 (not disableable) | |
| Windows XP SP3, the same three | same values | same values | done, then 0xE0000231 | drive back |
| Windows 10 x64, the same three | same values | same values | done, then 0xE0000231 | drive back |
| Windows 7 x64, Windows' own EHCI, a keyboard | `0180400A` | `0180000A` (`USB\ROOT_HUB20`) | error 0xE0000231 | |

In the three-state readings the HID keyboard device (`0180000A`) and its USB
Input Device parent (`0180400A`) are the nodes without the flag; the rest of the
device tree is as Windows leaves it. The final Windows 7 x64 reading with the
fixed build repeated the drive case: Disable done, the drive back, the keyboard
typing afterwards.

So: with nothing or a drive attached the controller is disableable and Disable
then Enable resets it cleanly and the devices come back; with a keyboard below it
Windows takes Disable away from the controller and the root hub, for Windows' own
driver as for this one. No system, paging, hibernation or crash-dump disk was
read on a controller.

## Not read

The real laptop. A guard-off run through Setup at 0.3 s. A hub's port behind the
loop (not covered). Windows 7 x64 and Windows 10 x64 through Setup's first
settle (the settle rig reads XP and 98 SE only).
