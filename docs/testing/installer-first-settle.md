# First installer settle on Windows XP SP3 and Windows 98 SE

Roadmap task 11.40-R. [Design record 0002, section 8.16](../design/0002-installer-and-tree-adaptation.md#816-the-first-plug-and-play-settle) and [issue 0050](../issues/0050-win7-first-settle-unsteady.md).

## What was run

Six single emulator readings, one per leg, using `tests/guests/settle-flap`
on QEMU 11.1.0 (`e470268ff4`). Each leg used a fresh overlay on
`winxp-base.qcow2` (XP SP3, NT install path) or `win98-clean.qcow2`
(98 SE, 9x install path). The XP rig was the dev merge `f2c6d50a`
of `bc56f899`. The 98 SE rig was the dev merge `937f97d6` of `d93da8c9`.

All six used the release-flavour proof package staged at `xhci98settle/r1/pkg`.
The stage manifest `PACKAGE.TXT` records 28 file hashes. It gives
`tools/rdcuinst/RDCUINST.EXE` SHA-256
`0a32e8c0c613b75926fa33df719bba3dbef255768cde8c740b04958aa4906bc5`.
The build record places the stage on the original rig lane based on
`6fa5d240`, whose installer and driver sources the lane kept. The
package manifest does not record the exact build checkout commit.

Each guest installed the package on a prime boot. On 98 SE a separate
boot bound the controller and recorded its root hub. The measured boot
enumerated one QEMU USB keyboard on xHCI port 1 and ran the console
installer with `/yes /nopause /notray`. XP also used `/nodrv:rdcuflpn`
to omit the optional floppy driver ([issue 0051](../issues/0051-xp-floppy-journal-selection-rejected.md)).
98 SE used `/nostorage`. On legs a and b QMP unplugged and replugged
the keyboard about every two seconds per transition until the first
settle marker. Leg a used the default refusal, leg b added
`/allowunsteady`, and leg c kept the keyboard connected throughout.

## What was read

| Guest and leg | Queue job | Host | First settle | Installer exit | QMP delete/add cycles (measured / total) |
|---|---|---|---|---|---|
| XP SP3 a | `wi-settle-r-xp-a-r2` | second machine | `settle unsteady after 60110 ms` | 4, stopped | 17 / 19 |
| XP SP3 b | `wi-settle-r-xp-b-r2` | this machine | `settle unsteady after 60453 ms` | 0, completed | 18 / 20 |
| XP SP3 c | `wi-settle-r-xp-c-r2` | second machine | `settled after 3000 ms` | 0, completed | 0 / 0 |
| 98 SE a | `wi-settle-r-98-a-r3` | second machine | `settle unsteady after 60024 ms` | 4, stopped | 28 / 28 |
| 98 SE b | `wi-settle-r-98-b-r4` | second machine | `settle unsteady after 60027 ms` | 3, restart required | 23 / 23 |
| 98 SE c | `wi-settle-r-98-c-r3` | second machine | `settled after 3026 ms` | 3, restart required | 0 / 0 |

All six rig verdicts were `PASS` and all six queue jobs exited 0.
The cycle totals are from `result.json`. The measured counts are the
complete cycles the evaluator counted from the run marker to the first
settle marker. There were zero failed QMP transitions. The longest
measured gaps for XP a, XP b, 98 SE a and 98 SE b were 2.05 s, 2.04 s,
2.12 s and 2.05 s, respectively.

On each unsteady leg the console output and install log agreed on the
device under `Last device seen changing or unreadable:`.

| Leg | Device printed in both captures | Final settle reason |
|---|---|---|
| XP a | `HID Keyboard Device`, `HID\VID_0627&PID_0001\6&1536EC53&0&0000` | USB node changed status/problem and HID node disappeared |
| XP b | `USB Human Interface Device`, `USB\VID_0627&PID_0001\68284-0000:00:03.0-1` | USB node disappeared |
| 98 SE a | `HID\VID_0627&PID_0001\0000USB&VID_0627&PID_0001&68284-0000:00:03.0-1` | USB and HID nodes appeared |
| 98 SE b | `HID\VID_0627&PID_0001\0000USB&VID_0627&PID_0001&68284-0000:00:03.0-1` | HID node disappeared |

Both a logs read `First settle unsteady: stopped without /allowunsteady.`
Both b logs read
`Warning: /allowunsteady continued after the unsteady first settle. Windows may still be setting up a device.`
Neither override run stopped with a plan-out-of-date message. Both c
logs reached a quiet first settle without an override.

The queue logs are under `guestq/logs/<job>.log`. The work copies for
the second machine are under `xhci98settle/remote/<job>/<guest>/` and
the XP b copy is under `xhci98settle/wi-settle-r-xp-b-r2/xp/` on the
local VM drive. Each holds `check.json`, `result.json`, screen captures,
and `logs/install-screen.txt` and `logs/install-log.txt`.

## Earlier attempts

- The original XP b stopped at the pending-install gate with exit 4.
  The original XP c settled after 3000 ms and then exited 2 on the
  stale USB floppy journal selection (issue 0051). `bc56f899` made
  the rig serve the hardware dialogs during the flap, retry once after
  a pending-install stop, and omit the optional floppy.
- The original 98 SE a and b escaped hardware wizards and stopped
  without settle evidence. In b the keyboard HID node never enumerated.
  The original c did not switch off after rig set-up. `bc56f899`
  added the binding boot, root-hub check, CD handling, longer boot
  allowance and a retry after a set-up shutdown timeout.
- 98 SE a and b at `-r2` timed out on the measured boot after the HID
  wizard, before evidence capture. `d93da8c9` moved the start of the
  flap to the installer's first log line and relayed evidence through
  the native helper.
- `wi-settle-r-98-b-r3` did not switch off after the package install on
  the prime boot. The job stopped before any measured settle. Its
  `-r4` rerun completed with the same rig.

## What stays unread

The interactive default-No and Yes answers, window path, pending and
failed check cases, cancellation and a deliberately stale plan stay
unread in release 1. The Windows 7 SP1 x64 report in issue 0050 was
not replayed. See [untested in release 1](untested-release-1.md).
