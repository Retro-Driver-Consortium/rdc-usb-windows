# Settings of the USB 2.0 controller driver for Windows 98 SE, ME, 2000 and XP

<!-- The shipped SETTINGS.TXT comes from settings-download.txt.
settings.txt is the generated plain-text form of settings.md and settings-ehci.md. -->

Every registry setting the USB 2.0 (EHCI) controller driver, `rdcuehci.sys`, reads: where it is, its default, and what it does.

The hub logic is shared with the other drivers. `RdcUsbHubMultiTt` defaults to `0`. All drivers use the same scale for `RdcUsbLogVerbosity`. `rdcuehci.sys` does not read `RdcUsbDebugLevel`. `RdcUsbForceBulkOnly` and `RdcUsbBulkOnlyOwnId` have the same meanings as in `rdcuxhci.sys`.

## Where the values are

Each value is a `DWORD`. Windows 95's setup has no `DWORD` type, so on Windows 95 under rdc-winwdm the INF writes each value as four bytes of binary, the lowest byte first (`01 00 00 00` for 1); the driver reads four bytes of binary as the `DWORD` they hold, on every system.

The driver reads `RdcUsbLogVerbosity` from key 2 below first, then key 1, as the USB 3 controller driver reads it, so that a value set for every controller wins. It reads each other value from the first of these keys that holds it:

| Order | Key |
|---|---|
| 1 | The controller's driver key (on Windows 98 SE and ME under `HKLM\System\CurrentControlSet\Services\Class\USB`, on Windows 2000 and XP under `HKLM\SYSTEM\CurrentControlSet\Control\Class\{36FC9E60-C465-11CF-8056-444553540000}`), the key Device Manager's driver belongs to |
| 2 | `HKLM\System\CurrentControlSet\Services\RdcUsb`, the key whose values apply to every controller, which the USB 3 controller driver also reads (see the [USB 3 settings section](settings.md)) |

For every value but `RdcUsbLogVerbosity`, a usable number in the driver key, a `DWORD` or four bytes of binary, wins; the `RdcUsb` key's is the fallback where the driver key holds none; a value that neither key holds as a number keeps its default.

The driver reads the values each time a controller starts: disable and enable the controller in Device Manager, or restart Windows, after changing one.

Each controller keeps the values it read at its own start, from its own driver key or, where that holds no usable number, the machine-wide fallback, so two controllers may run with different values; the logging level alone is one for all the driver's controllers, and the controller started last sets it.

The installation (`rdcuehci.inf`) writes every driver setting below but `RdcUsbEhciSystemOwn` at the installation value shown in the controller's driver key, so each one is already there, ready to change.

Because the driver key comes first, a value set in the `RdcUsb` key takes effect only for a controller whose driver key holds no usable number for it (delete the value there); `RdcUsbLogVerbosity` alone takes effect from the `RdcUsb` key at once.

`RdcUsbEhciSystemOwn` is written by the installer on Windows 98 SE to 10, not by the installation, into the service key `HKLM\System\CurrentControlSet\Services\rdcuehci`, and the driver reads it from there; on Windows 95 and NT 3.1 to 4.0 nothing writes it. The Tree includes this marker in both reports.

## The driver's settings

Settings and `/set` write each controller's driver key on Windows 95,
98 SE, ME, 2000 and XP. On NT 3.1 to 4.0 a complete host walk with
no controller bound to `rdcuehci` permits an ordinary write to the
machine-wide `Services\RdcUsb` fallback. Tree refuses the edit if
a live controller key is unresolved or the host can replay defaults
over its key. A controller's usable value wins over the fallback.
Logging level writes the machine-wide `RdcUsbLogVerbosity`, which
takes precedence. Both sources and the effective reading are saved
in the reports.

| Value | What it does | Installation value |
|---|---|---|
| `RdcUsbLogVerbosity` | How much the driver logs: `0` off; `1` the log; `2` adds the most detailed lines, for a maintainer's report. A value above `2` is read as `2`. The USB Tree shows the log (its Driver log item) and sets the level (View > Logging level...) | `1` |
| `RdcUsbVendorConfig` | `1` chooses a device's vendor-specific configuration where its first is a CDC network one (ECM or NCM) and it has another; `0` keeps the first configuration | `1` |
| `RdcUsbDisableControllers` | Controller types left alone, added together: `1` UHCI, `2` OHCI, `4` EHCI, `8` xHCI. On Windows 98 SE, ME, 2000 and XP this driver drives EHCI controllers alone, so only `4` has an effect there: with it, the driver leaves its controllers alone; on Windows 95 and NT 3.1 to 4.0, where it also drives UHCI and OHCI controllers, `1` and `2` take effect too | `0` |
| `RdcUsbUsb3Hubs` | `1` uses a USB 3 hub's SuperSpeed part; `0` its USB 2 part only. Behind a USB 2.0 controller a USB 3 hub works as a USB 2 hub either way | `1` |
| `RdcUsbHubMultiTt` | How a high-speed (USB 2.0) hub that has a transaction translator for each of its ports is run: `0` with one translator for all its ports, so that full- and low-speed devices behind the hub share one; `1` with a translator for each port, so that full- and low-speed devices on different ports of the hub share none. A hub with one translator works the same either way. Any value but `1` is read as `0` | `0` |
| `RdcUsbIsoBeforeInterrupt` | `1` lets a stereo USB microphone share a USB 2.0 hub with a keyboard and a mouse: where the hub has no other time for it, the microphone's data is sent just before theirs. `0` refuses such a microphone there. Set `0` if the keyboard or the mouse misbehaves while such a microphone records. Any value but `0` is read as `1`. The driver's log names each microphone opened that way. Read at the controller's start | `1` |
| `RdcUsbOhciOutPackets` | A test setting: the installation writes its default, and only tests set another value. On an OHCI controller, the most packets an OUT transfer is queued in at once; a longer transfer is sent in parts of that many. `0` sets no limit. On Windows 98 SE, ME, 2000 and XP this driver serves no OHCI controller, so the value has no effect there | `0` |
| `RdcUsbInterruptMode` | `rdcuehci.sys` offers three values. `0` is automatic and uses the default for the controller type. `1` uses the interrupt line on every controller where a line is available and polls where it is unavailable. `2` polls every controller. The driver reads the value from the controller's own key, and from the machine-wide key when the controller's key holds none or holds a value that is not a number. A missing value reads as `0`, and so does any number other than `0`, `1` and `2`. Polling continues alongside the line as a backup. Read at the controller's start | `0` |
| `RdcUsbForceBulkOnly` | Which transport a drive that offers both uses: `0` UAS wherever the drive offers it; `1` Bulk-Only (`rdcumsc.sys` on Windows 95 and NT 3.1 to 4.0; Windows' own `usbstor.sys` where available). A UAS-only drive stays on UAS either way. Absent is `1`, which is what Windows' text-mode Setup sees. Read at the controller's start: disable and enable the controller, or restart Windows, after a change | The installation writes `0` on Windows 98 SE, ME, 2000 and XP, and on Windows 95 and NT 3.1 to 4.0, where a UAS drive is served by `rdcumsc.sys` |
| `RdcUsbBulkOnlyOwnId` | A drive that offers both UAS and Bulk-Only and is used as Bulk-Only (with `RdcUsbForceBulkOnly` set) gets a Device Manager entry of its own for Bulk-Only, apart from its UAS entry, so Windows installs the Bulk-Only driver there (`rdcumsc.sys` on Windows 95 and NT 3.1 to 4.0); `0` gives the drive one entry. Absent is `1`. Read at the controller's start: disable and enable the controller, or restart Windows, after a change | The installation writes `1` on Windows 98 SE, ME, 2000 and XP, and on Windows 95 and NT 3.1 to 4.0 |
| `RdcUsbEhciSystemOwn` | A record the installer writes, not the installation, at each of its runs: `1` where its reading found the system's own EHCI driver (the system INF names `PCI\CC_0C0320` with the service `usbehci`); `0` otherwise. The driver reads it at each start and, at `1`, logs once that Windows' own EHCI driver is now installed. A missing value or a value other than a `DWORD` or four bytes of `REG_BINARY` reads as `0` | absent |

The shipped INF binds EHCI alone on Windows 98 SE, ME, 2000 and XP. On Windows 95 and NT 3.1 to 4.0 the shipped INF binds UHCI, OHCI and EHCI.

In automatic mode each bound controller prefers its interrupt line. It polls if Windows grants no usable line, the connection fails, or the controller refuses to enable it.

A machine-wide `RdcUsbInterruptMode` value has no effect on an `rdcuehci.sys` controller while its installed driver-key value is present. In Tree, `/set ehci:RdcUsbInterruptMode=default` writes `0` to the controller driver key.

0: if Windows grants a line that cannot be connected, the controller is polled; 1: the start fails instead. If the core fails to start with a connected line, mode 0 can retry in polling mode. Mode 1 fails the start.

## Not a setting: `RdcUsbDebugLevel`

`RdcUsbDebugLevel` is the name under which the controller logic asks the driver how much to log. The driver answers it from `RdcUsbLogVerbosity`, above: it reads no value of that name, the installation writes none, and a value of that name set in any key has no effect.

## Not a setting: `RdcUsbAmdSmbusRev`

On an AMD SB600 or SB700 chipset's USB 2.0 controller (PCI 1002:4396) the driver sets a fix in the controller's configuration when the chipset's SMBus function (1002:4385) has one of the revisions known to need it. `RdcUsbAmdSmbusRev` is the name under which the driver hands the controller logic that SMBus revision, which the driver reads from the machine's PCI configuration once per Windows session. It is not a registry value: the driver reads no value of that name, the installation writes none, and a value of that name set in any key has no effect.

## The log

The driver writes its log to the kernel debugger.

## What the driver leaves to Windows

On Windows 98 SE, ME, 2000 and XP, the companion USB 1.1 controllers (UHCI or OHCI) of each USB 2.0 controller keep Windows' own drivers. A full- or low-speed device, a keyboard or a mouse, plugged into a port of the USB 2.0 controller is handed to its companion and runs on Windows' own driver there.

A controller with no companions serves only high-speed devices: a full- or low-speed device on one of its ports is logged and not served.

## The test build's values

Only the `qemu` flavour (`RDCU_EHCI_FLAVOUR_QEMU`) reads
`RdcUsbQemuTakeOverHold`. It is a `DWORD`, default `0`, read at each start
from the controller's driver key first, then the machine-wide
`HKLM\System\CurrentControlSet\Services\RdcUsb` key, as listed above.
The same four-byte binary representation described above is also accepted.
Rigs write this test value through the registry; the INFs write none of the
QEMU test values. The release flavour contains no read of it.

Any nonzero value keeps the VMM controller's take-over pending indefinitely,
as if VMM initialisation had not completed. The value is kept per controller
from its start. PnP START completes, but no controller core or root hub is
created. NT ignores it. Stop, remove, surprise removal or a power change
away from S0 or D0 cancels the pending take-over; shutdown can complete
with the value still set. Set `RdcUsbLogVerbosity` to at least `1` for the
hold and cancellation lines on the QEMU debug port. Clear the value and
start the controller again to allow normal take-over.

Only the `qemu` flavour reads `RdcUsbQemuStartFailLate`, as the `qemu`
flavour of `rdcuxhci.sys` does (see the [USB 3 settings section](settings.md)). It is a
`DWORD`, default `0`, read at each start from the machine-wide key alone.
Any nonzero value fails the controller's start after the stack below has
started and the register window is picked, before the controller is made:
the start-failure record is written (step 14, detail 3, marked as a test
build's), and the controller is at Code 10 (on 98 SE and ME the driver's door stays open so the log can be read). Clear
the value and start the controller again to start it. The release flavour
contains no read of it.

Only the `qemu` flavour reads `RdcUsbQemuCoreFail`, a `DWORD` with
default `0` read from the machine-wide key alone. A nonzero value makes
the core creation step fail after the register window has been checked.
The start-failure record uses step 13 (controller initialisation), and
the USB Tree shows the failed controller. The controller is at Code 10,
or Code 33 on 98 SE and ME when its start was deferred. Clear the value
and start the controller again to allow the core to start.
