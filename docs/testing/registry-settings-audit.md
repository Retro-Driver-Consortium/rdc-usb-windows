# Registry settings audit: what RDC USB Settings and the USB Tree do not show

Roadmap task 11.63 (`roadmap-release-2.md`), its first part: every registry value the drivers of this repository, the class INFs it bundles and Setup read or write, set against what the RDC USB Tree shows, in its settings window (RDC USB Settings, `src/tree/rdcu_tr_set.c` with Setup's table `instValues[]`), its Logging level dialog and its diagnostic and report pages. Each value the Tree does not show is listed with its key, type, default, range and the systems it applies to, and with the choice proposed for it: shown and changeable in RDC USB Settings, or registry-only, with the reason. The choices are proposals to the maintainers until decided; `RdcUsbUasMaxRequestKB` is shown by design record 0249.

A source reading, host-only: no guest can show an inventory.

## How the list was made

- **What is read.** Every string of the form `RdcUsb<name>` in `src/` (C, headers, assembler and INFs), the names the settings check (`scripts/check-settings.ps1`) holds to their readers, and its exemption list (`scripts/settings/exemptions.allow`, `not-arrived.allow`).
- **What is written.** Every `AddReg` value named `RdcUsb<name>` in the INFs of `src/` and in the 0.1.4.0 release folder (`releases/0.1.4.0`, the bundled class INFs of rdc-usb-function-drivers included), and the values Setup writes itself (`src/installer`).
- **What is shown.** The 105 rows of `trsRows[]` before design record 0249 (the window's "USB" and "Thunderbolt / USB4" tabs, every row of `instValues[]` listed or out with its reason), the Logging level dialog (`RdcUsbLogVerbosity` of `rdcuxhci` and `rdcuehci`, `RdcUsbCmLogVerbosity`), and the records the Tree's diagnostic pages read (`src/tree/rdcu_tr_diag.c`, `rdcu_tr_pswt.c`, `rdcu_tr_snap.c`).
- The meanings, defaults and ranges are the user pages' (`docs/using/settings.md`, `settings-ehci.md`, `settings-ntboot.md`, `storage.md`, `serial-ports.md`, `older-systems.md`) and, for the class drivers, rdc-usb-function-drivers' pages at its 0.1.4.0 release (`docs/using/uas.md`, `audio-driver.md`, `game-pad-driver.md`, `uac1-test-driver.md`).

Every value a driver here reads that RDC USB Settings shows is not listed again; `docs/using/settings.md` has each.

## Settings the Tree does not show

"Driver key" is the device's own key Device Manager's driver belongs to; "hardware key" is its `Enum` key (on 2000 and later its `Device Parameters`); "machine key" is `HKLM\System\CurrentControlSet\Services\RdcUsb`. A `DWORD` written by a Windows 98 SE or ME section as four bytes of `REG_BINARY` is read the same way by the driver named.

### The USB 3 controller driver, `rdcuxhci.sys`

| Setting | Key | Type | Default | Range | Systems | Proposed |
|---|---|---|---|---|---|---|
| `RdcUsbXhciCommandTimeoutMs` | driver key; machine key wins | `DWORD` | `5000` | `1000` to `60000`; outside it, the default | 98 SE to 10 (95 and NT 3.1 to 4.0 by `rdcuxhcw.inf`) | Show (advanced, controller start). It has no row of Setup's table; it is read as the driver-key rows are, so it fits them as they are. |
| `RdcUsbUasPerf` | driver key; machine key wins | `DWORD` | `0` (off) | `0` off, nonzero on | 98 SE to 10 by `rdcuxhci.inf` and `rdcuxhci-amd64.inf`; 95 and NT 3.1 to 4.0 under rdc-winwdm by `rdcuxhcw.inf` (a later release); the counters' reading in the class drivers on 98 SE and ME alone | Show (advanced, controller start), with a note that the controller INFs write `0` in each controller's driver key without replacing a value, while each install or update of the storage and UAS drivers writes the machine key's value as `0` (four zero bytes of `REG_BINARY`, no noclobber, on purpose): the storage INFs `rdcumsc.inf` and `rdcurtsm.inf` on 98 SE and ME, and `rdcuas.inf` on 98 SE and ME and on NT alike. Or registry-only as a speed-kit diagnostic (design record 0247). |
| `RdcUsbXhciUasMapPump` | driver key; machine key wins | `DWORD` (four-byte binary on the legacy INF path) | `0` (off) | `0` off, nonzero on | xHCI controller start, same driver-key INF sections as `RdcUsbUasPerf` | Registry-only test setting (design record 0268). |

### The USB 2.0 controller driver, `rdcuehci.sys`

Read from the controller's driver key first, then the machine key (`settings-ehci.md`); 98 SE, ME, 2000 and XP, and 95 and NT 3.1 to 4.0 under rdc-winwdm by `rdcuehcw.inf` (a later release). RDC USB Settings has no tab for this driver: its "USB" tab is shown only where `rdcuxhci` is installed.

| Setting | Key | Type | Default | Range | Systems | Proposed |
|---|---|---|---|---|---|---|
| `RdcUsbVendorConfig` | driver key, then machine key | `DWORD` | `1` | `0`, `1` | as above | Show, on a new "USB 2.0" tab, with the others below but `RdcUsbOhciOutPackets`. |
| `RdcUsbUsb3Hubs` | driver key, then machine key | `DWORD` | `1` | `0`, `1` | as above | Show (new tab). |
| `RdcUsbHubMultiTt` | driver key, then machine key | `DWORD` | `0` | `0`, `1` | as above | Show (new tab). |
| `RdcUsbDisableControllers` | driver key, then machine key | `DWORD` | `0` | bits: `1` UHCI, `2` OHCI, `4` EHCI, `8` xHCI; only `4` has an effect | as above | Show (new tab, advanced), or registry-only: `4` leaves every EHCI controller without a driver, which Device Manager's disable already does per controller. |
| `RdcUsbOhciOutPackets` | driver key, then machine key | `DWORD` | `0` (no limit) | any; `0` no limit | as above; no effect on 98 SE, ME, 2000 or XP (no OHCI controller served there) | Registry-only: a test setting, written at its default by the INF and changed only by tests (`settings-ehci.md`). |
| `RdcUsbForceBulkOnly` | driver key, then machine key | `DWORD` | absent `1`; the INFs write `0` | `0` UAS where offered; any nonzero value Bulk-Only | as above (the Tree's row of the same name sets `rdcuxhci`'s, not this driver's) | Show (new tab). The driver reads it when a controller starts and keeps it: a change takes effect after the controller is restarted (disabled and enabled in Device Manager) or Windows restarts. |
| `RdcUsbBulkOnlyOwnId` | driver key, then machine key | `DWORD` | absent `1`; the INFs write `1` | `0` one entry; any nonzero value an own Bulk-Only entry | as above (the Tree's row of the same name sets `rdcuxhci`'s) | Show (new tab). The driver reads it when a controller starts and keeps it: a change takes effect after the controller is restarted (disabled and enabled in Device Manager) or Windows restarts. |

### The connection manager and Thunderbolt networking

| Setting | Key | Type | Default | Range | Systems | Proposed |
|---|---|---|---|---|---|---|
| `RdcUsbCmNet` | machine key first, then the connection manager's (NHI's) driver key: the machine-wide value wins in any type where present, as for every connection manager value (`rdcu_cm_reg.c`); a machine value present with another type or size hides the NHI key's and reads as the default `0` | `DWORD` or four-byte `REG_BINARY` | `0` | `0`, `1` | 98 SE to 10 with the connection manager | Registry-only: Setup's networking choice owns it (`/tbnet`), which installs or removes the network adapter with it; Setup writes it to each present NHI's driver key, and also to the machine key where a value is already set there or there is no NHI key to write, so its choice is the one in force; its `/set` refuses the value for that reason. |
| `RdcUsbNetMtu` | the network adapter's driver key | `REG_SZ` (a number) | `1500` | `1500` to `65522` | 98 SE to 10 with Thunderbolt networking | Registry-only for RDC USB Settings: Windows shows and sets it in the adapter's Advanced page (`rdcunet.inf`'s `Ndi\params`), with its range. |

### The NT 3.1 to 4.0 boot piece, `rdcuboot.sys` (a later release)

Key `HKLM\SYSTEM\CurrentControlSet\Services\rdcuboot\Parameters`, written by Setup from the driver disk (`settings-ntboot.md`).

| Setting | Key | Type | Default | Range | Systems | Proposed |
|---|---|---|---|---|---|---|
| `RdcUsbLendKeyboard` | as above | `DWORD` | `1` | `0`, `1` | NT 3.1 to 4.0 under rdc-winwdm | Registry-only in this release: the boot route is a later release, and the window does not run its tab there yet; revisit with the route. |
| `RdcUsbBootLateWaitS` | as above | `DWORD` | `300` | `0` to `3600`; above, `3600` | NT 3.1 to 4.0 under rdc-winwdm | Registry-only in this release, as above. |

### The UAS driver's machine-wide values (rdc-usb-function-drivers, pinned `rdcuas.inf`)

Read by `rdcuas.sys` from the drive's hardware key first, then the machine key; the INF writes each in the machine key alone, never over a value already there; Setup's uninstall removes them (design record 0240).

| Setting | Key | Type | Default | Range | Systems | Proposed |
|---|---|---|---|---|---|---|
| `RdcUsbUasMaxRequestKB` | machine key (a drive's hardware key wins) | `DWORD` (four bytes of `REG_BINARY` from the INF's Windows 98 and ME section) | `64` | `64`, `128`, `256`, `512`, `1024`; anything else `64` | Windows 98 (either edition) and ME, on the driver's own route (not the Microsoft mapper); not read on 95, NT 3.1 to 4.0 or 2000 and later | **Shown** by design record 0249 (listed because 0.1.4.0 did not show it): RDC USB Settings, "USB" tab, advanced. |
| `RdcUsbUasMaxCommands` | machine key (a drive's hardware key wins) | `DWORD` | `0` (no cap) | `0`, or a positive cap on the commands in flight | 98 SE to 10 | Registry-only: rdc-usb-function-drivers names it an A/B diagnosis setting ("Use these settings only for A/B diagnosis", its `uas.md`); a field report asks for it by name. |
| `RdcUsbUasFixedTag` | as above | `DWORD` | `0` | `1` fixed tag; anything else rotation | 98 SE to 10 | Registry-only, as above. |
| `RdcUsbUasMaxPieceKB` | as above | `DWORD` | `0` (the request limit) | `0`, or `4` to `64`, held to that range and to a multiple of 4 | 98 SE and ME | Registry-only, as above. |
| `RdcUsbUasMapper` | the drive's hardware key | `REG_BINARY` | `0` (own IOS) | `0`, `1` | 98 SE and ME | Registry-only: written by the INF's mapper install (with the `USBNTMAP.SYS` upper filter it needs); set alone it would select the mapper without its filter. |

### The class drivers (rdc-usb-function-drivers, bundled INFs)

Each is read from the device's own driver key when the device starts, written by its INF at the default, never over a value already there. They are per device and owned by that repository's drivers; RDC USB Settings serves the controller and connection manager drivers, so every row below is proposed registry-only for this release, documented on that repository's pages, with a later class-driver tab (one device or every device of a driver, as "Applies to:" does for UAS drives) offered as the alternative.

| Setting | Driver | Type | Default | Range | Systems |
|---|---|---|---|---|---|
| `RdcUsbAudioQueueMs` | audio `rdcuaud.sys` | `DWORD` | `32` | `16` to `128` | 98 SE to 10; 95 and NT 3.1 to 4.0 (`rdcuau95.inf`, `rdcuauwn.inf`) |
| `RdcUsbAudioFeedbackLoss` | audio | `DWORD` | `0` | `0`, `1` | as above |
| `RdcUsbAudioQueueGrow` | audio | `DWORD` | `0` | `0`, `1` | as above |
| `RdcUsbAudioAltHoldMs` | audio | `DWORD` | `200` | `0` to `10000` | as above |
| `RdcUsbAudioAltReleaseMs` | audio | `DWORD` | `2000` | `0` to `60000` | as above |
| `RdcUsbAudioUac3` | audio | `DWORD` | `1` | `0`, `1` | as above |
| `RdcUsbMidiUmp` | audio and MIDI | `DWORD` | `0` | `0`, `1` | as above (`rdcumidi.inf`, `rdcumd95.inf`, `rdcumdwn.inf` too) |
| `RdcUsbPadLayout` | game pad | `DWORD` | `0` | `0`, `1`, `2` | 98 SE to 10 |
| `RdcUsbPadTriggerButtons` | game pad | `DWORD` | `0xFFFFFFFF` (the driver chooses) | `0`, `1`, `0xFFFFFFFF` | 98 SE to 10 |
| `RdcUsbPadTriggerThreshold` | game pad | `DWORD` | `30` | `0` to `254`; above, `254` | 98 SE to 10 |
| `RdcUsbPadTopUsage` | game pad | `DWORD` | `5` | `4`, `5`; anything else `5` | 98 SE to 10 |
| `RdcUsbPadGuideButton` | game pad | `DWORD` | `1` | `0`, `1` | 98 SE to 10 |
| `RdcUsbPadDeadzone` | game pad | `DWORD` | `0` | `0` to `32767`; above, `32767` | 98 SE to 10 |
| `RdcUsbSerialMinPort` | serial `rdcuser.sys` | `DWORD` | `3` | `1` to `255` | 98 SE to 10; 95 and NT 3.1 to 4.0 (`rdcuserw.inf`) |
| `RdcUsbSerialRxTransfers` | serial | `DWORD` | `8` | `1` to `16` | as above |
| `RdcUsbSerialRxSize` | serial | `DWORD` | `4096` | `64` to `16384` | as above |
| `RdcUsbSerialVcomm` | serial | `DWORD` | absent (written `1` on 95 and 98 SE/ME) | `1` on; anything else off | 95 (98 SE and ME by `rdcuser9.inf`); NT ignores it |
| `RdcUsbStorageMaxTransferKB` | storage `rdcumsc.sys`, Bulk-Only and CBI route | `DWORD` | `0` (by the device's speed) | `0`, or a size in KiB; `1` to `3` are raised to 4 KiB; a command carries at most 64 KiB on this route | 95 and NT 3.1 to 4.0 (`rdcumscw.inf`); 98 SE and ME (`rdcumsc.inf`); the Windows 95 and 98-family storage INFs write the default as four bytes of `REG_BINARY` |
| `RdcUsbStorageMaxTransferKB` | storage, Realtek card reader route | `DWORD` | `0` | written by `rdcurtsm.inf` and not read: the Realtek module reads no setting, its largest command a fixed 64 KB | 98 SE and ME |
| `RdcUsbAudioRealtime` | UAC1 test driver | `DWORD` | `1` | `0` off; anything else on | 98 SE and ME, test package only |
| `RdcUsbAudioVolAboveZero` | UAC1 test driver | `DWORD` | `0` | `1` on; anything else off | 98 SE and ME, test package only |

The two UAC1 test driver values stay registry-only in any case: the test package is not installed by Setup.

### The USB printer port monitor (rdc-usb-function-drivers)

| Setting | Key | Type | Default | Range | Systems | Proposed |
|---|---|---|---|---|---|---|
| `RdcUsbPrinterResetOnCancel` | `HKLM\System\CurrentControlSet\Control\Print\Monitors\USB Printer Port (RDC)`, the monitor's shared key; read when a port is configured and when a job is cancelled | `DWORD` (Setup on 95 and the 98 SE and ME INF write a `DWORD`; the Windows 95 INF writes four bytes of `REG_BINARY`, which the monitor, accepting only a four-byte `REG_DWORD`, reads as `0`) | `0` | `0` off, nonzero resets the printer when a job is cancelled | 95, 98 SE and ME | Registry-only for RDC USB Settings: the monitor shows and toggles it itself, in the printer's Configure Port. |

### Values that are not settings

These are read or written but carry no choice for a user; each stays registry-only by its nature and is listed only so that the audit is whole.

- **Records a driver writes for the tools**, several shown by the Tree's pages: `RdcUsbReadyAtStart` and the volatile key `RdcUsbIntelPortSwitchSession`, `RdcUsbIntelPortSwitchResult`, `RdcUsbMode4Refusal` (`rdcuxhci`); `RdcUsbCmStatus`, `RdcUsbCmEjectReply`, `RdcUsbCmEjectResult`, `RdcUsbCmQueryName`, `RdcUsbCmBridgeDiag`, `RdcUsbCmBridgeReqDiag`, `RdcUsbCmNoIrqDiag`, `RdcUsbCmOscPending` (the connection manager); `RdcUsbPfw...` (`RdcUsbPfwResult`, `RdcUsbPfwClosed`, `RdcUsbPfwLines`, `RdcUsbPfwLineSwitch`, `RdcUsbPfwMode`, `RdcUsbPfwRole`, `RdcUsbPfwHoldTicks`, `RdcUsbPfwTickHz` and the rest, `settings.md`'s "What it writes itself"), shown by the Tree's diagnostic page; `RdcUsbBootKeysPending` (`rdcuboot.sys`).
- **Asks and answers between the tools and a driver**: `RdcUsbCmStatusAsk`, `RdcUsbCmEjectAsk`, `RdcUsbCmEjectConfirm` (Setup and the Tree write them); `RdcUsbEhciSystemOwn` (Setup's reading, written each run into `Services\rdcuehci`).
- **Names that are not registry values**: `RdcUsbBootProbe` (a firmware variable), `RdcUsbDebugLevel` and `RdcUsbAmdSmbusRev` (the core's asks the EHCI host answers itself), `RdcUsbMaxPciBus` and `RdcUsbUseInterrupts` (names the core knows that the EHCI host does not read), and the keys `Control\RdcUsbHelperRestart`, `Software\RdcUsb\RdcUsbPfw` and `Software\RdcUsb\RdcUsbPfwFilter` (Setup's own records).
- **The test build's values**: every `RdcUsb...Qemu...` value, compiled into no release build (`exemptions.allow`).
- **Setup's own keys**: `HKLM\Software\RdcUsb` (`InstallDir`, `Other`, the upgrade's and uninstall's journals and results), the silent install's list (`Services\USB\SilentClasses`, set through `RdcUsbSilentInstall`, which the window shows), the Tree's own settings under `HKCU\Software\RDC\RDCUTR32` (its own tab), the Run entries and `DevicePath`.

`RdcUsbLogVerbosity` (both controller drivers) and `RdcUsbCmLogVerbosity` are out of the settings window on purpose and shown and set by the Logging level dialog; they are not listed above.

## The choices and what was taken

Each group above was one choice, with the proposal as the recommended option. The maintainers delegated these choices to main, which took the recommended option on each; they are recorded as delegated, not as the maintainers' decision, and a maintainer may change any of them:

1. `rdcuxhci`'s `RdcUsbXhciCommandTimeoutMs` and `RdcUsbUasPerf`: show both, advanced (recommended), or registry-only. Taken (delegated): the recommended option.
2. `rdcuehci`'s six user settings (`RdcUsbForceBulkOnly` and `RdcUsbBulkOnlyOwnId` included): show on a new "USB 2.0" tab, `RdcUsbOhciOutPackets` registry-only as a test setting (recommended), or all seven registry-only. Taken (delegated): the recommended option.
3. `RdcUsbCmNet` and `RdcUsbNetMtu`: registry-only, owned by Setup's networking choice and by the adapter's Advanced page (recommended). Taken (delegated): the recommended option.
4. The boot piece's two: registry-only until the boot route ships (recommended). Taken (delegated): the recommended option.
5. The UAS diagnosis values and `RdcUsbUasMapper`: registry-only (recommended), or shown advanced. Taken (delegated): the recommended option.
6. The class drivers' values: registry-only in this release, documented by rdc-usb-function-drivers (recommended), or a class-driver tab in RDC USB Settings. Taken (delegated): the recommended option.

## The request size shown: host reading

Design record 0249, host suites (`tests/run-host-tests.ps1`). At de076a519, `test_trset` passed 8,349 checks and `test_cmring` passed 108, both with zero failures. Against 8d68f6aa0's sources with the branch's test, `test_trset` failed once in 8,349 checks, at the new assertion that a greyed row says it is for Windows 98 and ME only. Against commit `cc74ac855`, the host cases for the replug summary and legacy Windows visibility reported seven failures. The Windows 98 SE reading follows.

## The request size changed through RDC USB Settings: Windows 98 SE reading

Roadmap task 11.63's exit (the value set through the window is kept across a restart; the request size the driver then used is not read). One guest: Windows 98 SE on the QEMU xHCI model (software CPU emulation), the release-flavour package (SHA-256 `dd94d96eaf5c9c0fac84860568763a2853d7d33abe029958ea6b86b8c241d735`), installed by `rdcuinst.exe` (exit 3, restart asked, changes made), with a UAS disk (`QEMU HARDDISK`, serial `X98UAS01`) on the xHCI controller. Files as installed: `rdcuas.sys` `f118165f9db1774ed6229ded12e9eccd2ed4f11f9131fbbb7c93a26468acb7d2`, `rdcuasio.pdr` `624c460fd39269e9e3f3d09dee39e5858914a90cc93c6df9513af334e4faad33`, `rdcuxhci.sys` `488616db5e262edbca514654c85afede8516fb432a1c7dbf1116e169ab270178`, `rdcumsc.sys` `44db191ad17abba334c00ebc738849ca2336a0a7d6ac4b3258264ce14cd1d174`, `rdcumsio.pdr` `7e67044038647cd36bb9ba80d7f735eeb02d6f708b6cb1a81b8fe7a24de070f1`; tools `rdcuinst.exe` `15fb4cc333b658b5865eab0729976d2eba05b73ea69531b4e858c6a8265368ab` and `rdcutr32.exe` `e406955aa0ba9fc8e363e4a04ca434c2cec75523b08d31d46513a2aa7d567a8c`. The guest's own script read the registry; keystrokes were sent through the emulator's monitor, and the screens were read from its screenshots.

Boot 1, in RDC USB Settings (USB Tree, View, Settings), "Show advanced settings" on, the Find box holding `RdcUsbUasMaxRequestKB`:

- The row (group "Advanced: every UAS drive") read `64 - the default`, default `64`; the value was absent from `Services\RdcUsb` beforehand.
- The choice box was set to `256` (the third choice, after 64 and 128). The row changed to `* RdcUsbUasMaxRequestKB -> 256` and Apply answered "RdcUsbUasMaxRequestKB set to 256. RdcUsbUasMaxRequestKB takes effect when the drive is plugged in again."
- The guest then read `HKLM\System\CurrentControlSet\Services\RdcUsb`: `RdcUsbUasMaxRequestKB` as a `REG_DWORD`, `0x00000100` (256).

Boot 2, after the restart (the guest powered off and started cold):

- The registry still held `RdcUsbUasMaxRequestKB` as a `REG_DWORD`, 256.
- The Tree's report read `RdcUsbUasMaxRequestKB (advanced): 256; default 64 - the default`.
- The Settings window showed `256` in the Now column and the choice box, with default `64`.

So the value written through RDC USB Settings is a `REG_DWORD` of 256 and is still there, and shown, after Windows restarts. This reading does not show the request size the driver then used: it read the registry and the screens only, and the rig's own disk verdict for the run ("no answer: helper did not return") is not part of it. The Apply message names a replug; the row's description names a replug or a restart; both are as the window shows them.

Four earlier runs of the same job did not reach this result. The first two did not use the release package (the first was given the test, QEMU-flavour package, which the installer refuses: "this folder is RELEASE", no changes made; the second used a stale staged copy of that package and was refused the same way). The third installed the release package but the guest stayed at "Windows is shutting down" for over five minutes after the install, with no power off; a rerun of the same job and package finished. A fourth run reached the window, but its keys moved the selection to the group row, so no setting was chosen and the row stayed at the default 64; the keys were corrected and the reading above is the run after that.
