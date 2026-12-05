# The settings of the USB 3 controller driver: written, documented, and the defaults set against the code

Roadmap task 2.9, "The settings this phase's code reads, written by the INF and documented in `docs/using/`", for `rdcuxhci.sys`, the bus driver of Phase 2. What was run and read here is on the build host only: the settings check, and a reading of the two INFs, `docs/using/settings.md` and the code that decides each value. No guest can show it (host-only; not visible in a guest). Nothing here was read on a real machine or in an emulator.

## What was read

- This repository at the development branch's `d971fedf`, with the change below on top of it.
- rdc-usb-core at `6e960adf2fb5508bf0f8c4a43bbe308933fe1d9a`, the commit `src/wdm/core.commit` names, as a detached checkout: its `src/xhci`, where most of the values below are decided.
- `src/wdm/rdcuxhci.inf` (98 SE and ME, 2000, XP, Vista to the 32-bit 10) and `src/wdm/rdcuxhci-amd64.inf` (XP x64 to the 64-bit 10): every `AddReg` row that writes an `RdcUsb` value.
- `docs/using/settings.md`, its tables from "The driver's own settings" to "The driver's log": 64 values, each row with its range, its default when absent and the number the INF writes.
- The code of `src/wdm` that reads each value (`rdcu_hcd_ctl.c`, `hcdReadDword` and its callers; `rdcu_hcd_quirk.c`; `rdcu_msg4.c`; `rdcu_silent.c`) and the core function each hands it to.

## The settings check

`scripts/check-settings.ps1 -Root <this tree> -CoreDir <the core at its pin>`, before the change and after it, the same output both times:

```
settings: 2 names of parts not arrived, listed in scripts/settings/not-arrived.allow; 23 sites whose value names are data, listed in scripts/settings/data-names.allow
OK: settings check: 214 settings, each written by its driver's installation file or listed as written by the driver itself, and documented
```

The check holds every value a driver of the tree reads to its installation file writing it on every target that file installs on, or to a row of `scripts/settings/exemptions.allow` with its reason, and to a page of `docs/using/` naming it (`scripts/README.md`, "The settings check"). It does not compare numbers: what the INF writes, what the page says and what the code takes when the value is absent or out of range were set against each other by hand, below.

## The numbers, set against each other

For each of the 64 values: the page's range, its default when absent and the number it says the INF writes; the numbers each INF writes (every `AddReg` row of the file, whatever its section); and where the code decides the value, with what it takes. A value of another type than `REG_DWORD` is not read as a number (`rdcu_hcd_ctl.c`, `hcdTakeDword` and `hcdReadDwordFrom`): for every value here but one the code then takes what it takes when the value is absent; `RdcUsbXhciEventRingTrbs` alone tells the two apart and takes the larger ring, as its row says. A value set in `HKLM\System\CurrentControlSet\Services\RdcUsb` wins over the controller's own key, as the page says, except `RdcUsbIntelPortSwitchReady`, which is read only from the controller's own key (`rdcu_hcd_ctl.c`, `XHCI_PSW_Q_READY`).

| Value | Minimum, maximum (page) | Absent (page) | INF (page) | `rdcuxhci.inf` | `rdcuxhci-amd64.inf` | Where the code decides it |
|---|---|---|---|---|---|---|
| `RdcUsbXhciImodInterval250ns` | `10` to `4000` | `4000` | `160` | 160 | 160 | core `xhci_init.c` `XhciImodIntervalChoose`: 10 to 4000, else 4000 |
| `RdcUsbForceBulkOnly` | `0` to `1` | `1` | `0` | 0 | 0 | `rdcu_hcd_ctl.c` `HcdCtlForceBulkOnly`: absent 1, else not 0 |
| `RdcUsbBulkOnlyOwnId` | `0` to `1` | `1` | `1` | 1 | 1 | `rdcu_hcd_ctl.c` `HcdCtlBulkOnlyOwnId`: absent 1, else not 0 |
| `RdcUsbFastPollFsLs` | `0` to `4` | `0` | `0` | 0 | 0 | core `xhci_pipe.c` `XhciPipeFastMode`: 1 to 4, else 0 (1 programs as 0, `xhci_pipe.h`) |
| `RdcUsbFirstEnumWaitMs` | `0` to `30000` | `5000` | `5000` | 5000 | 5000 | core `xhci_enum.c` `XhciEnumSettleCap`: absent 5000, above 30000 is 30000 |
| `RdcUsbFirstEnumPortMs` | `0` to `RdcUsbFirstEnumWaitMs` | `2000` | `2000` | 2000 | 2000 | core `xhci_enum.c` `XhciEnumSettlePortCap`: absent 2000, held to the wait |
| `RdcUsbTolerance` | `0` to `1` | `1` | `1` | 1 | 1 | core `xhci_tol.c` `XhciTolMode`: only 0 off |
| `RdcUsbMaxTransferKB` | `64` to `2048` | `1024` | `1024` | 1024 | 1024 | core `xhci_xstat.c` `XhciXpolValue`: 64 to 2048 in steps of 4, else 1024 |
| `RdcUsbInterruptMode` | `0` to `4` | `0` | `0` | 0 | 0 | core `xhci_poll.c` `XhciPollValues`: 1 to 4, else 0; 4 on 98 SE and ME as 0 (`rdcu_hcd_ctl.c`) |
| `RdcUsbMsiStrategy` | `0` to `1` | `0` | `0` | 0 | 0 | `rdcu_msg4.c` `XhciMsg4Decide`: absent 0; not 0 or 1, no delivery |
| `RdcUsbMsiIsaIrq` | `0` to `255` | `0` | `0` | 0 | 0 | `rdcu_msg4.c` `XhciMsg4Decide`: absent 0; an IRQ not allowed, no delivery |
| `RdcUsbMsiShare` | `1` to `16` | `8` | `8` | 8 | 8 | `rdcu_msg4.c` `XhciMsg4ShareValue`: absent or `0xFFFFFFFF` 8, below 2 none, above 16 is 16 |
| `RdcUsbMsiPools` | `0` to `2` | `0` | `0` (32-bit only) | 0 | - | `rdcu_msg4.c` `XhciMsg4Decide`: absent 0; above 2, no delivery; x86 image only |
| `RdcUsbMsiInputFirst` | `0` to `255` | `0` | `0` (32-bit only) | 0 | - | `rdcu_msg4.c` `XhciMsg4Decide`: absent or `0xFFFFFFFF` 0; with `RdcUsbMsiInputLast`, both 0 is 24 to 255, else 24 <= first <= last <= 255 or no delivery |
| `RdcUsbMsiInputLast` | `0` to `255` | `0` | `0` (32-bit only) | 0 | - | `rdcu_msg4.c` `XhciMsg4Decide`: absent or `0xFFFFFFFF` 0; with `RdcUsbMsiInputFirst`, as its row |
| `RdcUsbMsiInputBudget` | `0` to `32` | `0` | `0` (32-bit only) | 0 | - | `rdcu_msg4.c` `XhciMsg4Decide`: absent 0; above 32, no delivery |
| `RdcUsbPollIdleMs` | `1` to `5000` | `50` | `50` | 50 | 50 | core `xhci_poll.c` `XhciPollValues`: absent or 0 is 50, above 5000 is 5000 |
| `RdcUsbPollActiveMs` | `1` to `RdcUsbPollIdleMs` | `1` | `1` | 1 | 1 | core `xhci_poll.c` `XhciPollValues`: absent or 0 is 1, held to the idle period |
| `RdcUsbPollFineTimer` | `0` to `1` | `0` | `0` | 0 | 0 | `rdcu_hcd_ctl.c`: not 0 on, absent off |
| `RdcUsbWideMap` | `0` to `1` | `0` | `0` | 0 | 0 | `rdcu_hcd_ctl.c` `hcdReadValues`: not 0 on, absent `HCD_WIDE_MAP_DEFAULT` 0 |
| `RdcUsbSelectiveSuspend` | `0` to `1` | `0` | `0` | 0 | 0 | `rdcu_hcd_ctl.c` `hcdReadValues`: only 1 on |
| `RdcUsbSilentInstall` | `0` to `1` | `0` | `0` | 0 | 0 | `rdcu_silent.c` `XhciSilentGate`: only 1 on; 98 SE and ME only |
| `RdcUsbUsb2Bos` | `0` to `1` | `1` | `1` | 1 | 1 | `rdcu_hcd_ctl.c` `hcdReadValues`: only 0 off |
| `RdcUsbResumeKeep` | `0` to `1` | `1` | `1` | 1 | 1 | `rdcu_hcd_ctl.c` `hcdReadValues`: only 0 off |
| `RdcUsbResumeKeepBot` | `0` to `3` | `1` on Windows 2000 (after hibernation), `0` on every other Windows | `1` on Windows 2000, `0` on every other Windows | 0, 1 | 0 | `rdcu_hcd_ctl.c` `hcdReadValues`: bits 1:0 (`XHCI_BOT_KEEP_MASK`); absent core `xhci_bot.c` `XhciBotKeepDefault`, 1 on WDM 1.10 not 1.20 (2000), else 0 |
| `RdcUsbStagePoolKiB` | `256` to `16384` | `2048` | `2048` | 2048 | 2048 | core `xhci_stage.c` `XhciStagePoolSlabs`: absent 2048, held to 256 to 16384 |
| `RdcUsbDmaStaging` | `0` to `1` | `0` | `0` | 0 | 0 | core `xhci_stage.c` `XhciStagingOn`: not 0 on |
| `RdcUsbXhciEventRingTrbs` | `256` to `1024` | `256` | `256` | 256 | 256 | core `xhci_caps.c` `XhciEventRingPick`: absent 256, a DWORD 256 is 256, else 1024; below xHCI 1.0, 256 |
| `RdcUsbLinkKeep` | `0` to `1` | `1` | `1` | 1 | 1 | `rdcu_hcd_ctl.c` `hcdReadValues`: only 0 off |
| `RdcUsbSsFlapFallback` | `0` to `1` | `1` | `1` | 1 | 1 | `rdcu_hcd_ctl.c` `hcdReadValues`: only 0 off |
| `RdcUsbUsb2FlapGuard` | `0` to `1` | `1` | `1` | 1 | 1 | `rdcu_hcd_ctl.c` `hcdReadValues`: only 0 off |
| `RdcUsbUsb2FlapCount` | `3` to `50` | `6` | `6` | 6 | 6 | `rdcu_hcd_ctl.c` `hcdReadValues`: clamped by the core |
| `RdcUsbUsb2FlapWindowMs` | `1000` to `120000` | `10000` | `10000` | 10000 | 10000 | `rdcu_hcd_ctl.c` `hcdReadValues`: clamped by the core |
| `RdcUsbUsb2FlapBackoffMs` | `5000` to `3600000` | `60000` | `60000` | 60000 | 60000 | `rdcu_hcd_ctl.c` `hcdReadValues`: clamped by the core |
| `RdcUsbXhciCommandCheck` | `0` to `1` | `1` | `1` | 1 | 1 | `rdcu_hcd_ctl.c` `hcdReadValues`: only 0 off |
| `RdcUsbXhciCommandTimeoutMs` | `1000` to `60000` | `5000` | `5000` | 5000 | 5000 | core `xhci_cmd.c` `XhciCommandTimeoutSet`: 1000 to 60000, else 5000 |
| `RdcUsbCancelStatus` | `0` to `2` | `1` | `1` | 1 | 1 | core `xhci_pipe.c` `XhciPipeCancelPick`: 0 and 2 as themselves, else 1 |
| `RdcUsbUnplugComplete` | `0` to `1` | `1` | `1` | 1 | 1 | core `xhci_pipe.c` `XhciPipeUnplugPick`: only 0 holds; 98 SE and ME hold |
| `RdcUsbFailedRetrySec` | `0` to `600` | `5` | `5` | 5 | 5 | core `xhci_retry.c` `XhciTolRetryValue`: 0, or 2 to 600, else 5 |
| `RdcUsbXhciStreamDequeueRepair` | `0` to `1` | `1` | `1` | 1 | 1 | `rdcu_hcd_ctl.c` `hcdReadValues`: only 0 off |
| `RdcUsbXhciStreamDequeueAvoid` | `0` to `2` | `1` | `1` | 1 | 1 | core `xhci_quirk.c` `XhciQuirkMode`: 0 to 2, else 1 |
| `RdcUsbDeviceIsolation` | `0` to `2` | `1` | `1` | 1 | 1 | core `xhci_tol.c` `XhciTolIsolationMode`: 0 and 2 as themselves, else 1 |
| `RdcUsbAcpiTables` | `0` to `1` | `1` | `1` | 1 | 1 | `rdcu_hcd_ctl.c` `hcdReadValues`: only 0 off |
| `RdcUsbIntelPortSwitch` | `0` to `2` | `0` | `1` | 1 | 1 | core `xhci_psw.c` `XhciPswMode`: absent 0; a listed controller on at any value but 0, another Intel one at 2 only |
| `RdcUsbIntelPortSwitchSetup` | `0` to `2` | `0` | `0` | 0 | 0 | core `xhci_psw.c` `XhciPswSettingInForce`: 1 and 2, else 0; 1 on 98 SE and ME as 0 |
| `RdcUsbIntelPortSwitchReady` | `0` to `1` | `0` | `0` (2000 and later) | 0 | 0 | core `xhci_psw.c`, the driver's own note (`XHCI_PSW_Q_READY`) |
| `RdcUsbIntelIrqRoute` | `0` to `2` | `1` | `1` | 1 | 1 | core `xhci_pirq.c` `XhciPirqMode`: 0 to 2, else 1 |
| `RdcUsbIntelNoRouteIrq` | `0` to `2` | `1` | `1` | 1 | 1 | core `xhci_pirq.c` `XhciPirqNoRouteMode`: 0 to 2, else 1 |
| `RdcUsbIntervalCap` | `0` to `2` | `1` | `1` | 1 | 1 | core `xhci_tol.c` `XhciTolCapMode`: 0 and 2 as themselves, else 1 |
| `RdcUsbXhciAvgTrbEsit` | `0` to `1` | `0` | `0` | 0 | 0 | core `xhci_tol.c` `XhciTolAvgTrbMode`: only 1 on |
| `RdcUsbUsb2HubSpeedFallback` | `0` to `1` | `1` | `1` | 1 | 1 | `rdcu_hcd_ctl.c` `hcdReadValues`: only 0 off |
| `RdcUsbXhciAccept096` | `0` to `1` | `1` | `1` | 1 | 1 | core `xhci_caps.c` `XhciVersionFloor`: only 0 the 1.0 floor |
| `RdcUsbXhciMsiAvoid` | `0` to `2` | `1` | `1` | 1 | 1 | core `xhci_quirk.c` `XhciQuirkMode` (`xhciQkDefs`): 0 and 1 and 2, else 1 |
| `RdcUsbXhciStreamsOff` | `0` to `2` | `1` | `1` | 1 | 1 | core `xhci_quirk.c` `XhciQuirkMode` (`xhciQkDefs`): 0 and 1 and 2, else 1 |
| `RdcUsbXhciResumeReinit` | `0` to `2` | `1` | `1` | 1 | 1 | core `xhci_quirk.c` `XhciQuirkMode` (`xhciQkDefs`): 0 and 1 and 2, else 1 |
| `RdcUsbXhciIntelShutdownToEhci` | `0` to `1` | `1` | `1` | 1 | 1 | core `xhci_quirk.c` `XhciQuirkMode` (`xhciQkDefs`): 0 and 1, 2 as 1, else 1 |
| `RdcUsbXhciShutdownReset` | `0` to `2` | `0` | `0` | 0 | 0 | core `xhci_quirk.c` `XhciQuirkMode` (`xhciQkDefs`): 0 and 1 and 2, else 0 |
| `RdcUsbXhciSuspendHaltDelay` | `0` to `2` | `1` | `1` | 1 | 1 | core `xhci_quirk.c` `XhciQuirkMode` (`xhciQkDefs`): 0 and 1 and 2, else 1 |
| `RdcUsbXhciSuspendHaltTimeout` | `0` to `2` | `1` | `1` | 1 | 1 | core `xhci_quirk.c` `XhciQuirkMode` (`xhciQkDefs`): 0 and 1 and 2, else 1 |
| `RdcUsbXhciAsmediaFlowControl` | `0` to `1` | `1` | `1` | 1 | 1 | core `xhci_quirk.c` `XhciQuirkMode` (`xhciQkDefs`): 0 and 1, 2 as 1, else 1 |
| `RdcUsbXhciTiIntervalCap` | `0` to `2` | `1` | `1` | 1 | 1 | core `xhci_quirk.c` `XhciQuirkMode` (`xhciQkDefs`): 0 and 1 and 2, else 1 |
| `RdcUsbXhciStuckLinkReset` | `0` to `2` | `1` | `1` | 1 | 1 | core `xhci_quirk.c` `XhciQuirkMode` (`xhciQkDefs`): 0 and 1 and 2, else 1 |
| `RdcUsbXhciStreamRingPad` | `0` to `2` | `1` | `1` | 1 | 1 | core `xhci_quirk.c` `XhciQuirkMode` (`xhciQkDefs`): 0 and 1 and 2, else 1 |
| `RdcUsbXhciControlLinkNoOp` | `0` to `2` | `1` | `1` | 1 | 1 | core `xhci_quirk.c` `XhciQuirkMode` (`xhciQkDefs`): 0 and 1 and 2, else 1 |
| `RdcUsbXhciIsochSpuriousSuccess` | `0` to `2` | `1` | `1` | 1 | 1 | core `xhci_quirk.c` `XhciQuirkMode` (`xhciQkDefs`): 0 and 1 and 2, else 1 |
| `RdcUsbXhciAmdSuspendBitClear` | `0` to `1` | `1` | `1` | 1 | 1 | core `xhci_quirk.c` `XhciQuirkMode` (`xhciQkDefs`): 0 and 1, 2 as 1, else 1 |
| `RdcUsbLogVerbosity` | `0` to `4` | `2` | `2` | 2 | 2 | core `xhci_log.c` `XhciLogApplySwitches`: 0 to 4, else 2; absent 2 (`rdcu_hcd_ctl.c`) |
| `RdcUsbLogDebugView` | `0` to `1` | `0` | `0` | 0 | 0 | core `xhci_log.c` `XhciLogApplySwitches`: not 0 on |

"Core" is rdc-usb-core's `src/xhci` at the pin; the other files are `src/wdm`'s.

## What was found

- **The INFs and the page agree.** Every one of the 64 values is written by both INFs at the number the page's last column gives, but the four the page marks "(32-bit only)" (`RdcUsbMsiPools`, `RdcUsbMsiInputFirst`, `RdcUsbMsiInputLast`, `RdcUsbMsiInputBudget`), which `rdcuxhci-amd64.inf` does not write and the x64 image does not read (`rdcu_hcd_ctl.c`, `hcdMsg4Decide`, under `#if !defined(_WIN64)`), `RdcUsbIntelPortSwitchReady`, which `rdcuxhci.inf` writes in its NT section alone (`Xhci.AddReg.NT`), the page marking it "(2000 and later)", and `RdcUsbResumeKeepBot`, written at `1` on 2000 (`Xhci.BotKeep2000.AddReg`, from `Xhci.Dev.NTx86`) and at `0` on 98 SE, ME, XP and later (`Xhci.AddReg`, `Xhci.BotKeepOff.AddReg` from `Xhci.Dev5.NTx86` and `Xhci.Dev6.NTx86`, and `rdcuxhci-amd64.inf`), as the page says. No `RdcUsb` value either INF writes is missing from these tables. Which install section of each INF writes each value, and the names the driver's source spells, are in `settings-phase2-reading.md` (64 values written on 32-bit 2000 to 7, 63 on 98 SE and ME, 60 on the 64-bit systems), which agrees with the above.
- **The code and the page agree on every default when absent and every range.** Each "Default when absent" is what the code takes for an absent value, and each row's range, with what the row says of values inside it that are read otherwise (as `RdcUsbXhciEventRingTrbs`'s "Any other value is `1024`"), is what the code takes. `RdcUsbResumeKeepBot`'s default follows the system as the page says: `1` where the WDM version is 1.10 and not 1.20 (2000), else `0`. `RdcUsbIntelPortSwitch`'s default is `0` (core `xhci_psw.c`, `XHCI_PSW_ABSENT_ROUTES`) while both INFs write `1`, as its row says.
- **What a number outside the range does was not on the page for ten values, nor for the six that go with `RdcUsbInterruptMode` `4`.** The code is not changed; the page now says it (`docs/using/settings.md`):
  - one sentence under "Where the values are": a number outside a value's range in these tables is read as its default when absent, unless its row says otherwise; this holds for every row the bullets below do not name (the table above, last column);
  - `RdcUsbFastPollFsLs`: `1` is off, as `0` (`xhci_pipe.h`: mode 1 programs every endpoint by the xHCI specification's Table 6-12, as off does);
  - `RdcUsbFirstEnumWaitMs`: above `30000` is `30000`;
  - `RdcUsbMaxTransferKB`: a number that is not a multiple of `4` is `1024`;
  - `RdcUsbMsiShare`: above `16` is `16`, and `0xFFFFFFFF`, the code's mark for a value not found, is read as absent, `8` (`rdcu_msg4.c`, `XhciMsg4ShareValue`);
  - `RdcUsbPollIdleMs`: `0` is `50`, above `5000` is `5000`; `RdcUsbPollActiveMs`: `0` is `1`, above `RdcUsbPollIdleMs` held to it;
  - `RdcUsbWideMap` and `RdcUsbLogDebugView`: any value but `0` is `1`;
  - `RdcUsbResumeKeepBot`: a larger number is read by its two lowest bits;
  - `RdcUsbIntelPortSwitch`: another number is `1` (on a listed controller any value but `0` turns it on; on another Intel controller only `2` does);
  - under `RdcUsbInterruptMode` `4` on 2000, XP and XP x64: a value of `RdcUsbMsiStrategy`, `RdcUsbMsiIsaIrq`, `RdcUsbMsiPools`, `RdcUsbMsiInputFirst`, `RdcUsbMsiInputLast` or `RdcUsbMsiInputBudget` that the driver reads and cannot use keeps the controller from starting (`rdcu_msg4.c`, `XhciMsg4Decide` returns no delivery; `rdcu_hcd_ctl.c`, the start's decision then returns `STATUS_DEVICE_CONFIGURATION_ERROR` under mode 4), added to the bullet for `4` in "Polling and message-signalled interrupts", with `0xFFFFFFFF` in any of the six read as absent, `0`, before it is checked (`rdcu_msg4.c`, `xhciMsg4Value`).

## Not read

- Nothing here was run on Windows: what Windows' registry reads give for each type and length (a `REG_NONE` of no data taken as absent, `XhciRegCallSeen`) is read from the code, not from a running system.
- `RdcUsbMsiInputBudget`'s `0` "is 16" and the IRQs `RdcUsbMsiIsaIrq` allows past the code's own checks are msi4nt's (`msi4nt.h`), not read here.
- The other drivers' settings on the same page (`rdcuehci.sys`, the connection manager, the PCI port filters, USB4 networking) and the test build's values were not set against their code; the settings check above covers their being written and documented.
