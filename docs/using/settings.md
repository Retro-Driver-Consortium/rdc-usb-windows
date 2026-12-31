# Settings of the USB 3 controller driver

<!-- The shipped SETTINGS.TXT comes from settings-download.txt.
settings.txt is the generated plain-text form of settings.md and settings-ehci.md. -->

Every registry setting the USB 3 controller driver, `rdcuxhci.sys`, reads: where it is, its range and default, and what it does. The USB 2.0 controller driver, `rdcuehci.sys`, reads nine of its own, listed in "The USB 2.0 controller driver's settings" below; the connection manager's, the PCI port filter's, the safe-removal mark service's, the UAS driver's and USB4 networking's follow it.

This page comes from xHCI98's documentation: the tuning guide in the xHCI98 3.6.0.0 snapshot, with the settings under this project's names; the settings of xHCI98's other drivers are given in short in their own sections. xHCI98 by Yeo Kheng Meng, https://github.com/yeokm1/xhci98, licensed under CC BY 4.0. What comes from it keeps those terms and xHCI98's copyright line (see "Documents that come from xHCI98" in the documentation license, [LICENSE-docs.md](../../LICENSE-docs.md)). <!-- xHCI98 snapshot path: docs/using/tuning.md -->

Updates keep any saved `RdcUsbResumeKeepBot` value, including `0`.

On Windows XP through 10,
to enable standby keep for all controllers, run
`RDCUTR32 /set RdcUsbResumeKeepBot=2` (or use `RDCUTR64` on 64-bit
Windows). Restart Windows to apply the setting. On the rdc-winwdm
routes, the Bulk-Only keep default is `0` on Windows 95 and `1` on
Windows NT 3.1 through 4.0.

## Where the values are

Each value is a `DWORD` in the controller's driver (software) key. Windows 95's setup has no `DWORD` type, so on Windows 95 under rdc-winwdm the INF writes each value as four bytes of binary, the lowest byte first (`01 00 00 00` for 1); the driver reads four bytes of binary as the `DWORD` they hold, on every system.

| Windows | Key |
|---|---|
| 98 SE, ME | `HKLM\System\CurrentControlSet\Services\Class\USB\NNNN` |
| 2000 to 10 (x86, x64) | `HKLM\SYSTEM\CurrentControlSet\Control\Class\{36FC9E60-C465-11CF-8056-444553540000}\NNNN` |

`NNNN` is the subkey whose `DriverDesc` names the controller: "USB 3 Controller (RDC)", or "USB 3 Controller (...) (RDC)" with the product's name for a controller the INF lists by name. The number varies from machine to machine.

**One value for every controller.** Every value on this page can also be set once for the whole machine, in this key on every Windows:

| Windows | Key |
|---|---|
| 98 SE to 10 (x86, x64) | `HKLM\System\CurrentControlSet\Services\RdcUsb` |

A value there wins over the same value in a controller's own key, for every controller. A value of the wrong type there is read as not set to a number, and its default stands. Only when the value is not there does each controller read its own key. The INF writes its numbers into each controller's own key and never into this one, so nothing changes until a value is set here.

To give one controller a different value, delete the value here and set it in that controller's key. Windows 2000 and later may not have this key; regedit can create it (Edit > New > Key under `Services`). `RdcUsbIntelPortSwitchReady` is the exception: it is read only from each controller's own key.

The INF writes every value in the tables below at the number in the last column, so each one is already in the key, ready to change; a value marked with systems is written there alone. The INF writes a value only where it is missing, so a value you changed stays as you set it; on NT 3.1 to 4.0 rdc-winwdm's host puts the installation values back in each controller's key at every start, so there change a value in the machine-wide key (below). To go back to the table's value, set it again, or delete the value and install the driver again.

Each value is read when the controller starts: restart Windows, or disable and enable the controller in Device Manager, after changing one. A few are read when a device is found; their rows say so.

In the tables from "The driver's own settings" to "The driver's log", a number outside a value's range is read as its default when absent, unless its row says otherwise; for the values that go with `RdcUsbInterruptMode` `4`, see "Polling and message-signalled interrupts".

## Where each setting lives on NT 3.1 to 4.0 and Windows 95

On Windows NT 3.1 to 4.0 the drivers run under rdc-winwdm's `WDMHOST.SYS`, and on Windows 95 under `WINWDM.386`; the three images are the same x86 builds as the 98 SE and ME package's, so each driver reads its settings from the same two keys as on every system:

| The key the driver reads | NT 3.1 to 4.0 | Windows 95 |
|---|---|---|
| The machine-wide key, `HKLM\System\CurrentControlSet\Services\RdcUsb` | the same key; `rdcuxhci.sys` and `rdcucm.sys` read it first (a value there wins), and `rdcuehci.sys` reads `RdcUsbLogVerbosity` from it first and its other eight from it when the driver key does not hold them | the same key, read the same way |
| The controller's driver key (`IoOpenDeviceRegistryKey`, the key the driver's INF fills) | `Devices\<key>`, which the host fills from `Drivers\<NAME>\AddReg\<ID>\Driver` at each start, copying installation defaults over values with the same names. A model template under `AddReg\<ID>\Driver` can apply to several controllers | the configuration manager's software key, as on 98 SE |

The drivers read no setting from the registry path rdc-winwdm gives `DriverEntry` (`Drivers\<NAME>` on NT) and none from `Services\<NAME>`: the machine-wide key is the shared `RdcUsb`, not each driver's own service key. `rdcuehci.sys` reads `RdcUsbLogVerbosity` and its other eight values. `RdcUsbMaxPciBus` and `RdcUsbAmdSmbusRev` are answered for the embedded core, not read from the registry.

`rdcucm.sys` is installed on NT 3.1 to 4.0 and on Windows 95. A value the drivers read only on 2000 and later does nothing on these systems.

The INFs write each driver's per-device values as on 98 SE. The installer's `/set` writes machine-wide into `Services\RdcUsb`, as on 98 SE to 10, and `/set /show` lists the values that apply; a value the drivers do not read on a system is refused there.

An update re-applies the recorded `/set` values (the machine-wide key is not touched by the rebuild of the INFs' per-device values), and `/defaults` clears them, so a later update does not bring them back.

Change a value with `/set`, then restart the driver (on NT, start rdc-winwdm's host again, or restart Windows; on Windows 95, restart Windows).

The keys each route writes on NT 3.1 to 4.0 are listed in [Which key
each route writes on NT 3.1 to 4.0](usb-tree.md#which-key-each-route-writes-on-nt-31-to-40).
See the [USB 2.0 controller settings](settings-ehci.md) for EHCI precedence.

## The driver's own settings

| Value | What it sets | Minimum | Maximum | Default when absent | Written by the INF |
|---|---|---|---|---|---|
| `RdcUsbUasPerf` | HCD performance counters. Per device in the driver key, written as 0 by the INF. The machine-wide `Services\RdcUsb` value overrides the driver key. Absent or 0 = off (default), nonzero = on. The Tree row controls xHCI counters and accepts 0 and 1. Hosted class counters require the machine-wide value in `Services\RdcUsb`. Set before controller start; read once at start. | `0` | `0xffffffff` | `0` (off) | `0` |
| `RdcUsbXhciUasMapPump` | Test setting for the xHCI own-client UAS bulk DMA map pump. The INF writes 0 in the controller's driver key. The machine-wide `Services\RdcUsb` value overrides the driver key. Absent or 0 = off (default), nonzero = on. Set before controller start. The driver reads it once at start. | `0` | `0xffffffff` | `0` (off) | `0` |
| `RdcUsbXhciImodInterval250ns` | The interrupt moderation interval: the shortest gap the controller leaves between two interrupts, in units of 250 ns. `10` is 2.5 us; `160` is 40 us, at most 25,000 interrupts a second; `4000` is 1 ms, the controller's own power-on value. A value out of range is replaced by `4000`, not by the nearer limit, so a mistyped `0` cannot turn moderation off. Audio stutter or instability under load: raise it towards `4000` | `10` | `4000` | `160` | `160` |
| `RdcUsbForceBulkOnly` | Which transport a storage device that offers both uses: `0` UAS wherever the device offers it; `1` Bulk-Only (`rdcumsc.sys` on Windows 95 and NT 3.1 to 4.0; Windows' own `usbstor.sys` where available) on every such device. Absent is `1`, which is what Windows' text-mode Setup sees. A UAS-only device stays on UAS either way. Read each time a device is found: unplug and replug the drive after a change | `0` | `1` | `1` | `0` |
| `RdcUsbBulkOnlyOwnId` | A drive that offers both UAS and Bulk-Only and is used as Bulk-Only (at SuperSpeed on a controller that cannot stream, or with `RdcUsbForceBulkOnly` set) gets a Device Manager entry of its own for Bulk-Only, apart from its UAS entry, so Windows installs the Bulk-Only driver there (`rdcumsc.sys` on Windows 95 and NT 3.1 to 4.0); `0` gives the drive one entry everywhere | `0` | `1` | `1` | `1` |
| `RdcUsbFastPollFsLs` | A mouse polled above 1000 Hz: `2` and `3` a Low- or Full-Speed one on a root port, `4` any interrupt endpoint set to a code `128` to `143`; `0` or `1` off | `0` | `4` | `0` | `0` |
| `RdcUsbFirstEnumWaitMs` | When the root hub or an external hub first reports its devices, the longest wait, in ms, for the devices already plugged in to be ready, so that Windows 2000's text-mode Setup sees them; `0` turns the wait off, and a value above `30000` is `30000` | `0` | `30000` | `5000` | `5000` |
| `RdcUsbFirstEnumPortMs` | The longest one port may hold that wait, in ms, held to `RdcUsbFirstEnumWaitMs` | `0` | `RdcUsbFirstEnumWaitMs` | `2000` | `2000` |
| `RdcUsbTolerance` | The handling of controller faults, all together; `0` turns most of it off | `0` | `1` | `1` | `1` |
| `RdcUsbMaxTransferKB` | The largest UAS command, in KiB (a multiple of `4`; one that is not is `1024`) | `64` | `2048` | `1024` | `1024` |
| `RdcUsbInterruptMode` | How the controller's events arrive: `0` automatic, `1` the interrupt line only, `2` polling, `3` a message-signalled interrupt only, `4` a message-signalled interrupt using MSI4NT: on 2000 and XP and on NT 3.1 to 4.0 under WDMHOST, on 98 SE and ME run as `0` (see "Polling and message-signalled interrupts") | `0` | `4` | `0` | `0` |
| `RdcUsbMsiStrategy` | With `RdcUsbInterruptMode` `4`: `0` a spare interrupt taken for the controller, `1` the controller's own line borrowed, asserting that the line is physically the controller's alone | `0` | `1` | `0` | `0` |
| `RdcUsbMsiIsaIrq` | With `RdcUsbInterruptMode` `4`. Under `RdcUsbMsiStrategy` `0`: `0` the driver chooses the IRQ, else `3`, `4`, `5`, `6`, `7`, `10` or `11` that IRQ, or on 32-bit 2000 and XP an input from `24` to `255` with `RdcUsbMsiPools` `1` or `2` | `0` | `255` | `0` | `0` |
| `RdcUsbMsiShare` | With `RdcUsbInterruptMode` `4`. Under `RdcUsbMsiStrategy` `0`: the most controllers on one IRQ before another IRQ is taken: `1` every controller an IRQ of its own; `2` to `16` controllers share an IRQ up to that many, then the next takes a fresh one; `0` runs as `1`, a value above `16` as `16`, and `0xFFFFFFFF` as absent. On NT 3.1 to 4.0 under WDMHOST the value is ignored: the claim is always exclusive. The default is `8` | `1` | `16` | `8` | `8` |
| `RdcUsbMsiPools` | With `RdcUsbInterruptMode` `4`. Under `RdcUsbMsiStrategy` `0` on 32-bit 2000 and XP: `0` the ordinary IRQs, `1` the inputs above 23 only, `2` both | `0` | `2` | `0` | `0` (32-bit only) |
| `RdcUsbMsiInputFirst` | With `RdcUsbInterruptMode` `4`. With `RdcUsbMsiPools` `1` or `2`: the lowest input above 23 considered; `0` with `RdcUsbMsiInputLast` `0` is every input from 24 | `0` | `255` | `0` | `0` (32-bit only) |
| `RdcUsbMsiInputLast` | With `RdcUsbInterruptMode` `4`. With `RdcUsbMsiPools` `1` or `2`: the highest input considered; `0` with `RdcUsbMsiInputFirst` `0` is every input up to 255 | `0` | `255` | `0` | `0` (32-bit only) |
| `RdcUsbMsiInputBudget` | With `RdcUsbInterruptMode` `4`. With `RdcUsbMsiPools` `1` or `2`: how many different inputs above 23 may be asked for in one boot; `0` is 16 | `0` | `32` | `0` | `0` (32-bit only) |
| `RdcUsbPollIdleMs` | While polling, the period with nothing outstanding, in ms; `0` is `50`, and a value above `5000` is `5000` | `1` | `5000` | `50` | `50` |
| `RdcUsbPollActiveMs` | While polling, the shortest period with transfers outstanding, in ms (with only a mouse's or keyboard's periodic transfers outstanding, the endpoint's interval is used, held between this and the idle period); `0` is `1`, and a value above `RdcUsbPollIdleMs` is held to it | `1` | `RdcUsbPollIdleMs` | `1` | `1` |
| `RdcUsbPollFineTimer` | While polling at `RdcUsbPollActiveMs`, a finer system clock asked of Windows 2000 to 7 (98 SE and ME ignore it); off unless set: any value but `0` turns it on (see "Polling and message-signalled interrupts") | `0` | `1` | `0` | `0` |
| `RdcUsbWideMap` | Two pieces of a large bulk transfer on the controller at once (2000 to 7), only with `RdcUsbDmaStaging` set to `0`; any value but `0` is `1` | `0` | `1` | `0` | `0` |
| `RdcUsbSelectiveSuspend` | Selective suspend of idle devices when Windows asks. Selective suspend does not help across standby. A device that was selectively suspended or armed for wake is found again if standby re-initializes the controller | `0` | `1` | `0` | `0` |
| `RdcUsbSilentInstall` | Windows 98 SE and ME: `1` installs a device whose class is in the `SilentClasses` list (`HKLM\System\CurrentControlSet\Services\USB\SilentClasses`) with no wizard. A first install sets `1` by itself where that list already has USB disks and no value is set | `0` | `1` | `0` | `0` |
| `RdcUsbUsb2Bos` | A device declaring USB 2.1 or later is asked for its BOS descriptor at High or Full Speed, which tells Windows and the USB Tree's "can run faster" notice that it can run at SuperSpeed; `0` stops the request for every device, any other value is on. A device that refuses the request or does not answer it within 5 seconds is found without it | `0` | `1` | `1` | `1` |
| `RdcUsbResumeKeep` | Keep eligible devices on root ports when standby or hibernation re-initializes the controller. UAS and Bulk-Only drives, removable or fixed, can keep their drive letters and open files when their serial identity, capacity and LBA 0 match and the relevant keep policy is on. A changed or unverified medium, a hub and its devices, and a selectively suspended or wake-armed device are found again. A drive without a serial identity, a drive that could not finish its requests before the sleep, and a device with an audio or video stream open are also found again. `0` turns keep off | `0` | `1` | `1` | `1` |
| `RdcUsbResumeKeepBot` | Enable Bulk-Only drive keep under `RdcUsbResumeKeep` for hibernation (`1`), standby (`2`) or both (`3`). `0` turns Bulk-Only keep off. Only the two lowest bits count (`4` acts as `0`, `5` as `1`) | `0` | `3` | `1` on Windows 2000, `2` on XP through 10, `0` on 98 SE and ME | `1` on Windows 2000, `2` on XP through 10, `0` on 98 SE and ME |
| `RdcUsbStagePoolKiB` | The memory, in KiB, the driver sets aside at each start for the data of every transfer that passes through memory of the driver's own; more lets several fast drives move larger pieces at once. A value below `256` is `256`, above `16384` is `16384` | `256` | `16384` | `2048` | `2048` |
| `RdcUsbDmaStaging` | `1` passes the data of every transfer through memory of the driver's own, so that a controller that stops answering while removed or disabled lets every program's request finish; every transfer's data is then copied once more, which takes processor time and can lower the speed. `0` gives the controller the programs' own memory: no copy, but the programs' requests wait for ever when the controller cannot be shown to have stopped. Any value but `0` is `1` | `0` | `1` | `0` | `0` |
| `RdcUsbXhciEventRingTrbs` | The size of the controller's event ring, the queue every device's completions pass through: `256` the one-page ring; `1024` the larger ring, which lets a High Speed audio or video stream keep more requests queued (where the memory for it is not there, the controller uses the smaller ring). Any other value is `1024`; with no value, or an empty value with no type (`REG_NONE` of no data), it is `256`. A controller older than xHCI 1.0, such as an early ASMedia ASM1042, uses `256` whatever the value says | `256` | `1024` | `256` | `256` |
| `RdcUsbLinkKeep` | A UAS drive with a serial number kept as it was, its drive letter and the files open on it, when its SuperSpeed link drops and recovers (behind a hub or on a root port), instead of being removed and found again; every other device is found again. `0` turns it off, any other value is on | `0` | `1` | `1` | `1` |
| `RdcUsbSsFlapFallback` | A USB 3 device whose SuperSpeed link keeps failing (three resets within a minute, then a fourth failure) is moved to the USB 2.0 side of the same connector, or of its USB 3 hub, where it runs at High Speed; `0` stops resetting the link instead and leaves the device off until it is unplugged and plugged in again; any other value is on | `0` | `1` | `1` | `1` |
| `RdcUsbUsb2FlapGuard` | A USB 2, full-speed or low-speed device on a root port that disconnects and connects again over and over (by default six connects within ten seconds, a connect about every third of a second) is left alone for a pause (by default a minute) instead of being set up each time, so that Windows and Setup can settle; the controller logs it once, and the USB Tree marks the port "on hold". A connect after the pause, or after the device was gone for a second or more (a real unplug and plug), ends the hold. `0` keeps the earlier behaviour, a new enumeration at every connect; any other value is on | `0` | `1` | `1` | `1` |
| `RdcUsbUsb2FlapCount` | The number of connects on one root port within the window that start the hold. A value below `3` is `3`, above `50` is `50`. Read at each start of the controller | `3` | `50` | `6` | `6` |
| `RdcUsbUsb2FlapWindowMs` | The window, in milliseconds, in which that many connects count as a loop. A value below `1000` is `1000`, above `120000` is `120000`. Read at each start of the controller | `1000` | `120000` | `10000` | `10000` |
| `RdcUsbUsb2FlapBackoffMs` | How long, in milliseconds, a held root port is left alone. A value below `5000` is `5000`, above `3600000` is `3600000`. Read at each start of the controller | `5000` | `3600000` | `60000` | `60000` |
| `RdcUsbXhciCommandCheck` | The command-state checker, which reads a device's state before each command the driver gives the controller, and counts and logs what a controller that follows the xHCI specification to the letter would refuse. It changes nothing the driver does; the USB Tree's snapshot shows its counters (`StrictChecked`, `StrictViolations`, `StrictUndefined`, `StrictRefusals`) and log lines (`strict.*`). `0` turns it off, any other value is on | `0` | `1` | `1` | `1` |
| `RdcUsbXhciCommandTimeoutMs` | How long, in milliseconds, the driver lets the controller take over one command before it aborts it and, if the abort does not end it, resets the controller. A value outside the range, or not a number, is the default. Read at each start of the controller | `1000` | `60000` | `5000` | `5000` |
| `RdcUsbXhciExtendedTbc` | At controller start, 1 enables extended encoding for all isochronous transfers on supported controllers, allowing more bursts per interval. The default is 0 (off). | `0` | `1` | `0` | `0` |
| `RdcUsbXhciPacketAlign` | A bulk or interrupt transfer that reaches the end of an xHCI ring segment ends on a whole packet burst before it. `0` off: the ring is filled as in earlier versions; `1` (default) on the listed Renesas uPD720201 and uPD720202 controllers (`1912:0014`, `1912:0015`) only; `2` on every xHCI controller. Read at controller start. The Windows 9x boot driver RDCUMSBV cannot change it and uses the default `1`. Do not use `2` in a QEMU virtual machine that has a UAS disk (usb-uas): QEMU mishandles the empty entries this setting adds, so the disk stalls or QEMU itself stops. The default `1` does not use them on QEMU's own controller. | `0` | `2` | `1` | `1` |
| `RdcUsbXhciDoorbellReadback` | After each endpoint doorbell write the register is read back once. `0` off: no read-back, as in earlier versions; `1` (default) on the listed Renesas uPD720201 and uPD720202 controllers (`1912:0014`, `1912:0015`) only; `2` on every xHCI controller. Read at controller start. The Windows 9x boot driver RDCUMSBV cannot change it and uses the default `1`. | `0` | `2` | `1` | `1` |
| `RdcUsbCancelStatus` | The status a cancelled USB transfer reports to its device's driver: `1` as each Windows' own USB stack reports it (`0x00010000` on Windows 98 SE and ME, `0xC0010000` on Windows 2000 and later); `0` `0x00010000` on every Windows; `2` `0xC0010000` on every Windows. The transfer ends as cancelled at every value; any other value is `1` | `0` | `2` | `1` | `1` |
| `RdcUsbUnplugComplete` | What happens to the transfers a USB device still has outstanding when it is unplugged: `1` on Windows 2000 and later they are ended once Windows has been told the device is gone, so that a drive's removal need not wait for its driver's time-out, and on Windows 98 SE and ME they are held until the device's driver cancels them or Windows removes the device; `0` they are held on every Windows. Any other value is `1` | `0` | `1` | `1` | `1` |
| `RdcUsbFailedRetrySec` | When a controller has stopped after repeated failures, the seconds before the driver tries it again by itself; later waits double up to ten minutes; `0` never tries again; `1`, a value above `600` or one of another type is read as `5` | `0` | `600` | `5` | `5` |
| `RdcUsbXhciStreamDequeueRepair` | The UAS stream check after a cancelled command: `1` repairs, setting a stale stream again or resetting a drive whose stream is untrusted; `0` checks and logs only (`cfg.deq.*` in the log, the `StreamDeq*` counters in the snapshot). Leave it at `1` | `0` | `1` | `1` | `1` |
| `RdcUsbXhciStreamDequeueAvoid` | A UAS drive on a controller that moves another of the drive's streams when it is told where a cancelled command's stream goes on (the Intel 7 Series, `8086:1E31`): that command is not sent, and the UAS driver recovers the drive itself, which Windows does not see as a removal. `1` on the listed controllers, `2` on every controller **at your own risk**, `0` off: the drive is checked, and removed and found again | `0` | `2` | `1` | `1` |
| `RdcUsbDeviceIsolation` | What the driver does when a device stops answering while plugged in: `1` on the listed controller, the Intel 7 Series (`8086:1E31`), the device is removed and its port put on hold, and the other devices on the controller keep working; on other controllers, as `0`. `0` the whole controller is reset, which removes every device on it for a moment. `2` as `1` on every controller, **at your own risk** | `0` | `2` | `1` | `1` |
| `RdcUsbAcpiTables` | Windows 98 SE and ME: the computer's firmware (ACPI) tables read when the USB Tree saves them; `0` refuses it, any other value allows it; 2000 and later ignore it | `0` | `1` | `1` | `1` |

Windows keeps `RdcUsbIsoQueueMs` at 0 and always uses the standard queue size for isochronous transfers, such as USB audio. The drivers do not read this setting from the registry.

## Hardware quirks, each for a particular controller or chipset

| Value | What it sets | Minimum | Maximum | Default when absent | Written by the INF |
|---|---|---|---|---|---|
| `RdcUsbIntelPortSwitch` | The Intel 7/8/9-series port switchover (see below): `0` off; `1` on for the listed Intel controllers; `2` on any Intel xHCI controller **at your own risk**; another number is `1` | `0` | `2` | `0` | `1` |
| `RdcUsbIntelPortSwitchSetup` | Whether the port switchover waits while Windows Setup runs (2000 and later): `0` automatic; `1` bypass, the connectors moved whatever Windows says; `2` never moved while the switchover is on, at shutdown included; another number is `0` | `0` | `2` | `0` | `0` |
| `RdcUsbIntelPortSwitchReady` | 2000 and later: the port switchover's first-session check's own note, set by the driver; read only from each controller's own key, never machine-wide (see below) | `0` | `1` | `0` | `0` (2000 and later, and NT 3.1 to 4.0) |
| `RdcUsbIntelIrqRoute` | The Intel 7/8/9-series interrupt routing repair (see below): `1` the Dell Latitude E7250 only, `2` any of the listed Intel chipsets, `0` report only | `0` | `2` | `1` | `1` |
| `RdcUsbIntelNoRouteIrq` | 2000, XP and XP x64: the chipset's interrupt line offered for a USB 3 controller the firmware gives none (see below): `1` the listed computers, `2` any of the listed Intel chipsets, `0` never (the controller is polled). Read when Windows first finds the controller | `0` | `2` | `1` | `1` |
| `RdcUsbIntervalCap` | Interrupt endpoints polled at least every 32 ms: `1` on AMD controllers and the ATI Navi10's USB-C controller (`1002:7316`), `2` on every controller, `0` off | `0` | `2` | `1` | `1` |
| `RdcUsbXhciAvgTrbEsit` | A comparison switch for interrupt endpoints; leave it at `0` unless comparing | `0` | `1` | `0` | `0` |
| `RdcUsbUsb2HubSpeedFallback` | The standard speed ID for a Low- or Full-Speed device behind a hub where the controller's USB 2.0 speed table names neither (the VIA VL805); `0` turns it off | `0` | `1` | `1` | `1` |
| `RdcUsbXhciAccept096` | Controllers below xHCI 1.0 started (the 0.96 NEC/Renesas uPD720200 and uPD720200A, ASMedia ASM1042), driven as 1.0 ones but for the fields Linux writes differently on them; `0` refuses them (Code 10) | `0` | `1` | `1` | `1` |

## Linux's controller quirks

Each is for the controllers Linux's xHCI driver names: `0` off, `1` the controllers Linux lists for it, `2` every controller where the row says so.

| Value | What it sets | Minimum | Maximum | Default when absent | Written by the INF |
|---|---|---|---|---|---|
| `RdcUsbXhciMsiAvoid` | Vista and 7: never a message-signalled interrupt, the line or polling instead; `2` on every controller | `0` | `2` | `1` | `1` |
| `RdcUsbXhciStreamsOff` | No UAS streams: Bulk-Only, or UAS without streams at USB 2.0; `2` on every controller | `0` | `2` | `1` | `1` |
| `RdcUsbXhciResumeReinit` | After standby or hibernation the controller is started afresh instead of restored, and its devices found again but those `RdcUsbResumeKeep` keeps; `2` on every controller | `0` | `2` | `1` | `1` |
| `RdcUsbXhciIntelShutdownToEhci` | At shutdown, the Intel switchable connectors handed back to the USB 2.0 (EHCI) controller, whatever `RdcUsbIntelPortSwitch` says; `2` is read as `1` | `0` | `1` | `1` | `1` |
| `RdcUsbXhciShutdownReset` | At shutdown, the controller reset once it has halted; `2` on every controller | `0` | `2` | `0` | `0` |
| `RdcUsbXhciSuspendHaltDelay` | A 1.5 ms pause before the controller is halted for standby; `2` on every controller | `0` | `2` | `1` | `1` |
| `RdcUsbXhciSuspendHaltTimeout` | Up to 640 ms, not 32 ms, for the controller to halt for standby; `2` on every controller | `0` | `2` | `1` | `1` |
| `RdcUsbXhciAsmediaFlowControl` | ASMedia's flow-control setting after each start, recovery and resume; `2` is read as `1` | `0` | `1` | `1` | `1` |
| `RdcUsbXhciTiIntervalCap` | High-Speed and faster interrupt endpoints polled at least every 8 ms; `2` on every controller | `0` | `2` | `1` | `1` |
| `RdcUsbXhciStuckLinkReset` | After a resume, a USB 3 port stuck in its link's Polling state reset; `2` on every controller | `0` | `2` | `1` | `1` |
| `RdcUsbXhciStreamRingPad` | Spare memory after each block of UAS stream rings; `2` on every controller | `0` | `2` | `1` | `1` |
| `RdcUsbXhciControlLinkNoOp` | A SuperSpeed control transfer kept from straddling the end of its ring; `2` on every controller | `0` | `2` | `1` | `1` |
| `RdcUsbXhciIsochSpuriousSuccess` | A false "success" after an audio packet's error ignored; `2` on every controller | `0` | `2` | `1` | `1` |
| `RdcUsbXhciAmdSuspendBitClear` | One AMD register bit cleared before standby; `2` is read as `1` | `0` | `1` | `1` | `1` |

## The driver's log

| Value | What it sets | Minimum | Maximum | Default when absent | Written by the INF |
|---|---|---|---|---|---|
| `RdcUsbLogVerbosity` | How much the driver's log keeps, read by the USB Tree (its driver log and its snapshot): `0` off; `1` the log, the counters, the port status changes and the snapshot's port register table; `2` adds kernel memory addresses, for a maintainer's report. A value above `2` is read as `2` | `0` | `2` | `1` | `1` |
| `RdcUsbLogDebugView` | The log sent to DebugView as well; any value but `0` is `1` | `0` | `1` | `0` | `0` |

## Polling and message-signalled interrupts

A controller with no interrupt pin is polled instead of refused, and so is one whose line the driver sees raised and never delivered. On Windows Vista and 7 the controller may use a message-signalled interrupt (MSI or MSI-X) instead of its line: on x64 directly, on 32-bit through the helper driver `rdcuhlpr.sys`, which starts at boot. RDC Setup asks for a restart when a driver it installs is waiting for the helper to load, or when Setup replaces the helper image.

`RdcUsbInterruptMode` chooses how the controller's events reach the driver:

`0`: if Windows grants a line that cannot be connected, the controller is polled; `1`: the start fails instead.

- `0` (default, automatic) picks, in this order: on Vista and 7, a message-signalled interrupt where Windows grants one and it connects, except on a controller `RdcUsbXhciMsiAvoid` applies to, which takes the line or is polled; the controller's interrupt line, where it has one and Windows assigned it; polling, where there is no interrupt pin, none assigned, or a granted message that could not connect. After the start, a line the driver sees raised that never reaches it switches to polling by itself.
- `1`: the interrupt line only. With no line, the controller fails to start (Code 10). On Vista and 7 the line is asked for, and a controller given a message instead fails to start.
- `2`: always poll, at the cost of more processor wake-ups. Use it for an interrupt that fails in a way the driver cannot see in the controller's registers. On Windows 98 SE it is also the way round an IRQ that another device holds raised with no working driver, which makes Windows crawl or freeze once any driver uses that IRQ: under `2` the driver connects no interrupt, so Windows leaves the IRQ masked, and USB keeps working, as long as no other working driver uses the IRQ.
- `3`: a message-signalled interrupt only (Vista and 7). It fails to start when none is granted or it cannot be connected, which on 32-bit means `rdcuhlpr.sys` is not running. Windows 98 SE, ME, 2000 and XP have no message-signalled interrupts, so `3` always fails there.
- `4`: a message-signalled interrupt using MSI4NT on 2000, XP and XP x64, which have none of their own. Automatic never chooses it. It has no fallback: where the message cannot be connected, or is lost while the controller runs, the controller does not start or stops (Code 10), and a keyboard or mouse on it stops working until the value is set back; if Windows does not start, "Last Known Good Configuration" (F8) brings the earlier value back.

  On 98 SE and ME a `4` runs as `0`.

  On Vista and later a `4` keeps the controller from starting.

  On 2000, XP and XP x64, a value of `RdcUsbMsiStrategy`, `RdcUsbMsiIsaIrq`, `RdcUsbMsiPools`, `RdcUsbMsiInputFirst`, `RdcUsbMsiInputLast` or `RdcUsbMsiInputBudget` that the driver reads and cannot use (outside its row's range, an IRQ or input its row does not allow, or a first input above the last) keeps the controller from starting too; `0xFFFFFFFF` in any of them is read as absent, `0`.

  The values that go with it (`RdcUsbMsiStrategy` and those after it in the table) are marked there the same way.

  Under `RdcUsbMsiStrategy` `0` the interrupt arrives through an IRQ the driver takes for the controller, not the line Windows assigned, which is left unused: Device Manager still lists that line. Under `RdcUsbMsiStrategy` `1` the controller's own line is used: setting it asserts that no other device is physically wired to that line. The default `0` makes no private-line assertion. The driver refuses to start the controller where the applicable Windows records or the other PCI devices' registers show another device on it.

- Any other value runs as `0`.

On NT 3.1 to 4.0 under rdc-winwdm's `WDMHOST.SYS`, `RdcUsbInterruptMode` `4` (xHCI98's `XhciInterruptMode` `4`) lets the library decide support. Class 4 requires WDM 1.10, `PsGetVersion` major 3 or 4, and resolved `KeSetSystemAffinityThread`, `KeQueryActiveProcessors` and `KeGetCurrentProcessorNumber`. The library checks the HAL, local APIC and processor arrival. On Standard PC (`hal.dll`, NT 3.1 included), the PIC path requires an active-processor mask of exactly `1h`.

`RdcUsbMsiStrategy` `0` takes a spare IRQ for the controller through the system's own resource report (`IoReportResourceUsage`, which WDMHOST supplies), and the claim is exclusive there whatever `RdcUsbMsiShare` says: a second controller needs a line of its own.

A line another driver already holds is normally rejected and the next candidate is tried; the controller does not start when no usable candidate remains, or when a reservation that was made cannot be withdrawn (the claim is then kept for the boot and the controller is refused later). The processor needs a local APIC, or the library has no message path and the start is refused.

Not supported there: a shared claim, the upper input pool, and recovery from a crash of the hosted driver before it releases its claim (the line stays held until the next boot).

Strategy `1` is the alternative: the physical line must be private; WDMHOST reports interrupt resources shared, and that report provides no evidence of physical privacy. Under strategy `1` only, the driver omits the unavailable NT 5 PnP resource-map check on major 3 or 4 with all three names resolved, retaining the PCI sharing scan and its unreadable-walk refusal.

On eligible hosted older NT systems, the library publishes snapshots and history under `HKLM\HARDWARE\msi4nt-state`; class 0 publishes nothing. The event history is also readable through `MsgIrqReadHistory`. A PIC-mode message whose line was connected level-sensitive earlier in the same boot may be delivered late by the library's recovery thread; connecting through the library first, or restarting before doing so, avoids that condition.

`RdcUsbPollIdleMs` and `RdcUsbPollActiveMs` set the polling periods. Windows runs the timer no faster than its clock allows.

`RdcUsbPollFineTimer` asks Windows 2000, XP, Vista and 7 to run their clock at `RdcUsbPollActiveMs` while the driver polls at that period. It gives the request back when it stops polling that fast (one idle period after the last transfer), and when the controller sleeps or stops. It applies only while the controller is polled. On 32-bit Windows it comes through `rdcuhlpr.sys`, so on 2000 and XP it starts at the first boot after the install. Windows 98 SE and ME keep their clock. It is off by default because, while the finer clock is held, the system clock can fall behind real time and USB keyboard input can be lost.

On Vista and 7 the line can also be asked for with `MSISupported` `0` under `Interrupt Management\MessageSignaledInterruptProperties` in the controller's hardware key (`Device Parameters`), then a restart.

## The Intel 7/8/9-series port switchover

On Intel 7-, 8- and 9-series chipsets (Ivy Bridge to Broadwell) and C610/X99, each switchable connector, usually a blue one, is wired to both the USB 2.0 (EHCI) and the xHCI controller. With the firmware's USB 3.0 setting on Auto, or no setting at all, those connectors start on the USB 2.0 controller, and a USB 3 drive on them copies only at USB 2.0 speed.

`RdcUsbIntelPortSwitch` lets the driver move them to the xHCI controller at each start and resume, and hand them back when the controller is disabled or removed, or the machine shuts down. The hand-back writes only the registers the driver itself wrote.

- `0`: off. The connectors stay where the firmware put them, except that at shutdown, on the Intel 7 Series and two of the 8 and 9 Series chipsets, the driver still hands them back to the USB 2.0 controller (`RdcUsbXhciIntelShutdownToEhci`). At `0` `RdcUsbIntelPortSwitchSetup` is not read.
- `1` (written by the INF): on, for Intel xHCI device ids `1E31`, `8C31`, `9C31`, `8CB1`, `9CB1` and `8D31`, but never on a Sony VAIO with subsystem id `104D:90A8`, which Linux records as unable to switch, or where the subsystem id cannot be read. With the value missing or not a `DWORD`, the switchover is off, as during text-mode Setup.
- `2`: on any Intel xHCI controller, listed or not. **At your own risk**: on a chipset without these registers (every Intel chipset from the 100-series on) the driver writes registers of unknown meaning. Use it only for an unlisted Intel chipset with both EHCI and xHCI.

A device on a switchable connector under a running USB 2.0 driver is disconnected there when this driver starts, so do not have a drive busy on a blue connector at that moment.

**While Windows Setup runs (2000 and later).** The driver does not move the connectors while Windows says Setup is in progress or that cannot be read, in Windows PE, or (Vista and later) before Windows reports its installation complete, and not in the Windows session in which the switchover was first turned on for the controller: they can move at a later start of Windows. A start that is held writes nothing to the connectors' registers for as long as the controller runs, at shutdown included.

`RdcUsbIntelPortSwitchSetup` changes this: `1` moves the connectors at every start where nothing else stops it, which also removes the protection during Windows Setup (on 98 SE and ME it is the same as `0`); `2` writes nothing to the connectors at all while the switchover is on.

Do not rely on the automatic switchover for a drive Windows starts from, or keeps its system on, when that drive is on a shared connector: on some computers Windows' installation state cannot be read at some starts and can at others, so the drive can be on one controller at one start and on the other at the next. Use a connector that is always on one controller, or choose a fixed setting.

`RdcUsbIntelPortSwitchReady` is the driver's own note, in each controller's driver key: `0` until a start of the driver has found the switchover on for that controller and could tell its Windows session from an earlier one (on 32-bit Windows that needs `rdcuhlpr.sys` running), then `1`; only an exact `1` counts. Nobody needs to set it. An image of Windows made from a computer whose driver had already run carries the `1`; set it to `0` in the image to have the deployed computers' first session held as well.

## The Intel 7/8/9-series interrupt routing repair

Two chipset registers decide which interrupt line the xHCI controller's interrupt reaches. Some firmware points them at a different line from the one it tells Windows: the Dell Latitude E7250 sends it to IRQ 16 while Windows listens on IRQ 21, so every USB device on it is slow or stops.

`RdcUsbIntelIrqRoute` lets the driver read those registers at each start and resume and point the interrupt at the line Windows assigned: `0` reads and reports only; `1` acts only on the E7250 (`8086:9CB1`, subsystem `1028:062D`, chipset `9CC3`); `2` on any of the six Intel controllers listed under the port switchover, each with one of its own chipset ids.

It writes nothing on any other controller, or where a check of an id, a register or the interrupt Windows gave fails, nor when the controller uses a message-signalled interrupt or is polled; on 2000 to 7 it writes nothing when Windows gave the controller an interrupt below 16. The snapshot's interrupt routing section, and at `RdcUsbLogVerbosity` `2` the `pirq.` records, say what it read and did.

## An interrupt where the firmware gives none

Some HP EliteBooks give Windows XP and XP x64 no interrupt for their USB 3 controller. On 2000, XP and XP x64, `RdcUsbIntelNoRouteIrq` lets the driver also offer Windows the interrupt line the chipset really routes the controller to, read from two chipset registers, before falling back to polling. A line the firmware does give is always taken first.

On 32-bit 2000 and XP that line is the chipset's when the Computer entry in Device Manager is "ACPI Uniprocessor PC" or "ACPI Multiprocessor PC"; with "Advanced Configuration and Power Interface (ACPI) PC" or "Standard PC" Windows has no such line, and the controller is polled.

On these computers the BIOS also leaves the USB 3 ports on the USB 2.0 controllers under XP: `RdcUsbIntelPortSwitch` must be `1` for the ports to reach the USB 3 controller.

Under Windows 2000 on the listed computers the driver asks Windows for no interrupt at all for the USB 3 controller and polls it, whatever `RdcUsbInterruptMode` says (`1` and `3` then fail to start, Code 10): with an ACPI computer type, a request that carries the interrupt stops Windows 2000 at start with STOP 0x000000A5 on these computers. `RdcUsbIntelNoRouteIrq` `0` brings that stop back, so use it there only with the "Standard PC" computer type.

- `0`: never offer it; the controller is polled.
- `1` (default): only on the listed computers: the HP EliteBook 8470p and 8470w, 8570p, 8570w, 8770w and 2570p (the USB 3 controller's subsystem `103C:179B`, `103C:17A7`, `103C:17AB`, `103C:17DF`, `103C:176B` or `103C:176C`).
- `2`: on any of the Intel controllers listed under the port switchover, each with one of its own chipset ids.

## The test build's values

Only the test build of the driver (the `qemu` flavour, which is never published) reads these values; the release build has no code that reads them, and the INF writes none of them. Each is a `DWORD`, read at every start like the driver's own settings (the machine-wide key first, then the controller's key) unless its entry says otherwise; absent, of another type, or a number its entry does not name, it does nothing. Most simulate faults or controller conditions.

- `RdcUsbQemuInject`: a fault injected at run time. Read about once a second by a thread of its own, so a script can fire a fault by writing it. Bits 31:24 are a sequence number: a fault fires when it differs from the last one seen, and the value in the key at a start never fires. Bits 23:16 are the fault, bits 15:8 a root port (`0` the first that fits) and bits 7:0 the fault's argument; the fault `FF` withdraws the one in force.
- `RdcUsbQemuStartHold`: the milliseconds, at most `3000`, for which the start holds back the controller's event handling, so that a device present at boot meets a busy command engine at its first command.
- `RdcUsbQemuMapGrant`: a number of map registers below the number Windows grants, to which every transfer is cut instead; `0`, or a number at or above the grant, leaves the grant.
- `RdcUsbQemuBigRefuse`: `1` refuses every large stream block, so each streams endpoint opens with small rings.
- `RdcUsbQemuIsoRing`: `1` makes every isochronous pipe that reserves bandwidth a candidate for a ring page of its own, not only those serviced more than once a frame.
- `RdcUsbQemuPsiE460`: exactly `1` makes the controller's USB 3 speed table read as the Lenovo ThinkPad E460's.
- `RdcUsbQemuHciVersion`: `0x0001` to `0xFFFE` is taken as the controller's xHCI version in place of the one its register gives.
- `RdcUsbQemuEventRing`: `1` places the event ring in the controller's own memory block, `2` takes the 32 KiB route whatever that block's placement, `3` reads both requests as refused, leaving the 256-entry ring.
- `RdcUsbQemuNoInterrupt`: `1` makes the start see no interrupt resource and pin `0`.
- `RdcUsbQemuPinUnreadable`: `1` makes the read of the interrupt pin fail.
- `RdcUsbQemuDeadLine`: N + 1 (at most `100001`) makes the interrupt line read as dead N milliseconds after the start (at once for `1`).
- `RdcUsbQemuMsgConnectFail`: `1` fails the connection of a message-signalled interrupt without asking Windows for it. Read from the controller's key.
- `RdcUsbQemuMsg4Fail`: under `RdcUsbInterruptMode` `4` on 2000, XP and XP x64, steps of the message-signalled interrupt made to fail as a configuration space that stops answering does: bit 0 the disconnect at a release, bit 1 the re-arm after a resume, bit 2 the disconnect at a query-stop, bit 3 the reconnect at a cancelled stop.
- `RdcUsbQemuMsi86NoStrip`: `1` keeps the driver from rewriting the interrupt resources Windows offers on 32-bit 2000 and XP. Read when the controller is added and at every start, from the controller's key.
- `RdcUsbQemuMsi86InjNoLine`: `1` removes every interrupt line from the resources Windows offers, so that only a message-signalled interrupt is left. Read when the controller is added and at every start, from the controller's key.
- `RdcUsbQemuNoRouteGsi`: on 2000, XP and XP x64, the interrupt number offered in place of the one `RdcUsbIntelNoRouteIrq` reads from the chipset.
- `RdcUsbQemuLineConnectFail`: `1` makes the connection of the interrupt line fail.
- `RdcUsbQemuNoRouteListed`: `1` takes the emulator's controller as one of the computers `RdcUsbIntelNoRouteIrq` lists, `2` the same with the chipset read ending as a failed mapping.
- `RdcUsbQemuStripFail`: `1`, `2` or `3` makes the removal of the interrupt resource fail for want of memory, for a refused shape or for a refused walk.
- `RdcUsbQemuTmrDelayMs`: the milliseconds, at most `10000`, the finer system timer's thread sleeps before each change of the timer, so that the change is still under way while a power request or the stop goes on.
- `RdcUsbQemuSuspHoldDx`: `1` makes selective suspend leave a device's pending power-down request for the controller's stop to meet. Windows' own shutdown request is held as well, so shutdown waits: clear the value before shutting down.
- `RdcUsbQemuPswModel`: exactly `1`, on the emulator's `qemu-xhci` controller (PCI `1B36:000D`) only, makes the Intel port switchover take that controller as one of the Intel controllers it lists.
- `RdcUsbQemuRetryScale`: `2` to `600` divide the intervals of the failed controller's retry (the first wait, the ceiling, the clean run and the ten minutes of the storm limit) by that number, each at least one tick; above `600` is `600`.
- `RdcUsbQemuHlprInject`: read by the test build of the x86 helper `rdcuhlpr.sys` (32-bit Windows 2000 to 10) once, when it loads at boot, and from its own service key alone, `HKLM\SYSTEM\CurrentControlSet\Services\rdcuhlpr\Parameters`, not from the controller's or the machine-wide key. It makes the helper fail in one of the ways the driver must survive: `1` the helper does not load; `2` it refuses the driver's query; `3` it answers as the next version of its interface would; `4` its answer stops short of the timer's address; `5` it offers message-signalled interrupts with no way to disconnect them; `6` its answer carries the wrong signature; `7` it offers no finer timer; `8` it offers the timer with no address; `9` it offers no message-signalled interrupts; `10` it offers no routine lookup. Any other number does nothing.
- `RdcUsbQemuClearBme`: a machine-wide DWORD for the qemu flavour. A nonzero value clears PCI Bus Master Enable before a start that grants the core permission to restore it. The default is `0`. On Windows 98 SE and ME, enable log verbosity `1` and the DebugView sink to capture the start notes on port E9h.
- `RdcUsbQemuStartFailLate`: any value but `0` fails the controller's start just after its idle callback thread is made. Read from the machine-wide key only.
- `RdcUsbQemuThreadRefCtl`, `RdcUsbQemuThreadRefCb`, `RdcUsbQemuThreadRefReader`: that many attempts, at most `1000`, to take a reference to the controller's thread, its idle callback thread and the fault trigger reader thread at their start are counted as failed. Read from the machine-wide key only.
- `RdcUsbQemuThreadExitSleep`: on 98 SE and ME, the milliseconds, at most `10000`, the controller's thread sleeps at its end between its signal and its exit. Read from the machine-wide key only.
- `RdcUsbQemuThreadExitOld`: on 98 SE and ME, exactly `1` ends the controller's thread in the earlier way, for comparison. Read from the machine-wide key only.
- `RdcUsbQemuBotDelayMs`: the milliseconds, at most `30000`, by which the reopening of a Bulk-Only drive kept across a restart of the controller is delayed.
- `RdcUsbQemuStagePool`: the most slabs the staging pool may hold; `0` none, a number at least the usual count leaves that count.
- `RdcUsbQemuStageFault`: the staging faults, by bit: bit 0 reports every stop's quiesce as not proven; bit 1 (98 SE and ME) copies through a window even a buffer with a system address; bits 15:8 fail that many window mappings (`255` every one); bit 2 arms the hold without its proof; bit 3 logs each request until Windows restarts; bits 19:16 the state the hold keeps; bits 4 to 7 add waits of 500 ms and 3 s (6 s and 75 s with bits 6 and 7) between a removed device's abort and its release and between a device report and its claim; bits 20 and 21 drain at each device report (bit 20) or between the report and its claim (bits 20 and 21); bit 22 records an abort point for every pipe at each report.
- `RdcUsbQemuStageMapProbe`: at the first copy through a window, that many window mappings (at most `0x8000`) of the copy's span are made, up to the first that fails; the count is reported on the test build's debug port and the mappings are released.

The connection manager's test build reads these, in the Thunderbolt or USB4 controller's driver key, at each start:

- `RdcUsbCmQemuIrqDead`: after that many interrupts the ring interrupt is taken as dead, so that the fall back to polling can be read; `0` never.
- `RdcUsbCmQemuFailD0`: which power-up of the controller to the working state, counted from `1`, is taken as failed though it succeeded; `0` none.
- `RdcUsbCmQemuFailReenum`: on 98 SE and ME, how many of the calls that look at the tunnel ports again are taken as failed before they are made.
- `RdcUsbCmQemuUnitStop`: on 98 SE, how many passes that write the bridges' set-up back are stopped after the upstream port, so that the path for a doubtful pass can be read.
- `RdcUsbCmQemuOscNoClear`: `1` leaves the USB4 handover's marker `RdcUsbCmOscPending` where a start sets it, so that a guest stopped after the start stands for a start that never finished.
- `RdcUsbCmQemuEcamFault`: a fault in the USB4 handover's look at PCI Express configuration space: `1` its base taken 1 MB too high, `2` the firmware's table of it taken as absent.
- `RdcUsbCmQemuWakePowerUpForce`: nonzero treats every device behind a tunnel, at every wake, as if its power-up had failed, so that `RdcUsbCmWakePowerUp`'s path runs.
- `RdcUsbQemuThreadRefCm`, in `HKLM\System\CurrentControlSet\Services\RdcUsb` alone: on NT, that many failed attempts are made to take a reference on the connection manager's thread before the real one, so that the retry can be read.

On Windows 8.1 and Server 2012 R2 amd64, the connection manager's QEMU
flavour reads these REG_DWORD values once at driver load under
`HKLM\System\CurrentControlSet\Services\RdcUsb`. Both default to `0`.

- `RdcUsbCmQemuForceQueuedRelease` queues the kept child's destruction through its work item when nonzero, including when its final release occurs at PASSIVE_LEVEL. The log records `cm.kept.queued`, then `cm.kept.work` and `cm.kept.final`.
- `RdcUsbCmQemuFailWorkItemAlloc` makes the next N kept-child preparations for new PDOs under an active tunnel port take the work-item allocation refusal path. Each refusal records `cm.kept.allocfail` and deletes the unattached device.

`cm.kept.switch` records the settings just before a kept-child work-item allocation decision. Bit 31 is the force-queue flag, and bits 15 through 0 are the low 16 bits of the remaining refusal count before the attempt.

The test build of USB4 networking's NDIS 5 miniport, `rdcunet.sys`, reads these, in the network adapter's own driver key, when the adapter starts:

- `RdcUsbQemuThreadRefNet`: on 2000 and later, that many attempts, at most `1000`, to take a reference to the adapter's worker thread at its start are counted as failed, so that the retry can be read.
- `RdcUsbQemuThreadExitSleep`: on 98 SE and ME, the milliseconds, at most `300000`, the worker thread sleeps at its end between its signal and its exit.
- `RdcUsbQemuThreadExitOld`: on 98 SE and ME, exactly `1` ends the worker thread in the earlier way, for comparison.

## What the driver writes itself

None of these is a setting, and the INF writes none of them.

- `RdcUsbMode4Refusal`, a `REG_BINARY` the driver writes in the controller's driver key, on 2000 and later, when `RdcUsbInterruptMode` `4` keeps the controller from starting. It holds why: the reason, the status of the message-signalled interrupt's connection, the `RdcUsbMsi...` values as the driver read them, for a claimed IRQ each IRQ's reason, the time, the driver's version and the controller's PCI location. The next start that `RdcUsbInterruptMode` `4` does not refuse marks it cleared. On 98 SE and ME it is never written. Nobody sets it and the INF does not write it; changing or deleting it changes nothing the driver does.
- `RdcUsbIntelPortSwitchResult`, a `REG_BINARY` the driver writes in an Intel controller's driver key at each start the port switchover applies to: what decided the switchover at that start (each Windows Setup value as read, the Windows PE tests, the image state, the first-session check, where `RdcUsbIntelPortSwitch` and `RdcUsbIntelPortSwitchSetup` were set, and the time). The driver never reads it back; changing or deleting it changes nothing the driver does. The USB Tree shows it for a controller that is not running.
- `RdcUsbStartFailure`, a `REG_BINARY` that `rdcuxhci.sys` and `rdcuehci.sys` write in a controller's driver key when its start fails: which step failed, the start's status, the step's own codes, the register window and the interrupt Windows gave the controller, where the driver had read those grants, the driver's version and the failed starts in a row, and the step's name as text after the magic `RSFR`. It is written again at each failed start; a start that succeeds after a failure writes it again marked cleared. The EHCI driver also clears it when it leaves a controller alone because `RdcUsbDisableControllers` disables its type. The USB Tree shows it for a controller that is not started, even where Windows has removed the driver from it. Nobody sets it and the INF does not write it. Changing or deleting it does not change how a start proceeds. If you delete it, the next successful start has no record to clear. The first 96 bytes contain sixteen little-endian 32-bit fields, starting with `RSFR`, and a 32-byte, NUL-padded ASCII step name. Version 2 keeps that layout and adds space for xHCI register and port-mapping diagnostics.
- `RdcUsbIntelPortSwitchSession`, a key the driver creates under the controller's driver key on 2000 and later, as a volatile key (Windows keeps it in memory and removes it at a restart), with one `DWORD`, `RdcUsbReadyAtStart`: whether the switchover had been on for the controller before this Windows session began. The driver reads it back at the later starts of the same session. No install can write it, since the key exists only while Windows runs. A key of that name that is not volatile (made by hand, or copied by a tool) holds the switchover at every start: delete the key, then restart Windows.

## The USB 2.0 controller driver's settings

`rdcuehci.sys` (Windows 98 SE, ME, 2000 and 32-bit XP; `rdcuehci.inf`) reads these nine and the installer's record `RdcUsbEhciSystemOwn`, each a `DWORD` (the eight in the driver key, on Windows 95, four bytes of binary, as the [USB 2.0 section](settings-ehci.md) explains), and no other; `RdcUsbEhciSystemOwn` is written by the installer into the service key, not by the installation, on Windows 98 SE to 10.

The [USB 2.0 section](settings-ehci.md) gives the full details; this is its table, so that every setting of every driver here is on this page.

**Where.** The driver reads `RdcUsbLogVerbosity` as `rdcuxhci.sys` reads it: from `HKLM\System\CurrentControlSet\Services\RdcUsb` first, and from the controller's driver key when that key does not hold it.

It reads every other value from the controller's driver key first (the key "Where the values are" above names for the system). It reads from `HKLM\System\CurrentControlSet\Services\RdcUsb`, the key for every controller at once, when the driver key holds no usable number. A `DWORD` or four bytes of binary is a usable number. A usable number in the controller's driver key wins, including one the INF wrote.

This is the reverse of `rdcuxhci.sys`, where the machine-wide value wins.

`RdcUsbEhciSystemOwn` is read from the driver's service key alone, as its row says. A value that is missing, or neither a `DWORD` nor four bytes of binary, keeps its default.

The values are read each time a controller starts: restart Windows, or disable and enable the controller in Device Manager, after changing one. Each controller keeps the values it read from its own driver key at its own start, so two controllers may run with different values; the logging level alone is one for all the driver's controllers, and the controller started last sets it.

In the driver key the number `NNNN` is the one the controller's Device Manager entry names as its driver key (its `Driver` value, as `USB\0000` on Windows 95 or `{36FC9E60-C465-11CF-8056-444553540000}\0003` on Windows 2000 and XP; the USB Tree's details show it as "Driver key:").

Its `DriverDesc` is "USB 2.0 Enhanced Host Controller (RDC)", or on Windows 95 and NT 3.1 to 4.0 for a USB 1.1 controller "USB Universal Host Controller (RDC)" or "USB Open Host Controller (RDC)".

The USB Tree Settings window and `/set` write a DWORD to the controller
driver key on Windows 95, 98 SE, ME, 2000 and XP. On NT 3.1 to 4.0
the hosted PCI keys are under
`HKLM\System\CurrentControlSet\Services\WDMHOST\Devices`. Both routes
can create and write the machine-wide `Services\RdcUsb` fallback after
a complete host walk finds no controller bound to `rdcuehci`. They
refuse an ordinary EHCI change when a controller's key is unresolved
or the host can replay installation defaults over its key. A usable
controller value takes precedence over the fallback. Logging level
writes `RdcUsbLogVerbosity` to `Services\RdcUsb` on legacy NT. The
saved reports show both EHCI sources and the effective reading.

| Value | What it sets | Default when absent | Written by the INF |
|---|---|---|---|
| `RdcUsbLogVerbosity` | How much the driver logs, on the scale of the USB 3 controller driver's `RdcUsbLogVerbosity`: `0` off; `1` the log; `2` adds the most detailed lines. A value above `2` is read as `2`. One level for every controller the driver serves: the one started last sets it. The USB Tree reads the log | `1` | `1` |
| `RdcUsbVendorConfig` | `1` chooses a device's vendor-specific configuration where its first is a CDC network one (ECM or NCM) and it has another; `0` keeps the first configuration | `1` | `1` |
| `RdcUsbDisableControllers` | Controller types left alone, added together: `1` UHCI, `2` OHCI, `4` EHCI, `8` xHCI. On Windows 98 SE, ME, 2000 and XP this driver drives EHCI controllers alone, so only `4` has an effect there: with it, the driver leaves its controllers alone; on Windows 95 and NT 3.1 to 4.0, where it also drives UHCI and OHCI controllers, `1` and `2` take effect too | `0` | `0` |
| `RdcUsbUsb3Hubs` | `1` uses a USB 3 hub's SuperSpeed part; `0` its USB 2 part only. Behind a USB 2.0 controller a USB 3 hub works as a USB 2 hub either way | `1` | `1` |
| `RdcUsbHubMultiTt` | How a high-speed (USB 2.0) hub that has a transaction translator for each of its ports is run: `0` with one translator for all its ports, so that full- and low-speed devices behind the hub share one; `1` with a translator for each port, so that full- and low-speed devices on different ports of the hub share none. A hub with one translator works the same either way. Any value but `1` is read as `0` | `0` | `0` |
| `RdcUsbIsoBeforeInterrupt` | `1` lets a stereo USB microphone share a USB 2.0 hub with a keyboard and a mouse: where the hub has no other time for it, the microphone's data is sent just before theirs. `0` refuses such a microphone there. Set `0` if the keyboard or the mouse misbehaves while such a microphone records. Any value but `0` is read as `1`. The driver's log names each microphone opened that way. Read at the controller's start | `1` | `1` |
| `RdcUsbOhciOutPackets` | A test setting: the INF writes its default, and only tests set another value. On an OHCI controller, the most packets an OUT transfer is queued in at once; a longer transfer is sent in parts of that many, and `0` sets no limit. This driver serves no OHCI controller on Windows 98 SE, ME, 2000 or XP, so the value has no effect there | `0` | `0` |
| `RdcUsbInterruptMode` | `rdcuehci.sys` offers three values. `0` is automatic and uses the default for the controller type. `1` uses the interrupt line on every controller where a line is available and polls where it is unavailable. `2` polls every controller. The driver reads the value from the controller's own key, and from the machine-wide key when the controller's key holds none or holds a value that is not a number. A missing value reads as `0`, and so does any number other than `0`, `1` and `2`. Polling continues alongside the line as a backup. Read at the controller's start | `0` (automatic) | `0` |
| `RdcUsbForceBulkOnly` | Which transport a drive that offers both UAS and Bulk-Only uses: `0` UAS wherever the drive offers it; `1` Bulk-Only. A UAS-only drive stays on UAS either way. Kept per controller from its own start | `1` | `0` |
| `RdcUsbBulkOnlyOwnId` | A drive that offers both UAS and Bulk-Only and is used as Bulk-Only gets a Device Manager entry of its own for Bulk-Only, apart from its UAS entry; `0` gives the drive one entry. Kept per controller from its own start | `1` | `1` |
| `RdcUsbEhciSystemOwn` | A record the installer writes, not the installation, into the service key `HKLM\System\CurrentControlSet\Services\rdcuehci`, and the driver reads from there: `1` where the installer's reading found the system's own EHCI driver, `0` otherwise; the driver logs once at `1`. A missing value or a value other than a `DWORD` or four bytes of `REG_BINARY` reads as `0` | absent | the installer, not the INF |

The shipped INF binds EHCI alone on Windows 98 SE, ME, 2000 and XP. On Windows 95 and NT 3.1 to 4.0 the shipped INF binds UHCI, OHCI and EHCI. In automatic mode each bound controller prefers its interrupt line. It polls if Windows grants no usable line, the connection fails, or the controller refuses to enable it. A machine-wide `RdcUsbInterruptMode` value has no effect on an `rdcuehci.sys` controller while its installed driver-key value is present.

`RdcUsbLogVerbosity`, `RdcUsbForceBulkOnly` and `RdcUsbBulkOnlyOwnId` have the names and meanings of `rdcuxhci.sys`'s values, but are read in the order above.

## The Thunderbolt and USB4 driver's settings

`rdcucm.sys`, the connection manager (Windows 98 first edition, 98 SE, ME and 2000 to 10; `rdcucm.inf`). Each is a `DWORD` in the Thunderbolt or USB4 controller's driver key, and may be set machine-wide in `HKLM\System\CurrentControlSet\Services\RdcUsb`, which wins, as for the USB 3 controller. Read at each start of that controller.

The safe-removal mark service uses the same machine-wide key and driver-key fallback for `RdcUsbCmBridgeReq`. An unusable machine value holds the default of `1`.

| Value | What it sets | Minimum | Maximum | Default | Written by the INF |
|---|---|---|---|---|---|
| `RdcUsbCmMode` | `0` off (the controller is bound and left alone); `1` automatic; `2` an unlisted Intel controller driven as an Alpine Ridge, `3` the driver's own USB4 connection manager forced, both **at your own risk** | `0` | `3` | `1` | `1` |
| `RdcUsbCmApprove` | `1` approves every Thunderbolt or USB4 device, `0` none | `0` | `1` | `1` | `1` |
| `RdcUsbCmReenum` | `1` has Windows look at the tunnel ports after each change; `0` leaves it to a refresh | `0` | `1` | `1` | `1` |
| `RdcUsbCmSafeEject` | `1` offers devices behind a tunnel for safe removal (98 SE and ME: in the USB Tree and the script installer only) | `0` | `1` | `1` | `1` |
| `RdcUsbCmPollIdleMs` | How often, in ms, the driver looks at the controller when nothing happens | `50` | `5000` | `200` | `200` |
| `RdcUsbCmCmdTimeoutMs` | Firmware connection manager: the wait for a command's answer, in ms | `1000` | `60000` | `5000` | `5000` |
| `RdcUsbCmApproveTimeoutMs` | Firmware connection manager: the wait for an approval's answer, in ms | `1000` | `60000` | `10000` | `10000` |
| `RdcUsbCmUsb3Tunnel` | The driver's own USB4 connection manager: `1` builds a USB3 tunnel beside the PCI Express one where the device has one | `0` | `1` | `1` | `1` |
| `RdcUsbCmLaneBonding` | The driver's own USB4 connection manager: `1` bonds the link's two lanes | `0` | `1` | `1` | `1` |
| `RdcUsbCmPreOsCleanup` | Tunnels found at the start: `0` keeps every tunnel the driver can verify, `1` removes what it cannot verify, `2` removes them all | `0` | `2` | `0` | `0` |
| `RdcUsbCmLogVerbosity` | How much the connection manager's log keeps, on the same `0` to `2` scale as `RdcUsbLogVerbosity` | `0` | `2` | `1` | `1` |
| `RdcUsbCmLogDebugView` | The connection manager's log sent to DebugView as well | `0` | `1` | `0` | `0` |
| `RdcUsbCmInferAtStart` | USB4: a device already attached at the start, on a controller that does not say which port leads where: `1` lets the driver work the port out when one such device is attached and two readings agree, so that its safe removal closes its connection; `0` leaves the connection open until it is unplugged | `0` | `1` | `0` | `0` |
| `RdcUsbCmBridgeNumbering` | 98 SE and ME: how the PCI bridges behind a tunnel plugged in after the start are set up | `0` | `1` | `1` | `1` (98 SE and ME) |
| `RdcUsbCmNoIrqStart` | 98 SE and ME: a drive run by Stor98 0.4.0.0 or later or any `NVMEW9X.MPD` (assumed able to poll; 3.5 or later is needed), or a USB controller run by `rdcuxhci.sys`, behind a tunnel and with an interrupt that cannot be routed, is started with none, for its driver to poll | `0` | `1` | `1` | `1` (98 SE and ME) |
| `RdcUsbCmAsm4242Handover` | `1` sends an ASMedia ASM4242 host the USB4 handover its firmware sends only to an ACPI system (98 SE and ME) or only to Windows 11 (2000 to 10), on firmware or a board the driver knows; `0` never | `0` | `1` | `1` | `1` |
| `RdcUsbCmAsm4242Structural` | `1` also sends that handover to firmware the driver does not know whose handover code matches a known one (on 2000 to 10 only with `RdcUsbCmAsm4242Reads` `1`) | `0` | `1` | `0` | `0` |
| `RdcUsbCmAsm4242Reads` | 2000 to 10: `1` lets the driver read the firmware's tables and memory to send that handover to a board it does not know | `0` | `1` | `0` | `0` (2000 to 10) |
| `RdcUsbCmTunnelBridge` | A `REG_SZ`: `auto`, the driver finds the tunnel ports itself, or a comma-separated list of PCI bridges as `bb:dd.f` that replaces what it finds; empty is `auto` | - | - | `auto` | `auto` |
| `RdcUsbCmBridgeReq` | 2000, XP and XP x64: the memory windows of the PCI bridges a dock brings up while Windows runs, set so that every device behind them gets what it needs: `0` Windows' own, `1` on, `2` records only | `0` | `2` | `1` | `1` (2000, XP and XP x64) |
| `RdcUsbCmAsmediaPcie7Credits` | A bench experiment for a PCI Express tunnel between an ASM4242 host and an ASM2464 device; leave it at `0` | `0` | `1` | `0` | `0` |
| `RdcUsbCmRingInterrupt` | `1` lets the controller's interrupt tell the driver at once that a device came or went, where Windows gives one and the driver's test of it passes; `0` looks every `RdcUsbCmPollIdleMs`; `2` does the same by a message-signalled interrupt on 2000 and XP, and works as `1` on Vista and later; 98 SE and ME poll for a `2` | `0` | `2` | `0` | `0` |
| `RdcUsbCmUsb4V2` | A bench switch, leave it at `1`: a USB4 version 2 router run as one | `0` | `1` | `1` | `1` |
| `RdcUsbCmGen4LinkRecovery` | A bench switch, leave it at `1`: a Gen 4 link recovers from an error in place, the devices behind it kept | `0` | `1` | `1` | `1` |
| `RdcUsbCmSleepEntry` | `1` puts Thunderbolt and USB4 devices to sleep in order at standby and hibernation and builds their connections again afterwards; leave it as installed | `0` | `1` | `1` | `1` |
| `RdcUsbCmWakePowerUp` | 2000 to 10: `1` powers up again a drive behind a tunnel, run by Stor98, that did not power up at a wake, once its tunnel is back; a drive another driver runs is left as it is | `0` | `1` | `1` | `1` |
| `RdcUsbCmWakeOrder` | 7 to 10: `1` powers a device behind a tunnel up only after its controller at a wake; leave it at `0` | `0` | `1` | `0` | `0` |
| `RdcUsbCmLinkState` | `1` publishes, for an NVMe driver written to read it, the state of the connection to each NVMe drive behind a tunnel: that it is up, and where the connection manager can confirm that the slot emptied after the path closed, that it went down and was closed. Down notifications are limited to QEMU's hot-plug tunnel bridge under either connection manager on Windows 98 SE, ME, 2000 and XP x64, and to the qualified q35 PCI Express root-port case under the driver's own USB4 connection manager on Windows 98 SE, ME, 2000, XP and XP x64. `0` publishes nothing. Read at each start; the first start that reads `1` turns it on until Windows restarts. Any value but `1` is read as `0`. No driver this project ships or points to reads it | `0` | `1` | `0` | `0` |
| `RdcUsbCmNet` | `1` lets the controller answer another computer joined by a Thunderbolt or USB4 cable and carry the network adapter's traffic; `2` selects native-client mode and Setup writes it on Windows 95 only; `0` answers none. Set by the installer's networking choice | `0` | `2` | `0` | `0` |
| `RdcUsbCmNetPollMs` | How often, in ms, received traffic is looked for without the interrupt | `1` | `100` | `1` | `1` |
| `RdcUsbCmNetRxFrames` | Receive buffers of 4 KB each | `32` | `1024` | `128` | `128` |
| `RdcUsbCmNetTxFrames` | Send buffers of 4 KB each | `32` | `1024` | `128` | `128` |
| `RdcUsbCmNetE2E` | `1` uses end-to-end flow control where the other computer offers it; `0` for one that mishandles it | `0` | `1` | `1` | `1` |
| `RdcUsbCmNetInterrupt` | `1` lets the controller's interrupt report received traffic at once, where `RdcUsbCmRingInterrupt` is `1` and the interrupt works; the driver still looks every clock tick | `0` | `1` | `1` | `1` |

The six `RdcUsbCmNet...` values control networking: the connection manager reads them and its INF writes them, `RdcUsbCmNet` at `0`, so that nothing of networking runs until the installer's networking choice sets it.

`RdcUsbInterruptMode`, the USB 3 controller driver's interrupt mode (above), is also read by the connection manager, from `HKLM\System\CurrentControlSet\Services\RdcUsb` alone and never from a controller's own key: set there, it applies to both drivers.

The CM row `cm:RdcUsbInterruptMode` reads and writes `RdcUsbInterruptMode` under `Services\RdcUsb`. It is also the xHCI machine override. A controller's own setting does not override it. Changing the machine value takes a Windows restart. The Tree offers 0 and 2 on Windows 95, 0, 1 and 2 on Windows 98 and ME, and 0 and 1 on NT with a CM controller.

**What the connection manager writes itself.** None of these is a setting, and no INF writes them. In the Thunderbolt or USB4 controller's hardware key, for the installer and the USB Tree to read: `RdcUsbCmStatus`, the status record; `RdcUsbCmQueryName`, the link name of the query device the tools open; `RdcUsbCmEjectReply` and `RdcUsbCmEjectResult`, the answer to a safe-removal ask and its outcome on 98 SE and ME; `RdcUsbCmBridgeDiag` (98 SE and ME), `RdcUsbCmBridgeReqDiag` (2000 and XP) and `RdcUsbCmNoIrqDiag` (98 SE and ME), diagnostic records of the bridges behind a tunnel, their requirement lists and the start with no interrupt; and `RdcUsbCmOscPending`, a marker written before the USB4 handover on 2000 to 10 and deleted after it, so that the next start knows a start that stopped during the handover. Changing or deleting any of them changes nothing the driver is set to do.

**What the installer and the USB Tree write for it to answer.** `RdcUsbCmStatusAsk`, an ask for a fresh status record; `RdcUsbCmEjectAsk`, a safe-removal ask on 98 SE and ME; and `RdcUsbCmEjectConfirm`, in the controller's driver key, the confirmation of a device removed safely, which the driver takes and clears. None is a setting.

**Not a registry value.** `RdcUsbBootProbe` is the name of a firmware variable the driver asks the firmware for on 2000 to 10, before the USB4 handover, to tell a computer started from a legacy BIOS from one started from UEFI; it is read from no registry key, and setting it there does nothing.

## The PCI port filter on Windows 95, 98 SE and ME (`RDCUPFW.VXD`)

In its own key, `HKLM\System\CurrentControlSet\Services\VxD\RDCUPFW`.

| Value | What it sets | Minimum | Maximum | Default | Written by |
|---|---|---|---|---|---|
| `RdcUsbPfwNhiLine` | `1` frees the IRQ of the Thunderbolt or USB4 controller and of its PCI port at each start, so that Windows starts them where the BIOS gave them an IRQ already in use; `0` leaves the BIOS's IRQ. On Windows 95 the value has no effect: the IRQ is left as the BIOS gave it, because the connection manager uses it there | `0` | `1` | `1` | the installer, with the filter |

Setup also writes `RdcUsbPfwDecodeOnly` there, which is not a setting: Setup puts it right each time it runs. `1` means that Setup installed the filter only for the USB controllers. It then only keeps the address the BIOS gave a USB controller, and leaves PCI bridges and IRQs alone. With Thunderbolt / USB4 support installed the value is absent and the filter does everything.

**What it writes itself**

None of these is a setting; each is a record of the last start, written in the same key for the USB Tree to show.

- `RdcUsbPfwResult`, the result bits.
- `RdcUsbPfwClosed`, `RdcUsbPfwRefused`, `RdcUsbPfwParked` and `RdcUsbPfwAcross`, the number of bridge windows closed, refused, left parked and left because they lie across 4 GB.
- `RdcUsbPfwBarsInside`, `RdcUsbPfwFunctions` and `RdcUsbPfwXhciHigh`, the number of device memory ranges inside a window closed, of PCI functions found and of xHCI controllers' register ranges above 4 GB.
- `RdcUsbPfwBridges`, `RdcUsbPfwBars`, `RdcUsbPfwXhci` and `RdcUsbPfwLines`, a record of each of these and of each interrupt line looked at.
- `RdcUsbPfwLineSwitch`, how `RdcUsbPfwNhiLine` was read.
- `RdcUsbPfwDecode`, a record of each USB controller whose address the BIOS had set but left off, and what was done with it.
- `RdcUsbPfwVersion`, the version that ran.

## The PCI port filter on 2000 to the 32-bit 10 (`RDCUPFW.SYS`)

**What it writes itself**

It has no setting. Under its service's `Parameters` key it writes the same records as `RDCUPFW.VXD` above, but those of the interrupt lines, and the following.

- `RdcUsbPfwSkipped`, why it did nothing at the last start.
- `RdcUsbPfwMode`, how it ran.
- `RdcUsbPfwRole`, whether at the driver's own start or at a PCI root bus's.
- `RdcUsbPfwBuses`, the buses covered.
- `RdcUsbPfwHoldTicks` and `RdcUsbPfwTickHz`, how long the other processors were held, in ticks of a counter and that counter's frequency.
- On 8, 8.1 and 10 `RdcUsbPfwRootBuses`, `RdcUsbPfwSkippedAny`, `RdcUsbPfwResultAny` and `RdcUsbPfwClosedAll`, the account of every root bus.

## USB4 networking (`rdcunet.sys`, and `rdcunet6.sys` on 8, 8.1 and 10)

Its six `RdcUsbCmNet...` values, in the Thunderbolt or USB4 controller's driver key, are read by the connection manager and listed with its settings above. `RdcUsbNetMtu` is in the network adapter's own driver key, a string holding a number, set from the adapter's Advanced tab; `rdcunet.inf` writes it at its default, never over a value already set.

| Value | What it sets | Minimum | Maximum | Default | Written by the INF |
|---|---|---|---|---|---|
| `RdcUsbNetMtu` | The adapter's MTU, the largest IP packet it sends, in bytes; raise it on both computers together | `1500` | `65522` | `1500` | `1500` |

| Setting | Meaning | Range | Default | Where it lives |
|---|---|---|---|---|
| `RdcUsbNetWaitSeconds` | Seconds the adapter waits for the connection manager's network device at startup. Zero means 10 seconds. The adapter waits at most 60 seconds at startup and keeps looking without a time limit after it is up | `0` to `3600` on NT 3.1, `0` to `60` on NT 3.50 through 4.0 | `10` | Network adapter parameters |
| `RdcUsbNetWaitSeconds` | Seconds before the Windows 95 miniport slows its search for the connection manager's network device | `0` to `3600` | `30` | Network adapter parameters on Windows 95 |

On Windows 95, `rdcun95.inf` writes `RdcUsbNetWaitSeconds` in the network
adapter's driver key with a default of 30 seconds. After that interval, the
miniport logs the delay once and checks for the network service once per
second. Zero keeps the regular polling rate until the adapter is halted.
Values above 3600 are capped.

On 8, 8.1 and 10, `rdcunet.inf` also writes three values Windows' NDIS reads itself (`*IfType`, `*MediaType`, `*PhysicalMediaType`); they are Windows' names, not this project's settings.

On Windows NT 3.1, the staged `nt31\oemsetup.inf` writes
`RdcUsbNetWaitSeconds` as a `REG_DWORD` in the adapter's `Parameters` key with
a default of `10` seconds.

On Windows NT 3.50, 3.51 and 4.0, `RdcUsbNetWaitSeconds` is a `REG_DWORD`
in the network adapter's `Parameters` key. `oemsetup.inf` writes its default
of `10` seconds.

| Value | What it sets | Minimum | Maximum | Default |
|---|---|---|---|---|
| `RdcUsbNetWaitSeconds` | How long the adapter waits at start for the USB host controller driver's USB4 network interface before it reports itself ready, because the system reads the adapter's network address then. `0` means 10 seconds, and no value above `60` is used, so the wait never holds system start for more than a minute. If the interface has not come within the wait, the adapter does not start until the next start. After start the adapter keeps looking for the interface without a limit, so it recovers when the interface goes away and returns; it stays present with the link down meanwhile | `0` | `60` on NT 3.50 through 4.0 | `10` |

The Tree offers the MTU for a recognized NDIS 5 or 6 adapter and the
wait setting for a recognized Windows 95 or legacy NT adapter. It writes
decimal strings in the adapter driver key on Windows 95 and for the MTU.
On NT 3.1 through 4.0 it writes a DWORD in the adapter Parameters key
identified by Setup's NetworkCards entry. Reports show the stored value
and the effective startup wait. The NT 3.1 configuration reader allows
up to 3600 seconds before the driver caps the startup wait at 60.

## The safe-removal mark service's settings

`rdcumark`, the Win32 service on 2000 to 10 (its images are `RDCUMARK.EXE` and `RDCUMK64.EXE`). Both values are in the service's own `Parameters` key, `HKLM\System\CurrentControlSet\Services\rdcumark\Parameters`; the installer writes a chosen value only when it changes what the service reads (the same value already there, or an absent one with the default chosen, is left as it is), and the service reads them once at its start. The installer and USB Tree settings tables use the same names.

| Value | What it sets | Minimum | Maximum | Default | Written by |
|---|---|---|---|---|---|
| `RdcUsbMarkRestart` | `1` restarts the stack of a device first plugged in while the service rebuilt its marks, so that the mark applies at once; `0` never, and the device is listed after its next start | `0` | `1` | `1` | the installer, with the service |
| `RdcUsbMarkLogBytes` | The largest size of the service's log, in bytes; below `4096` is `4096` | `4096` | - | `262144` | - |

## A UAS drive's own values

Read by rdc-usb-function-drivers' UAS driver `rdcuas.sys` on Windows 98, ME, 2000 and later, and by the UAS path of `rdcumsc.sys` on Windows 95 and NT 3.1 to 4.0, in each drive's own key (its hardware key for `rdcuas.sys`, its driver key for `rdcumsc.sys`), never machine-wide; the USB Tree sets them, for one drive or every drive at once, and shows them only while a UAS drive is attached ([USB Tree](usb-tree.md)).

On Windows 95, `rdcumscw.inf` also writes both defaults without replacing existing values; on NT 3.1 to 4.0 it writes them and rdc-winwdm's host puts them back at every start. It writes four-byte `REG_BINARY` on Windows 95 and `REG_DWORD` on NT 3.1 to 4.0. The driver accepts either form, uses the defaults for missing values or other forms, and reads the values at each start of the UAS drive.

Unplug the drive and plug it in again after changing either value. On Windows 95 the Tree uses the hosted storage driver key when it identifies a UAS device and can resolve that key. On NT 3.1 through 4.0 the Tree does not resolve the hosted storage key. The installer's settings page shows neither. Listed here because the USB Tree sets them, and the names are this project's: the class driver reads them under them.

| Value | What it sets | Minimum | Maximum | Default | Written by |
|---|---|---|---|---|---|
| `RdcUsbUasNoAtaPassThrough` | `1` answers the drive's ATA pass-through and SMART requests as not supported and never sends them to it; `0` sends them | `0` | `1` | `0` | the USB Tree, in the drive's own key; `rdcumscw.inf` on Windows 95 and NT 3.1 to 4.0 |
| `RdcUsbUasFastReset` | `1` resets a drive whose commands keep timing out at the second time-out, instead of asking it again and again to drop the command; `0` keeps asking | `0` | `1` | `0` | the USB Tree, in the drive's own key; `rdcumscw.inf` on Windows 95 and NT 3.1 to 4.0 |

Three more UAS values are machine-wide, in `HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb`, where `rdcuas.inf` writes each as 0 when it installs and a drive's own key overrides it. Setup does not show them; the uninstall deletes them.

| Value | What it sets | Default | Written by |
|---|---|---|---|
| `RdcUsbUasMaxCommands` | A positive value caps the commands in flight at the lower of the requested and negotiated depths | `0` | `rdcuas.inf` |
| `RdcUsbUasFixedTag` | `1` uses tag 1 for every normal command, which forces depth one | `0` | `rdcuas.inf` |
| `RdcUsbUasMaxPieceKB` | Caps each command piece where the driver uses its own IOS path. Tree accepts 0 through 64. The driver clamps a nonzero stored DWORD to 4 through 64 KiB and rounds down to a multiple of 4 KiB. At `0` or when absent, pieces follow the effective request ceiling | `0` | `rdcuas.inf` |

The Tree shows the per-drive command count and fixed-tag settings. On Windows 98 and ME it also shows `RdcUsbUasMapper` in the hardware key (1 selects the mapper, absent is 0, and installation writes 1) and the per-drive piece setting. The request and piece limits apply to the driver's own IOS path. Replug a drive after changing a per-drive limit. Restart Windows after changing the mapper.

A fourth, `RdcUsbUasMaxRequestKB`, is a `DWORD` in the same key, `HKLM\System\CurrentControlSet\Services\RdcUsb`; `rdcuas.inf` writes it as 64 when it installs, never over a value already there (on Windows 98 and ME as four bytes of `REG_BINARY`, which the driver reads the same way).

It is read on Windows 98 (either edition) and ME alone, where the driver serves the disk itself rather than through Microsoft's mapper, each time a UAS drive starts; a drive's own key overrides it.

The RDC USB Tree shows and sets it in RDC USB Settings, on the "USB" tab with "Show advanced settings", as the machine-wide fallback. The `uas:RdcUsbUasMaxRequestKB` row shows and sets the override in a drive's hardware key ([USB Tree](usb-tree.md)). Setup does not show it, and the uninstall deletes it.

| Value | What it sets | Values | Default | Written by |
|---|---|---|---|---|
| `RdcUsbUasMaxRequestKB` | The largest disk request, in KiB, the UAS driver takes from Windows in one piece; the controller, the drive and its pipes can make it smaller. Any other value is read as 64. It takes effect when the drive is plugged in again or Windows restarts | `64`, `128`, `256`, `512`, `1024` | `64` | `rdcuas.inf`; the USB Tree |

**Not carried.** Stor98's settings (`XhciStorTakeFirmware` among them) have no name here: this project does not ship Stor98. `DefaultRcvWindow` is Windows' own setting for networking on 98 SE and ME.

## HID polling intervals

`RdcUsbFastPollFsLs` is an xHCI setting, also available on Windows 95 and
NT 3.1 to 4.0 under rdc-winwdm. Both older installer routes take it through
`/set`, with the same default `0`; Windows 95's INF writes four binary
bytes and NT's writes a DWORD. A machine-wide value under
`HKLM\SYSTEM\CurrentControlSet\Services\RdcUsb` takes precedence over
the controller's driver key. Restart Windows after changing it.

A filter such as hidusbf changes the endpoint's `bInterval` in the select
request; this driver's interval handling does not read that filter's
registry. Installing or running hidusbf itself on an older system is a
separate external-driver attempt. This package does not install it.

- `0` is off; `1` also leaves the specification's intervals unchanged and is
  not offered by `/set`.
- `2` maps the filter's 31/62 Hz choices to 2000/4000 Hz for a Low- or
  Full-Speed interrupt endpoint on an xHCI root port.
- `3` maps those choices to 4000/8000 Hz under the same conditions.
- `4` interprets a descriptor interval of `128` to `143` as xHCI Interval
  `0` to `15` (125 microseconds times two to that power), at any speed or
  route. Set this mode and restart before selecting a filter's code.

For Low and Full Speed the intervals faster than 1 ms are outside the
xHCI specification. The controller may refuse them. Modes `2` and `3`
then retry the ordinary interval; mode `4` retries 1 ms for an interval
or bandwidth refusal. A requested interval is not a measured mouse report
rate. Modes `2` and `3` leave devices behind hubs alone. No fast mode is
applied to a normal interval that does not match its choices or codes.
These xHCI extensions do not apply to `rdcuehci.sys`.

## Class drivers in USB Tree

Settings > Class drivers and `/set` use a recognized device binding.
The setting is written as REG_DWORD. Four-byte REG_BINARY is also
read by the class drivers below except for the printer monitor and
the usbstor cap. The saved settings and USB reports include registry
paths, stored types and device readings.

| Binding | Names | Key |
| --- | --- | --- |
| RDC mass storage (`rdcumsc`) | `RdcUsbStorageMaxTransferKB` | Driver key. Realtek readers with IDs 0BDA:0129, 0139 and 0140 ignore this setting |
| RDC serial (`rdcuser`) | `RdcUsbSerialMinPort`, `RdcUsbSerialRxSize`, `RdcUsbSerialRxTransfers`, `RdcUsbSerialVcomm` | Driver key. VCOMM applies on Windows 95, 98 and ME |
| RDC audio (`rdcuaud`) | `RdcUsbAudioQueueMs`, `RdcUsbAudioFeedbackLoss`, `RdcUsbAudioQueueGrow`, `RdcUsbAudioAltHoldMs`, `RdcUsbAudioAltReleaseMs`, `RdcUsbAudioUac3` | Driver key |
| RDC audio and MIDI (`rdcuaud`, `rdcumidi`) | `RdcUsbMidiUmp` | Driver key |
| RDC game pad (`rdcupad`) | `RdcUsbPadLayout`, `RdcUsbPadGuideButton`, `RdcUsbPadDeadzone`, `RdcUsbPadTriggerButtons`, `RdcUsbPadTriggerThreshold`, `RdcUsbPadTopUsage` | Device key where it holds a number, otherwise driver key |
| RDC HID stand-in with `rdcuhdu` | `RdcUsbHidTouchHoldTime`, `RdcUsbHidMouseInterval` | Device Parameters key where it holds a number, otherwise driver key |
| RDC UAS (`rdcuas`) on Windows 98, ME and Windows 2000 and later | `MaximumTransferLength` | `HKLM\System\CurrentControlSet\Control\usbstor\VVVVPPPP`, shared by all devices with that VID/PID |
| RDC printer port monitor | `RdcUsbPrinterResetOnCancel` | `HKLM\System\CurrentControlSet\Control\Print\Monitors\USB Printer Port (RDC)`; not installed there on NT 3.1 to 4.0 |

On Windows 95, 98 and ME the driver key is under
`HKLM\System\CurrentControlSet\Services\Class` and the device key under
`HKLM\Enum`. On Windows 2000 and later they are under
`HKLM\System\CurrentControlSet\Control\Class` and
`HKLM\System\CurrentControlSet\Enum\<instance>\Device Parameters`
respectively. On NT 3.1 to 4.0 the hosted forms are
`HKLM\System\CurrentControlSet\Services\WDMHOST\Devices\<key>`
and its `Device Parameters` subkey. Tree needs the exact live host
key to read or edit a hosted child.

The stand-in reads `RdcUsbHidPollMs` once from the first registering
minidriver's DriverEntry key. The RDC minidriver uses its class key
on Windows 95 and `Services\WDMHOST\Drivers\rdcuhdu` on legacy NT.
Reports list the stored candidates. The chosen key and applied
interval are unavailable, so Tree declines polling edits. Touch
hold is read for each device. The HID INF seeds 10 ms for polling
and 900 ms for touch hold.

The Tree editor accepts 65535 through 2097120 bytes. Reports interpret
stored values through the UAS reader maximum of 2097152 bytes. The UAS driver
rounds to the nearest 4096 bytes and uses the result if the bus
supplies transfer policy. The engine and adapter ceilings still apply.
Select a recognized UAS drive to edit its
VID/PID pair. The value also applies to other devices with that
pair, including devices using another storage driver. Default removes
the override. Replug affected drives after a change.

The optional 98 SE UAC1 test binding reports its audio settings and
saved levels. The volatile `RdcUsbDiskClassAlias` and `RdcUsbCdClassAlias`
subkeys are internal storage class records. The reports include `RdcUsbAudioLevel` for the first
pair and stored `RdcUsbAudioLevelPnn` for later pairs, where nn is two
hexadecimal digits. These records belong to the test driver.

The class rows use these ranges and reader defaults.

| Setting | Tree input and reader default |
| --- | --- |
| `RdcUsbStorageMaxTransferKB` | 0 selects the speed-based limit. The core raises short nonzero requests to at least 4 KiB and caps a command at 64 KiB |
| `RdcUsbSerialMinPort`, `RdcUsbSerialRxSize`, `RdcUsbSerialRxTransfers` | 1 to 255 (3), 64 to 16384 (4096), 1 to 16 (8). Outside the range the reader uses the default |
| `RdcUsbSerialVcomm` | 0 or 1. The 9x INF seeds 1. An absent value or any number other than 1 leaves VCOMM disabled |
| `RdcUsbAudioQueueMs`, `RdcUsbAudioAltHoldMs`, `RdcUsbAudioAltReleaseMs` | 16 to 128 (32), 0 to 10000 (200), 0 to 60000 (2000), all in milliseconds. The reader clamps to the range and uses the default for FFFFFFFF |
| `RdcUsbAudioFeedbackLoss`, `RdcUsbAudioQueueGrow`, `RdcUsbAudioUac3`, `RdcUsbMidiUmp` | 0 or 1. Reader defaults are 0, 0, 1 and 0. The Windows 95 and legacy NT audio INFs install UAC3 at 0 |
| `RdcUsbPadLayout`, `RdcUsbPadTopUsage` | 0 to 2 (0), 4 or 5 (5). Outside the range the reader uses the default |
| `RdcUsbPadDeadzone`, `RdcUsbPadTriggerThreshold` | 0 to 32767 (0), 0 to 254 (30). The reader caps at the high end and uses the default for FFFFFFFF |
| `RdcUsbPadGuideButton`, `RdcUsbPadTriggerButtons` | 0 or 1, with nonzero values treated as on except FFFFFFFF. FFFFFFFF selects the Guide default of 1 or lets the driver choose trigger buttons by layout and hardware |
| `RdcUsbHidMouseInterval` | Mouse polling interval, 0 to 32 (default 0). Zero uses the descriptor interval. Values above 32 are held at 32. |
| `RdcUsbHidTouchHoldTime`, `RdcUsbHidPollMs` | Touch hold takes milliseconds (900, or 0 for off). Poll takes 1 to 1000 ms and uses 10 ms outside that range |
| `RdcUsbPrinterResetOnCancel` | 0 or 1. The monitor treats any nonzero DWORD as on and defaults to 0. It reads the value when deleting a print job |
